-- Dedicated Free-plan Notes project only. Never run in an unrelated database.
CREATE SCHEMA agent_notes_private;
REVOKE ALL ON SCHEMA agent_notes_private FROM PUBLIC, anon, authenticated;
CREATE TABLE agent_notes_private.devices (
  device_hash text PRIMARY KEY CHECK (device_hash ~ '^[a-f0-9]{64}$'),
  pair_code text NOT NULL UNIQUE CHECK (pair_code ~ '^[A-F0-9]{12}$'),
  created_at timestamptz NOT NULL DEFAULT now(),
  expires_at timestamptz NOT NULL DEFAULT now() + interval '20 minutes',
  approved_at timestamptz, revoked_at timestamptz
);
CREATE TABLE agent_notes_private.entries (
  device_hash text NOT NULL REFERENCES agent_notes_private.devices(device_hash),
  note_key text NOT NULL CHECK (note_key ~ '^[A-Za-z0-9_-]{8,80}$'),
  receipt_id text NOT NULL UNIQUE DEFAULT ('r_' || replace(gen_random_uuid()::text, '-', '')),
  body text NOT NULL CHECK (octet_length(body) BETWEEN 1 AND 64000),
  saved_at timestamptz NOT NULL DEFAULT now(), read_at timestamptz,
  PRIMARY KEY(device_hash, note_key)
);
CREATE INDEX agent_notes_unread ON agent_notes_private.entries(saved_at, receipt_id) WHERE read_at IS NULL;
CREATE TABLE agent_notes_private.wait_state (
  singleton boolean PRIMARY KEY DEFAULT true CHECK(singleton),
  waiting boolean NOT NULL DEFAULT false, wait_id text NOT NULL DEFAULT '',
  valid_until timestamptz NOT NULL DEFAULT now()
);
INSERT INTO agent_notes_private.wait_state DEFAULT VALUES;
CREATE TABLE agent_notes_private.pair_budget (
  singleton boolean PRIMARY KEY DEFAULT true CHECK(singleton),
  period_start timestamptz NOT NULL DEFAULT now(), requests integer NOT NULL DEFAULT 0
);
INSERT INTO agent_notes_private.pair_budget DEFAULT VALUES;
CREATE TABLE agent_notes_private.checkpoints (
  checkpoint_id text PRIMARY KEY, receipt_ids text[] NOT NULL,
  created_at timestamptz NOT NULL DEFAULT now()
);
ALTER TABLE agent_notes_private.devices ENABLE ROW LEVEL SECURITY;
ALTER TABLE agent_notes_private.entries ENABLE ROW LEVEL SECURITY;
ALTER TABLE agent_notes_private.wait_state ENABLE ROW LEVEL SECURITY;
ALTER TABLE agent_notes_private.pair_budget ENABLE ROW LEVEL SECURITY;
ALTER TABLE agent_notes_private.checkpoints ENABLE ROW LEVEL SECURITY;
REVOKE ALL ON ALL TABLES IN SCHEMA agent_notes_private FROM PUBLIC, anon, authenticated;

CREATE FUNCTION public.agent_notes_status(p_device_hash text DEFAULT NULL) RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE state jsonb; device agent_notes_private.devices; budget agent_notes_private.pair_budget;
BEGIN
  SELECT jsonb_build_object('waiting', waiting AND valid_until > now(),
    'wait_id', CASE WHEN waiting AND valid_until > now() THEN wait_id ELSE '' END)
    INTO state FROM agent_notes_private.wait_state WHERE singleton;
  IF p_device_hash IS NULL THEN RETURN jsonb_build_object('code',200,'body',state); END IF;
  IF p_device_hash !~ '^[a-f0-9]{64}$' THEN
    RETURN jsonb_build_object('code',401,'body',jsonb_build_object('error','invalid device'));
  END IF;
  PERFORM pg_advisory_xact_lock(61743001);
  DELETE FROM agent_notes_private.devices WHERE approved_at IS NULL AND expires_at < now();
  SELECT * INTO device FROM agent_notes_private.devices WHERE device_hash = p_device_hash;
  IF NOT FOUND THEN
    SELECT * INTO budget FROM agent_notes_private.pair_budget WHERE singleton FOR UPDATE;
    IF budget.period_start < now() - interval '1 day' THEN
      UPDATE agent_notes_private.pair_budget SET period_start=now(),requests=0 WHERE singleton;
      budget.requests := 0;
    END IF;
    IF budget.requests >= 64 THEN
      RETURN jsonb_build_object('code',429,'body',jsonb_build_object('error','pairing busy'));
    END IF;
    INSERT INTO agent_notes_private.devices(device_hash,pair_code)
      VALUES(p_device_hash,upper(substr(replace(gen_random_uuid()::text,'-',''),1,12))) RETURNING * INTO device;
    UPDATE agent_notes_private.pair_budget SET requests=requests+1 WHERE singleton;
  END IF;
  IF device.revoked_at IS NOT NULL THEN
    RETURN jsonb_build_object('code',403,'body',jsonb_build_object('error','device revoked'));
  END IF;
  RETURN jsonb_build_object('code',200,'body',state || jsonb_build_object(
    'paired',device.approved_at IS NOT NULL,'pair_code',CASE WHEN device.approved_at IS NULL THEN device.pair_code ELSE '' END));
END $$;
CREATE FUNCTION public.agent_notes_submit(p_device_hash text,p_key text,p_body text) RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE entry agent_notes_private.entries;
BEGIN
  PERFORM pg_advisory_xact_lock(61743002);
  IF NOT EXISTS(SELECT 1 FROM agent_notes_private.devices WHERE device_hash=p_device_hash AND approved_at IS NOT NULL AND revoked_at IS NULL) THEN
    RETURN jsonb_build_object('code',401,'body',jsonb_build_object('error','device approval required'));
  END IF;
  IF p_key IS NULL OR p_key !~ '^[A-Za-z0-9_-]{8,80}$' OR p_body IS NULL OR octet_length(p_body) NOT BETWEEN 1 AND 64000 OR regexp_replace(p_body,'[[:space:]]','','g')='' THEN
    RETURN jsonb_build_object('code',400,'body',jsonb_build_object('error','invalid note'));
  END IF;
  SELECT * INTO entry FROM agent_notes_private.entries WHERE device_hash=p_device_hash AND note_key=p_key;
  IF FOUND THEN
    IF entry.body <> p_body THEN RETURN jsonb_build_object('code',409,'body',jsonb_build_object('error','note key conflict')); END IF;
  ELSE
    IF (SELECT count(*) FROM agent_notes_private.entries WHERE device_hash=p_device_hash AND saved_at > now()-interval '1 minute') >= 20 THEN
      RETURN jsonb_build_object('code',429,'body',jsonb_build_object('error','retry later'));
    END IF;
    IF (SELECT coalesce(sum(octet_length(body)),0) FROM agent_notes_private.entries) + octet_length(p_body) > 67108864 THEN
      RETURN jsonb_build_object('code',507,'body',jsonb_build_object('error','inbox capacity reached'));
    END IF;
    INSERT INTO agent_notes_private.entries(device_hash,note_key,body) VALUES(p_device_hash,p_key,p_body) RETURNING * INTO entry;
  END IF;
  RETURN jsonb_build_object('code',200,'body',jsonb_build_object('state','saved','receipt_id',entry.receipt_id));
END $$;
CREATE FUNCTION public.agent_notes_receipt(p_device_hash text,p_receipt text) RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE entry agent_notes_private.entries;
BEGIN
  IF NOT EXISTS(SELECT 1 FROM agent_notes_private.devices WHERE device_hash=p_device_hash AND approved_at IS NOT NULL AND revoked_at IS NULL) THEN
    RETURN jsonb_build_object('code',401,'body',jsonb_build_object('error','device approval required'));
  END IF;
  SELECT * INTO entry FROM agent_notes_private.entries WHERE device_hash=p_device_hash AND receipt_id=p_receipt;
  IF NOT FOUND THEN RETURN jsonb_build_object('code',404,'body',jsonb_build_object('error','receipt not found')); END IF;
  RETURN jsonb_build_object('code',200,'body',jsonb_build_object('receipt_id',entry.receipt_id,'state',CASE WHEN entry.read_at IS NULL THEN 'saved' ELSE 'read' END));
END $$;
-- Operator-only actions: these have NO public HTTP route.
CREATE FUNCTION public.agent_notes_approve(p_code text) RETURNS boolean
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE changed integer;
BEGIN
  IF p_code IS NULL OR p_code !~ '^[A-F0-9]{12}$' THEN RETURN false; END IF;
  UPDATE agent_notes_private.devices SET approved_at=coalesce(approved_at,now())
    WHERE pair_code=p_code AND revoked_at IS NULL AND (approved_at IS NOT NULL OR expires_at > now());
  GET DIAGNOSTICS changed = ROW_COUNT;
  RETURN changed = 1;
END $$;
CREATE FUNCTION public.agent_notes_checkpoint() RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE token text := 'c_' || replace(gen_random_uuid()::text,'-',''); ids text[]; notes jsonb;
BEGIN
  SELECT coalesce(array_agg(receipt_id ORDER BY saved_at,receipt_id),ARRAY[]::text[]),
    coalesce(jsonb_agg(jsonb_build_object('receipt_id',receipt_id,'note_key',note_key,'body',body,'saved_at',saved_at) ORDER BY saved_at,receipt_id),'[]'::jsonb)
    INTO ids,notes FROM (SELECT * FROM agent_notes_private.entries WHERE read_at IS NULL ORDER BY saved_at,receipt_id LIMIT 32) selected;
  DELETE FROM agent_notes_private.checkpoints WHERE created_at < now()-interval '7 days';
  INSERT INTO agent_notes_private.checkpoints(checkpoint_id,receipt_ids) VALUES(token,ids);
  RETURN jsonb_build_object('schema','tests.agent-notes-hosted-checkpoint.v1','project_ref','ckwxwjorkqlrkiwmfkcp','checkpoint_id',token,'notes',notes);
END $$;
CREATE FUNCTION public.agent_notes_ack(p_checkpoint text,p_receipts text[]) RETURNS integer
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
DECLARE captured text[]; changed integer;
BEGIN
  SELECT receipt_ids INTO captured FROM agent_notes_private.checkpoints WHERE checkpoint_id=p_checkpoint AND created_at > now()-interval '7 days';
  IF NOT FOUND OR p_receipts IS NULL OR cardinality(p_receipts)>32 OR NOT p_receipts <@ captured THEN
    RAISE EXCEPTION 'invalid read checkpoint';
  END IF;
  UPDATE agent_notes_private.entries SET read_at=now() WHERE receipt_id=ANY(p_receipts) AND read_at IS NULL;
  GET DIAGNOSTICS changed = ROW_COUNT;
  RETURN changed;
END $$;
CREATE FUNCTION public.agent_notes_wait(p_waiting boolean,p_wait_id text) RETURNS boolean
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, agent_notes_private AS $$
BEGIN
  IF p_waiting IS NULL OR p_wait_id IS NULL OR (p_waiting AND p_wait_id !~ '^w_[A-Za-z0-9_-]{16,77}$') OR (NOT p_waiting AND p_wait_id <> '') THEN
    RAISE EXCEPTION 'invalid generic wait state';
  END IF;
  UPDATE agent_notes_private.wait_state SET waiting=p_waiting,wait_id=p_wait_id,valid_until=now()+interval '4 hours' WHERE singleton;
  RETURN true;
END $$;
REVOKE EXECUTE ON FUNCTION public.agent_notes_status(text),public.agent_notes_submit(text,text,text),public.agent_notes_receipt(text,text),public.agent_notes_approve(text),public.agent_notes_checkpoint(),public.agent_notes_ack(text,text[]),public.agent_notes_wait(boolean,text) FROM PUBLIC, anon, authenticated;
GRANT EXECUTE ON FUNCTION public.agent_notes_status(text),public.agent_notes_submit(text,text,text),public.agent_notes_receipt(text,text),public.agent_notes_approve(text),public.agent_notes_checkpoint(),public.agent_notes_ack(text,text[]),public.agent_notes_wait(boolean,text) TO service_role;
