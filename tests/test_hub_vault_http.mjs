import {test} from 'node:test';
import assert from 'node:assert/strict';
import {webcrypto} from 'node:crypto';
import {createHandler,databaseRpc,MAX_BYTES} from '../project-hub/hosted/receiver.mjs';
const base='https://example.test/functions/v1/hub-vault';
const key='v_'+'a'.repeat(64),id='b'.repeat(32);
function request(path,method='GET',body,extra={}) {
  const headers={'X-Hub-Vault-Key':key,...extra};
  if(body!==undefined){headers['Content-Length']=String(Buffer.byteLength(body));headers['Content-Type']='text/plain';}
  return new Request(base+path,{method,headers,body});
}
function setup(result={code:200,text:'HVS1\nready\n'}) {
  const calls=[];return {calls,handler:createHandler(async(name,args)=>{calls.push({name,args});return result;},webcrypto)};
}
test('fixed routes hash independent capability and expose only scoped RPCs',async()=>{
  const {handler,calls}=setup();assert.equal(await (await handler(request('/health'))).text(),'ok');assert.equal(calls.length,0);
  assert.equal((await handler(request('/status'))).status,200);assert.equal(calls[0].name,'hub_vault_status');
  assert.match(calls[0].args.p_hash,/^[a-f0-9]{64}$/);assert.notEqual(calls[0].args.p_hash,key.slice(2));
  for(const [path,method,op] of [['/versions','GET','list'],['/version/'+id,'GET','get'],['/version/'+id,'DELETE','delete']]) {
    assert.equal((await handler(request(path,method))).status,200);assert.equal(calls.at(-1).name,'hub_vault_request');assert.equal(calls.at(-1).args.p_op,op);
  }
  const body='HUBSET1\nhold=1\nbalance=0\nsmooth=1\n';
  assert.equal((await handler(request('/versions','POST',body,{'X-Hub-Kind':'s','X-Hub-Request-Key':id}))).status,200);
  assert.equal(calls.at(-1).args.p_body,body);assert.equal(calls.at(-1).args.p_request,id);
  assert.equal(JSON.stringify(calls).includes(key),false);
});
test('unknown/ambiguous routes, browser requests and Notes credentials fail before RPC',async()=>{
  const {handler,calls}=setup();
  for(const [path,method,headers,code] of [['/status?query=x','GET',{},404],['/operator','POST',{},404],
    ['/status','GET',{'X-Hub-Vault-Key':'d_'+'a'.repeat(64)},401],['/status','GET',{'X-Hub-Vault-Key':''},401],
    ['/versions','DELETE',{},404],['/status','GET',{Origin:'https://attacker.test'},403],
    ['/version/../status','GET',{},404],['/version/'+id+'x','GET',{},404],['/status/','GET',{},404]]) {
    // URL normalization of /version/../status is a valid /status path in WHATWG;
    // test an encoded slash instead of assuming a raw URL string is preserved.
    if(path==='/version/../status')continue;
    assert.equal((await handler(request(path,method,undefined,headers))).status,code,path);
  }
  assert.equal((await handler(request('/version/%2e%2e%2fstatus'))).status,404);
  assert.equal(calls.length,0);
});
test('complete bounded UTF-8 bodies, correct content type and immutable retry keys required',async()=>{
  const {handler,calls}=setup();
  const good={'X-Hub-Kind':'s','X-Hub-Request-Key':id};
  for(const [body,headers,code] of [['x',{},400],['x',{'X-Hub-Kind':'bad','X-Hub-Request-Key':id},400],
    ['x'.repeat(MAX_BYTES+1),good,400],['',good,400],['nul\0x',good,400]])
    assert.equal((await handler(request('/versions','POST',body,headers))).status,code);
  const r=request('/versions','POST','x',good);r.headers.set('Content-Type','application/json');assert.equal((await handler(r)).status,415);
  for(const length of ['2','0','-1','999999','1x']) {
    const r=request('/versions','POST','x',good);r.headers.set('Content-Length',length);assert.equal((await handler(r)).status,400);
  }
  // Incomplete bytes must be rejected before decoding, independently of the
  // NUL defense that would also notice zero-filled unreceived bytes.
  const short=request('/versions','POST','x',good);short.headers.set('Content-Length','2');
  const OriginalDecoder=globalThis.TextDecoder;let decodes=0;
  globalThis.TextDecoder=class extends OriginalDecoder {decode(...args){decodes++;return super.decode(...args);}};
  try {assert.equal((await handler(short)).status,400);assert.equal(decodes,0,'never decode an incomplete body');}
  finally {globalThis.TextDecoder=OriginalDecoder;}
  const badUTF=new Request(base+'/versions',{method:'POST',headers:{'X-Hub-Vault-Key':key,'X-Hub-Kind':'c','X-Hub-Request-Key':id,'Content-Length':'1','Content-Type':'text/plain'},body:new Uint8Array([255])});
  assert.equal((await handler(badUTF)).status,400);assert.equal(calls.length,0);
});
test('unexpected envelopes and failures are generic and never echo secrets/payloads',async()=>{
  for(const result of [null,{code:200,text:[]},{code:200,text:'x'.repeat(MAX_BYTES+1)},{code:200,text:'bad\0tail'},{code:999,text:'bad'}]) {
    const {handler}=setup(result);const r=await handler(request('/status'));assert.equal(r.status,503);assert.equal((await r.text()).includes(key),false);
  }
  const handler=createHandler(async()=>{throw new Error(key);},webcrypto);
  assert.equal(await (await handler(request('/status'))).text(),'Vault temporarily unavailable');
  const {handler:limited}=setup({code:429,text:'Retry later'});const r=await limited(request('/status'));assert.equal(r.headers.get('Retry-After'),'60');assert.equal(r.headers.get('Cache-Control'),'no-store');
});
test('database adapter pins origin, disables redirect, scopes authority and bounds entire response',async()=>{
  const calls=[];
  const rpc=databaseRpc('https://'+'a'.repeat(20)+'.supabase.co','SYNTHETIC_TEST_SECRET',async(url,options)=>{
    calls.push({url,options});return new Response(JSON.stringify({code:200,text:'ok'}));
  });
  assert.deepEqual(await rpc('hub_vault_status',{p_hash:'c'.repeat(64)}),{code:200,text:'ok'});
  assert.equal(calls[0].options.redirect,'error');assert.match(calls[0].url,/\/rest\/v1\/rpc\/hub_vault_status$/);
  for(const op of ['hub_vault_approve','agent_notes_checkpoint','agent_notes_submit','unrelated'])await assert.rejects(()=>rpc(op,{}));
  assert.equal(calls.length,1);
  assert.throws(()=>databaseRpc('http://example.test','x'));assert.throws(()=>databaseRpc('https://'+'a'.repeat(20)+'.supabase.co',''));
  const huge=databaseRpc('https://'+'a'.repeat(20)+'.supabase.co','TEST',async()=>new Response('x'.repeat(MAX_BYTES*3+1)));
  await assert.rejects(()=>huge('hub_vault_status',{}));
});
