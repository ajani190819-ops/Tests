/* Real PostgreSQL engine in disposable WASM memory, not hosted-delivery proof. */
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';
const deps = process.env.NOTES_NODE_DEPS || join(homedir(),'.cache','tests-notes-node');
const pkg = JSON.parse(await readFile(join(deps,'node_modules/@electric-sql/pglite/package.json'),'utf8'));
assert.equal(pkg.version,'0.6.1','Preinstall pinned test-only PostgreSQL fixture; never silently install');
const { PGlite } = await import(pathToFileURL(join(deps,'node_modules/@electric-sql/pglite/dist/index.js')).href);
const source = await readFile(new URL('../agent-notes/hosted/schema.sql',import.meta.url),'utf8');
test('actual SQL enforces private storage, approval, immutable keys, scoped receipts and checkpoint reads',async()=>{
  const db=new PGlite();
  try {
    await db.exec('CREATE ROLE anon; CREATE ROLE authenticated; CREATE ROLE service_role BYPASSRLS;');
    await db.exec(source);
    const q=async(sql,args=[]) => (await db.query(sql,args)).rows;
    const rpc=async(name,args=[]) => (await q(`SELECT public.${name}(${args.map((_,i)=>'$'+(i+1)).join(',')}) AS result`,args))[0].result;
    const perms=await q("SELECT p.proname,has_function_privilege('anon',p.oid,'EXECUTE') AS a,has_function_privilege('authenticated',p.oid,'EXECUTE') AS u,has_function_privilege('service_role',p.oid,'EXECUTE') AS s,p.prosecdef AS d FROM pg_proc p JOIN pg_namespace n ON n.oid=p.pronamespace WHERE n.nspname='public' AND p.proname LIKE 'agent_notes_%'");
    assert.equal(perms.length,7);for(const p of perms){assert.equal(p.a,false);assert.equal(p.u,false);assert.equal(p.s,true);assert.equal(p.d,true);}
    const tables=await q("SELECT c.relrowsecurity AS rls,has_table_privilege('anon',c.oid,'SELECT') AS a,has_table_privilege('authenticated',c.oid,'SELECT') AS u FROM pg_class c JOIN pg_namespace n ON n.oid=c.relnamespace WHERE n.nspname='agent_notes_private' AND c.relkind='r'");
    assert.equal(tables.length,5);for(const t of tables){assert.equal(t.rls,true);assert.equal(t.a,false);assert.equal(t.u,false);}
    assert.deepEqual(await rpc('agent_notes_status',[null]),{code:200,body:{waiting:false,wait_id:''}});
    assert.equal((await rpc('agent_notes_status',['bad'])).code,401);
    const hash='a'.repeat(64),other='b'.repeat(64);
    let status=await rpc('agent_notes_status',[hash]);assert.equal(status.body.paired,false);assert.match(status.body.pair_code,/^[A-F0-9]{12}$/);
    assert.equal((await rpc('agent_notes_submit',[hash,'n_fixture_0001','synthetic unapproved'])).code,401);
    assert.equal(await rpc('agent_notes_approve',["';bad"]),false);
    assert.equal(await rpc('agent_notes_approve',[status.body.pair_code]),true);
    status=await rpc('agent_notes_status',[hash]);assert.equal(status.body.paired,true);assert.equal(status.body.pair_code,'');
    const body='Synthetic SQL fixture only. caf\u00e9\r\nNot an owner note.';
    const saved=await rpc('agent_notes_submit',[hash,'n_fixture_0001',body]);assert.equal(saved.code,200);assert.match(saved.body.receipt_id,/^r_[a-f0-9]{32}$/);
    assert.deepEqual(await rpc('agent_notes_submit',[hash,'n_fixture_0001',body]),saved);
    assert.equal((await rpc('agent_notes_submit',[hash,'n_fixture_0001','conflicting immutable content'])).code,409);
    assert.equal((await rpc('agent_notes_receipt',[hash,saved.body.receipt_id])).body.state,'saved');
    assert.equal((await rpc('agent_notes_receipt',[other,saved.body.receipt_id])).code,401);
    const op=await rpc('agent_notes_status',[other]);await rpc('agent_notes_approve',[op.body.pair_code]);
    assert.equal((await rpc('agent_notes_receipt',[other,saved.body.receipt_id])).code,404);
    for(const [key,text] of [['bad!','text'],['n_fixture_empty',' '],['n_fixture_oversize','x'.repeat(64001)]])
      assert.equal((await rpc('agent_notes_submit',[hash,key,text])).code,400);
    const checkpoint=await rpc('agent_notes_checkpoint');assert.equal(checkpoint.notes.length,1);assert.equal(checkpoint.notes[0].body,body);
    const late=await rpc('agent_notes_submit',[hash,'n_fixture_late','Synthetic late note']);assert.equal(late.code,200);
    await assert.rejects(()=>rpc('agent_notes_ack',[checkpoint.checkpoint_id,[late.body.receipt_id]]));
    assert.equal(await rpc('agent_notes_ack',[checkpoint.checkpoint_id,[saved.body.receipt_id]]),1);
    assert.equal(await rpc('agent_notes_ack',[checkpoint.checkpoint_id,[saved.body.receipt_id]]),0);
    assert.equal((await rpc('agent_notes_receipt',[hash,saved.body.receipt_id])).body.state,'read');
    assert.equal((await rpc('agent_notes_receipt',[hash,late.body.receipt_id])).body.state,'saved');
    await assert.rejects(()=>rpc('agent_notes_wait',[true,'private question']));
    const wait='w_'+'c'.repeat(32);await rpc('agent_notes_wait',[true,wait]);
    assert.deepEqual((await rpc('agent_notes_status',[null])).body,{waiting:true,wait_id:wait});
    await db.exec("UPDATE agent_notes_private.wait_state SET valid_until=now()-interval '1 second'");
    assert.equal((await rpc('agent_notes_status',[null])).body.waiting,false);
    for(let i=2;i<20;i++)assert.equal((await rpc('agent_notes_submit',[hash,'n_rate_'+String(i).padStart(8,'0'),'synthetic rate fixture'])).code,200);
    assert.equal((await rpc('agent_notes_submit',[hash,'n_rate_over','synthetic retry'])).code,429);
    assert.deepEqual(await rpc('agent_notes_submit',[hash,'n_fixture_0001',body]),saved); // retries bypass new-note rate budget
    await db.exec("UPDATE agent_notes_private.devices SET revoked_at=now() WHERE device_hash=repeat('a',64)");
    assert.equal((await rpc('agent_notes_status',[hash])).code,403);
    assert.equal((await rpc('agent_notes_submit',[hash,'n_revoked_test','retained locally'])).code,401);
    const expired='d'.repeat(64);const before=await rpc('agent_notes_status',[expired]);
    await db.exec("UPDATE agent_notes_private.devices SET expires_at=now()-interval '1 second' WHERE device_hash=repeat('d',64)");
    assert.equal(await rpc('agent_notes_approve',[before.body.pair_code]),false);
    const after=await rpc('agent_notes_status',[expired]);assert.notEqual(after.body.pair_code,before.body.pair_code);
    await db.exec('UPDATE agent_notes_private.pair_budget SET requests=64');
    assert.equal((await rpc('agent_notes_status',['e'.repeat(64)])).code,429);
    await db.exec("UPDATE agent_notes_private.pair_budget SET period_start=now()-interval '2 days'");
    assert.equal((await rpc('agent_notes_status',['e'.repeat(64)])).code,200);
    // Body capacity is bounded independently of per-device post rate. PostgreSQL TOAST compresses fixture payloads.
    await db.exec("INSERT INTO agent_notes_private.entries(device_hash,note_key,body) SELECT repeat('a',64),'n_capacity_'||lpad(i::text,8,'0'),repeat('x',64000) FROM generate_series(1,1049) i");
    assert.equal((await rpc('agent_notes_submit',[other,'n_capacity_over','new synthetic note'])).code,507);
    await db.exec('SET ROLE anon');
    await assert.rejects(()=>q('SELECT public.agent_notes_checkpoint()'));
    await db.exec('RESET ROLE');
  } finally { await db.close(); }
});
