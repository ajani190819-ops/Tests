-- Optional Hub vault, isolated from Notes: own keys, tables and RPC authority.
-- Apply explicitly after review, once. Never runs from the Windows app.
CREATE SCHEMA hub_vault_private;
REVOKE ALL ON SCHEMA hub_vault_private FROM PUBLIC, anon, authenticated;
CREATE TABLE hub_vault_private.vaults (
  key_hash text PRIMARY KEY CHECK (key_hash ~ '^[a-f0-9]{64}$'),
  pair_code text NOT NULL UNIQUE CHECK (pair_code ~ '^[A-F0-9]{12}$'),
  created_at timestamptz NOT NULL DEFAULT now(),
  expires_at timestamptz NOT NULL DEFAULT now() + interval '20 minutes',
  approved_at timestamptz, revoked_at timestamptz
);
CREATE TABLE hub_vault_private.versions (
  key_hash text NOT NULL REFERENCES hub_vault_private.vaults(key_hash),
  request_key text NOT NULL CHECK (request_key ~ '^[a-f0-9]{32}$'),
  version_id text NOT NULL UNIQUE DEFAULT replace(gen_random_uuid()::text, '-', ''),
  kind text NOT NULL CHECK (kind IN ('s','c')),
  body text NOT NULL CHECK (octet_length(body) BETWEEN 1 AND 32768),
  saved_at timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (key_hash, request_key)
);
CREATE TABLE hub_vault_private.budget (
  singleton boolean PRIMARY KEY DEFAULT true CHECK(singleton),
  period_start timestamptz NOT NULL DEFAULT now(), requests integer NOT NULL DEFAULT 0
);
INSERT INTO hub_vault_private.budget DEFAULT VALUES;
ALTER TABLE hub_vault_private.vaults ENABLE ROW LEVEL SECURITY;
ALTER TABLE hub_vault_private.versions ENABLE ROW LEVEL SECURITY;
ALTER TABLE hub_vault_private.budget ENABLE ROW LEVEL SECURITY;
REVOKE ALL ON ALL TABLES IN SCHEMA hub_vault_private FROM PUBLIC, anon, authenticated;

CREATE FUNCTION public.hub_vault_status(p_hash text) RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, hub_vault_private AS $$
DECLARE v hub_vault_private.vaults; b hub_vault_private.budget;
BEGIN
  IF p_hash IS NULL OR p_hash !~ '^[a-f0-9]{64}$' THEN
    RETURN jsonb_build_object('code',401,'text','Authentication required'); END IF;
  PERFORM pg_advisory_xact_lock(61743101);
  DELETE FROM hub_vault_private.vaults WHERE approved_at IS NULL AND expires_at < now();
  SELECT * INTO v FROM hub_vault_private.vaults WHERE key_hash=p_hash;
  IF NOT FOUND THEN
    SELECT * INTO b FROM hub_vault_private.budget WHERE singleton FOR UPDATE;
    IF b.period_start < now()-interval '1 day' THEN
      UPDATE hub_vault_private.budget SET period_start=now(),requests=0 WHERE singleton; b.requests:=0;
    END IF;
    IF b.requests >= 32 OR (SELECT count(*) FROM hub_vault_private.vaults) >= 32 THEN
      RETURN jsonb_build_object('code',429,'text','Pairing capacity reached'); END IF;
    INSERT INTO hub_vault_private.vaults(key_hash,pair_code)
      VALUES(p_hash,upper(substr(replace(gen_random_uuid()::text,'-',''),1,12))) RETURNING * INTO v;
    UPDATE hub_vault_private.budget SET requests=requests+1 WHERE singleton;
  END IF;
  IF v.revoked_at IS NOT NULL THEN RETURN jsonb_build_object('code',403,'text','Vault revoked'); END IF;
  RETURN jsonb_build_object('code',200,'text',CASE WHEN v.approved_at IS NOT NULL
    THEN E'HVS1\nready\n' ELSE E'HVS1\npair '||v.pair_code||E'\n' END);
END $$;
CREATE FUNCTION public.hub_vault_approve(p_code text) RETURNS boolean
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, hub_vault_private AS $$
BEGIN
  IF p_code IS NULL OR p_code !~ '^[A-F0-9]{12}$' THEN RETURN false; END IF;
  PERFORM pg_advisory_xact_lock(61743101);
  UPDATE hub_vault_private.vaults SET approved_at=now() WHERE pair_code=p_code
    AND approved_at IS NULL AND revoked_at IS NULL AND expires_at > now();
  RETURN FOUND;
END $$;
CREATE FUNCTION public.hub_vault_request(p_hash text,p_op text,p_id text DEFAULT '',
  p_kind text DEFAULT '',p_body text DEFAULT '',p_request text DEFAULT '') RETURNS jsonb
LANGUAGE plpgsql SECURITY DEFINER SET search_path = pg_catalog, hub_vault_private AS $$
DECLARE v hub_vault_private.versions; result text;
BEGIN
  PERFORM pg_advisory_xact_lock(61743102);
  IF p_hash IS NULL OR NOT EXISTS(SELECT 1 FROM hub_vault_private.vaults
    WHERE key_hash=p_hash AND approved_at IS NOT NULL AND revoked_at IS NULL) THEN
    RETURN jsonb_build_object('code',401,'text','Vault approval required'); END IF;
  IF p_op='list' THEN
    SELECT E'HVL1\n'||coalesce(string_agg(version_id||E'\t'||
      to_char(saved_at AT TIME ZONE 'UTC','YYYY-MM-DD"T"HH24:MI:SS"Z"')||E'\t'||kind||E'\n',
      '' ORDER BY saved_at DESC,version_id),'') INTO result
      FROM hub_vault_private.versions WHERE key_hash=p_hash;
    RETURN jsonb_build_object('code',200,'text',result);
  ELSIF p_op IN ('get','delete') THEN
    IF p_id IS NULL OR p_id !~ '^[a-f0-9]{32}$' THEN
      RETURN jsonb_build_object('code',400,'text','Invalid version'); END IF;
    SELECT * INTO v FROM hub_vault_private.versions WHERE key_hash=p_hash AND version_id=p_id;
    IF NOT FOUND THEN RETURN jsonb_build_object('code',404,'text','Version not found'); END IF;
    IF p_op='delete' THEN
      DELETE FROM hub_vault_private.versions WHERE key_hash=p_hash AND version_id=p_id;
      RETURN jsonb_build_object('code',200,'text',E'HVD1\ndeleted\n');
    END IF;
    RETURN jsonb_build_object('code',200,'text',v.body);
  ELSIF p_op='put' THEN
    IF p_request IS NULL OR p_request !~ '^[a-f0-9]{32}$' OR p_kind IS NULL OR p_kind NOT IN ('s','c')
      OR p_body IS NULL OR octet_length(p_body) NOT BETWEEN 1 AND 32768 THEN
      RETURN jsonb_build_object('code',400,'text','Invalid snapshot'); END IF;
    IF p_kind='s' AND p_body !~ E'^HUBSET1\nhold=[012]\nbalance=[01]\nsmooth=[01]\n$' THEN
      RETURN jsonb_build_object('code',400,'text','Unsupported settings'); END IF;
    -- Full PCL1 checksum/name/palette validation is also required by the native
    -- reader before ANY local restore; the service stores inert bounded ASCII.
    IF p_kind='c' AND (p_body !~ E'^PCL1\n([0-9]{1,2}\t[0-9A-F]{4,188}\t[0-9A-Fa-f,;.eE+0-9-]+\n)*![0-9A-F]{8}\n$'
      OR octet_length(p_body) <> length(p_body)) THEN
      RETURN jsonb_build_object('code',400,'text','Unsupported colour library'); END IF;
    SELECT * INTO v FROM hub_vault_private.versions WHERE key_hash=p_hash AND request_key=p_request;
    IF FOUND THEN
      IF v.kind <> p_kind OR v.body <> p_body THEN RETURN jsonb_build_object('code',409,'text','Retry key conflict'); END IF;
    ELSE
      IF (SELECT count(*) FROM hub_vault_private.versions WHERE key_hash=p_hash) >= 64 THEN
        RETURN jsonb_build_object('code',507,'text','64 versions retained; delete a chosen cloud version first'); END IF;
      IF (SELECT count(*) FROM hub_vault_private.versions WHERE key_hash=p_hash AND saved_at > now()-interval '1 minute') >= 10 THEN
        RETURN jsonb_build_object('code',429,'text','Retry later'); END IF;
      IF (SELECT coalesce(sum(octet_length(body)),0) FROM hub_vault_private.versions)+octet_length(p_body) > 16777216 THEN
        RETURN jsonb_build_object('code',507,'text','Vault storage capacity reached'); END IF;
      INSERT INTO hub_vault_private.versions(key_hash,request_key,kind,body)
        VALUES(p_hash,p_request,p_kind,p_body) RETURNING * INTO v;
    END IF;
    RETURN jsonb_build_object('code',200,'text',E'HVI1\n'||v.version_id||E'\n');
  END IF;
  RETURN jsonb_build_object('code',400,'text','Unsupported operation');
END $$;
REVOKE ALL ON FUNCTION public.hub_vault_status(text), public.hub_vault_approve(text),
 public.hub_vault_request(text,text,text,text,text,text) FROM PUBLIC, anon, authenticated;
GRANT EXECUTE ON FUNCTION public.hub_vault_status(text), public.hub_vault_approve(text),
 public.hub_vault_request(text,text,text,text,text,text) TO service_role;
