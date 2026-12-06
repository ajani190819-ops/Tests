import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHandler, databaseRpc, MAX_NOTE_BYTES } from '../agent-notes/hosted/receiver.mjs';
const base = 'https://fixture.invalid/functions/v1/agent-notes';
const device = 'd_' + 'a'.repeat(64), key = 'n_fixture_hosted_01';
const receipt = 'r_' + 'b'.repeat(32);
function request(path, options = {}) { return new Request(base + path, options); }
function post(body = 'Synthetic fixture, not an owner note.', extra = {}) {
  const bytes = new TextEncoder().encode(body);
  return { method:'POST', body:bytes, headers:{'Content-Type':'text/plain; charset=utf-8',
    'Content-Length':String(bytes.length),'X-Agent-Device-Key':device,'X-Agent-Note-Key':key,...extra} };
}
function fixture() {
  const calls = [];
  const handler = createHandler(async (name,args) => { calls.push({name,args});
    return {code:200,body:name==='agent_notes_submit'?{state:'saved',receipt_id:receipt}:{waiting:false,wait_id:''}};
  });
  return {calls,handler};
}
test('health is exact, uncached, and not a database/public-note proof', async () => {
  const {handler,calls}=fixture(); const r=await handler(request('/health'));
  assert.equal(r.status,200);assert.equal(await r.text(),'ok');assert.equal(calls.length,0);
  assert.equal(r.headers.get('Cache-Control'),'no-store');assert.equal(r.headers.get('Access-Control-Allow-Origin'),null);
});
test('public status has no device enrollment or note body', async () => {
  const {handler,calls}=fixture();await handler(request('/status'));
  assert.deepEqual(calls,[{name:'agent_notes_status',args:{p_device_hash:null}}]);
});
test('device status sends only a SHA256 hash to the database',async()=>{
  const {handler,calls}=fixture();assert.equal((await handler(request('/status',{headers:{'X-Agent-Device-Key':device}}))).status,200);
  assert.match(calls[0].args.p_device_hash,/^[a-f0-9]{64}$/);assert.ok(!JSON.stringify(calls).includes(device));
});
for (const path of ['/approve','/checkpoint','/notes','/receipt/','/health?next=x','/status/extra'])
  test('operator/invalid route is not exposed: '+path,async()=>{
    const {handler,calls}=fixture();const r=await handler(request(path,{headers:{'X-Agent-Device-Key':device}}));
    assert.equal(r.status,404);assert.equal(calls.length,0);
  });
for(const method of ['OPTIONS','DELETE','PUT'])test('rejects '+method,async()=>{
  const {handler,calls}=fixture();assert.equal((await handler(request('/note',{method}))).status,405);assert.equal(calls.length,0);
});
for(const origin of ['https://evil.invalid','null',''])test('all Origin-bearing writes refused: '+origin,async()=>{
  const {handler,calls}=fixture();assert.equal((await handler(request('/note',post('fixture',{Origin:origin})))).status,403);assert.equal(calls.length,0);
});
for(const bad of ['', 'd_short', 'd_'+'A'.repeat(64), device.slice(0,10)+'\r\nInjected: yes'])test('malformed device fails closed '+bad.length,async()=>{
  const {handler,calls}=fixture();
  if(bad.includes('\r')) { assert.throws(()=>request('/note',post('fixture',{'X-Agent-Device-Key':bad})));return; }
  assert.equal((await handler(request('/note',post('fixture',{'X-Agent-Device-Key':bad})))).status,401);assert.equal(calls.length,0);
});
test('note requires authentication',async()=>{
  const {handler,calls}=fixture();const opts=post();delete opts.headers['X-Agent-Device-Key'];
  assert.equal((await handler(request('/note',opts))).status,401);assert.equal(calls.length,0);
});
for(const headers of [ {'Content-Type':'text/html'}, {'Content-Length':'0'},{'Content-Length':'64001'},
  {'Content-Length':'2'},{'Content-Length':'99999'},{'X-Agent-Note-Key':'bad!key'} ])
  test('invalid note boundary '+JSON.stringify(headers),async()=>{
    const {handler,calls}=fixture();const r=await handler(request('/note',post('fixture',headers)));
    assert.ok([400,415].includes(r.status));assert.equal(calls.length,0);
  });
for(const body of [' ','\t\r\n','bad\0text'])test('reject empty/control note '+body.length,async()=>{
  const {handler,calls}=fixture();assert.equal((await handler(request('/note',post(body)))).status,400);assert.equal(calls.length,0);
});
test('reject malformed UTF8',async()=>{
  const {handler,calls}=fixture();const opts=post('x');opts.body=new Uint8Array([0xff]);
  assert.equal((await handler(request('/note',opts))).status,400);assert.equal(calls.length,0);
});
test('preserve full Unicode body and original note key',async()=>{
  assert.equal(MAX_NOTE_BYTES,64000);
  const {handler,calls}=fixture();const body='caf\u00e9\r\n'+'x'.repeat(MAX_NOTE_BYTES-7);
  assert.equal(new TextEncoder().encode(body).length,MAX_NOTE_BYTES);
  const r=await handler(request('/note',post(body)));assert.equal(r.status,200);
  assert.equal(calls[0].args.p_body,body);assert.equal(calls[0].args.p_key,key);
  assert.deepEqual(await r.json(),{state:'saved',receipt_id:receipt});
});
test('receipt is device-scoped and does not expose operator/list APIs',async()=>{
  const {handler,calls}=fixture();await handler(request('/receipt/'+receipt,{headers:{'X-Agent-Device-Key':device}}));
  assert.equal(calls[0].name,'agent_notes_receipt');assert.equal(calls[0].args.p_receipt,receipt);
  assert.match(calls[0].args.p_device_hash,/^[a-f0-9]{64}$/);
});
test('unauthenticated receipt rejected',async()=>{
  const {handler,calls}=fixture();assert.equal((await handler(request('/receipt/'+receipt))).status,401);assert.equal(calls.length,0);
});
test('HTTP backpressure is preserved',async()=>{
  for(const code of [401,403,409,429,507]){
    const handler=createHandler(async()=>({code,body:{error:'fixed'}}));const r=await handler(request('/status'));
    assert.equal(r.status,code);if(code===429)assert.equal(r.headers.get('Retry-After'),'60');
  }
});
test('database failures/envelopes never leak arbitrary data',async()=>{
  for(const value of [null,{code:200,body:[]},{code:999,body:{}},{code:'200',body:{}}]){
    const handler=createHandler(async()=>value);const r=await handler(request('/status'));assert.equal(r.status,503);
  }
  const handler=createHandler(async()=>{throw Error('PRIVATE SERVICE KEY OR BODY');});const r=await handler(request('/status'));
  assert.equal(r.status,503);assert.ok(!(await r.text()).includes('PRIVATE'));
});
test('service credential never redirected; database RPC allowlist',async()=>{
  let options;const rpc=databaseRpc('https://abcdefghijklmnopqrst.supabase.co','test-service-secret',async(url,opts)=>{
    assert.equal(url,'https://abcdefghijklmnopqrst.supabase.co/rest/v1/rpc/agent_notes_status');options=opts;
    return new Response(JSON.stringify({code:200,body:{waiting:false,wait_id:''}}));
  });
  await rpc('agent_notes_status',{p_device_hash:null});assert.equal(options.redirect,'error');assert.ok(options.signal);
  await assert.rejects(()=>rpc('agent_notes_approve',{}));
  for(const bad of ['http://abcdefghijklmnopqrst.supabase.co','https://evil.invalid','https://abcdefghijklmnopqrst.supabase.co/'])
    assert.throws(()=>databaseRpc(bad,'secret'));
});
