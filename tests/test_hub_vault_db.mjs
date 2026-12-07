/* Actual PostgreSQL in disposable WASM memory. Synthetic vaults only. */
import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {homedir} from 'node:os';
import {join} from 'node:path';
import {pathToFileURL} from 'node:url';
const deps=process.env.NOTES_NODE_DEPS||join(homedir(),'.cache','tests-notes-node');
const pkg=JSON.parse(await readFile(join(deps,'node_modules/@electric-sql/pglite/package.json'),'utf8'));
assert.equal(pkg.version,'0.6.1');
const {PGlite}=await import(pathToFileURL(join(deps,'node_modules/@electric-sql/pglite/dist/index.js')).href);
const schema=await readFile(new URL('../project-hub/hosted/schema.sql',import.meta.url),'utf8');
const notes=await readFile(new URL('../agent-notes/hosted/schema.sql',import.meta.url),'utf8');
const settings='HUBSET1\nhold=2\nbalance=0\nsmooth=1\n';
test('vault schema uses separate authority, RLS, immutable versions and bounded private storage',async()=>{
  const db=new PGlite();
  try {
    await db.exec('CREATE ROLE anon; CREATE ROLE authenticated; CREATE ROLE service_role BYPASSRLS;');
    await db.exec(notes);await db.exec(schema);
    const q=async(sql,args=[]) => (await db.query(sql,args)).rows;
    const rpc=async(name,args=[]) => (await q(`SELECT public.${name}(${args.map((_,i)=>'$'+(i+1)).join(',')}) AS r`,args))[0].r;
    const permissions=await q("SELECT p.proname,p.prosecdef AS d,has_function_privilege('anon',p.oid,'EXECUTE') AS a,has_function_privilege('authenticated',p.oid,'EXECUTE') AS u,has_function_privilege('service_role',p.oid,'EXECUTE') AS s FROM pg_proc p JOIN pg_namespace n ON n.oid=p.pronamespace WHERE n.nspname='public' AND p.proname LIKE 'hub_vault_%'");
    assert.equal(permissions.length,3);for(const p of permissions){assert.equal(p.a,false);assert.equal(p.u,false);assert.equal(p.s,true);assert.equal(p.d,true);}
    const tables=await q("SELECT c.relrowsecurity AS rls,has_table_privilege('anon',c.oid,'SELECT') AS a,has_table_privilege('authenticated',c.oid,'SELECT') AS u FROM pg_class c JOIN pg_namespace n ON n.oid=c.relnamespace WHERE n.nspname='hub_vault_private' AND c.relkind='r'");
    assert.equal(tables.length,3);for(const t of tables){assert.equal(t.rls,true);assert.equal(t.a,false);assert.equal(t.u,false);}
    for(const bad of [null,'',"'; DROP",'A'.repeat(64)])assert.equal((await rpc('hub_vault_status',[bad])).code,401);
    const hash='a'.repeat(64),other='b'.repeat(64),notesHash='c'.repeat(64);
    const ns=await rpc('agent_notes_status',[notesHash]);await rpc('agent_notes_approve',[ns.body.pair_code]);
    assert.equal((await rpc('hub_vault_request',[notesHash,'list'])).code,401,'Notes approval grants no vault authority');
    let state=await rpc('hub_vault_status',[hash]);assert.match(state.text,/^HVS1\npair [A-F0-9]{12}\n$/);
    const code=state.text.slice(10,22);assert.equal((await rpc('hub_vault_request',[hash,'list'])).code,401);
    assert.equal(await rpc('hub_vault_approve',['bad']),false);assert.equal(await rpc('hub_vault_approve',[code]),true);
    assert.equal((await rpc('hub_vault_status',[hash])).text,'HVS1\nready\n');
    assert.equal((await rpc('agent_notes_submit',[hash,'n_not_vault_authority','synthetic'])).code,401);
    const post=async(h,key,body=settings,kind='s')=>rpc('hub_vault_request',[h,'put','',kind,body,key]);
    const key='1'.repeat(32),saved=await post(hash,key);assert.equal(saved.code,200);assert.match(saved.text,/^HVI1\n[a-f0-9]{32}\n$/);
    const id=saved.text.slice(5,37);assert.deepEqual(await post(hash,key),saved);
    assert.equal((await post(hash,key,settings.replace('hold=2','hold=1'))).code,409);
    assert.equal((await rpc('hub_vault_request',[hash,'get',id])).text,settings);
    const second=await rpc('hub_vault_status',[other]);await rpc('hub_vault_approve',[second.text.slice(10,22)]);
    assert.equal((await rpc('hub_vault_request',[other,'get',id])).code,404);
    assert.equal((await rpc('hub_vault_request',[other,'delete',id])).code,404);
    assert.equal((await rpc('hub_vault_request',[other,'list'])).text,'HVL1\n');
    const history=(await rpc('hub_vault_request',[hash,'list'])).text;
    assert.match(history,new RegExp(`^HVL1\\n${id}\\t[0-9TZ:-]{20}\\ts\\n$`));
    const invalid=[settings+'Camera=1\n',settings.replace('hold=2','hold=3'),settings.replace('balance=0','balance=2'),settings.replace('smooth=1','smooth=9'),settings+'\n',settings.replace('HUBSET1','HUBSET2'),'x'.repeat(32769)];
    for(const body of invalid)assert.equal((await post(hash,'2'.repeat(32),body)).code,400);
    for(const [kind,body] of [['bad',settings],['s',''],['c','PCL2\n!00000000\n'],['c','PCL1\n0\tNAME\tDROP\n!00000000\n']])
      assert.equal((await post(hash,'2'.repeat(32),body,kind)).code,400);
    // PCL1 is inert ASCII; native parser additionally verifies its checksum,
    // Unicode names, all stops/widths and conflicts before writing anything.
    const palette='PCL1\n0\t0041\tAABBCC,1\n!12345678\n';
    assert.equal((await post(hash,'2'.repeat(32),palette,'c')).code,200);
    assert.equal((await rpc('hub_vault_request',[hash,'get',"../path"])).code,400);
    assert.equal((await rpc('hub_vault_request',[hash,'operator'])).code,400);
    for(let i=3;i<=10;i++)assert.equal((await post(hash,i.toString(16).padStart(32,'0'))).code,200);
    assert.equal((await post(hash,'e'.repeat(32))).code,429);assert.deepEqual(await post(hash,key),saved);
    assert.equal((await rpc('hub_vault_request',[hash,'delete',id])).text,'HVD1\ndeleted\n');
    assert.equal((await rpc('hub_vault_request',[hash,'get',id])).code,404);
    await db.exec("UPDATE hub_vault_private.versions SET saved_at=now()-interval '2 minutes'");
    await db.exec("INSERT INTO hub_vault_private.versions(key_hash,request_key,kind,body,saved_at) SELECT repeat('a',64),lpad(to_hex(i),32,'0'),'s',E'HUBSET1\\nhold=0\\nbalance=1\\nsmooth=1\\n',now()-interval '2 minutes' FROM generate_series(100,154) i");
    assert.equal((await post(hash,'f'.repeat(32))).code,507,'64 retained, never silently prune');
    await db.exec("UPDATE hub_vault_private.vaults SET revoked_at=now() WHERE key_hash=repeat('a',64)");
    assert.equal((await rpc('hub_vault_status',[hash])).code,403);
    assert.equal((await rpc('hub_vault_request',[hash,'list'])).code,401);
    const pending=await rpc('hub_vault_status',['d'.repeat(64)]);
    await db.exec("UPDATE hub_vault_private.vaults SET expires_at=now()-interval '1 second' WHERE key_hash=repeat('d',64)");
    assert.equal(await rpc('hub_vault_approve',[pending.text.slice(10,22)]),false);
    assert.notEqual((await rpc('hub_vault_status',['d'.repeat(64)])).text,pending.text);
    await db.exec('UPDATE hub_vault_private.budget SET requests=32');
    assert.equal((await rpc('hub_vault_status',['e'.repeat(64)])).code,429);
    // Public REST roles cannot call even status/pairing RPCs directly.
    await db.exec('SET ROLE anon');await assert.rejects(()=>rpc('hub_vault_status',[hash]));
    await db.exec('RESET ROLE');await db.exec('SET ROLE authenticated');await assert.rejects(()=>rpc('hub_vault_approve',[code]));
    await db.exec('RESET ROLE');
    assert.equal((await q('SELECT count(*)::int AS n FROM agent_notes_private.entries'))[0].n,0,'Notes untouched');
  } finally {await db.close();}
});
