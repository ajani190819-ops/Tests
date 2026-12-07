/* Manual, optional vault service. Separate capability and RPCs from Notes.
   Public clients never receive database/service credentials. No browser writes,
   redirects, background syncing, telemetry or automatic restores. */
const KEY = /^v_[a-f0-9]{64}$/;
const ID = /^[a-f0-9]{32}$/;
export const MAX_BYTES = 32768;
function reply(text, status = 200) {
  return new Response(text, { status, headers: {
    'Content-Type': 'text/plain; charset=utf-8', 'Cache-Control': 'no-store',
    'X-Content-Type-Options': 'nosniff', 'Referrer-Policy': 'no-referrer',
    ...(status === 429 ? { 'Retry-After': '60' } : {}),
  }});
}
async function bodyText(request) {
  const length = request.headers.get('Content-Length') || '';
  if (!/^[0-9]{1,5}$/.test(length) || +length < 1 || +length > MAX_BYTES || !request.body) return null;
  const reader = request.body.getReader(), bytes = new Uint8Array(+length);
  let used = 0, expired = false;
  const timer = setTimeout(() => { expired = true; void reader.cancel().catch(() => {}); }, 10000);
  try {
    for (;;) {
      const {value, done} = await reader.read();
      if (done) break;
      if (used + value.byteLength > bytes.length) { await reader.cancel(); return null; }
      bytes.set(value, used); used += value.byteLength;
    }
    if (expired || used !== bytes.length) return null;
    const text = new TextDecoder('utf-8', {fatal: true}).decode(bytes);
    return text && !text.includes('\0') ? text : null;
  } catch { return null; }
  finally { clearTimeout(timer); reader.releaseLock(); }
}
export function createHandler(rpc, cryptoImpl = globalThis.crypto) {
  return async request => {
    try {
      const url = new URL(request.url);
      const match = /^\/(?:functions\/v1\/)?hub-vault(\/.*)?$/.exec(url.pathname);
      if (!match || url.search) return reply('Not found', 404);
      const path = match[1] || '/';
      if (path === '/health' && request.method === 'GET') return reply('ok');
      if (request.headers.has('Origin')) return reply('Browser access refused', 403);
      const key = request.headers.get('X-Hub-Vault-Key') || '';
      if (!KEY.test(key)) return reply('Vault authentication required', 401);
      const digest = await cryptoImpl.subtle.digest('SHA-256', new TextEncoder().encode(key));
      const hash = Array.from(new Uint8Array(digest), b => b.toString(16).padStart(2, '0')).join('');
      let result;
      if (path === '/status' && request.method === 'GET') {
        result = await rpc('hub_vault_status', {p_hash: hash});
      } else {
        const args = {p_hash: hash, p_op: '', p_id: '', p_kind: '', p_body: '', p_request: ''};
        const id = path.startsWith('/version/') ? path.slice(9) : '';
        if (path === '/versions' && request.method === 'GET') args.p_op = 'list';
        else if (ID.test(id) && ['GET', 'DELETE'].includes(request.method)) {
          args.p_op = request.method === 'GET' ? 'get' : 'delete'; args.p_id = id;
        } else if (path === '/versions' && request.method === 'POST') {
          if ((request.headers.get('Content-Type') || '').split(';')[0].trim().toLowerCase() !== 'text/plain')
            return reply('text/plain required', 415);
          args.p_kind = request.headers.get('X-Hub-Kind') || '';
          args.p_request = request.headers.get('X-Hub-Request-Key') || '';
          if (!['s','c'].includes(args.p_kind) || !ID.test(args.p_request)) return reply('Invalid snapshot request', 400);
          args.p_body = await bodyText(request);
          if (args.p_body === null) return reply('Invalid or incomplete snapshot', 400);
          args.p_op = 'put';
        } else return reply('Not found', 404);
        result = await rpc('hub_vault_request', args);
      }
      if (!result || !Number.isInteger(result.code) || result.code < 200 || result.code > 599 ||
          typeof result.text !== 'string' || result.text.length > MAX_BYTES || result.text.includes('\0'))
        throw new Error('Invalid response');
      return reply(result.text, result.code);
    } catch { return reply('Vault temporarily unavailable', 503); }
  };
}
export function databaseRpc(base, secret, fetchImpl = fetch) {
  if (!/^https:\/\/[a-z]{20}\.supabase\.co$/.test(base || '') || !secret) throw new Error('Vault configuration unavailable');
  return async (name, args) => {
    if (!['hub_vault_status','hub_vault_request'].includes(name)) throw new Error('Operator API not exposed');
    const response = await fetchImpl(`${base}/rest/v1/rpc/${name}`, {
      method: 'POST', redirect: 'error', signal: AbortSignal.timeout(5000),
      headers: {apikey: secret, Authorization: `Bearer ${secret}`, 'Content-Type': 'application/json'},
      body: JSON.stringify(args),
    });
    if (!response.ok) throw new Error('Database unavailable');
    /* Envelopes escape newlines; cap before JSON parsing, including a complete
       read. Database bodies are already bounded by the RPC. */
    const reader = response.body.getReader(); const parts = []; let size = 0;
    try {
      for (;;) {
        const {value, done} = await reader.read(); if (done) break;
        size += value.byteLength;
        if (size > MAX_BYTES * 3) { await reader.cancel(); throw new Error('Invalid envelope'); }
        parts.push(value);
      }
    } finally { reader.releaseLock(); }
    const bytes = new Uint8Array(size); let at = 0;
    for (const part of parts) { bytes.set(part, at); at += part.byteLength; }
    return JSON.parse(new TextDecoder('utf-8', {fatal: true}).decode(bytes));
  };
}
if (typeof Deno !== 'undefined')
  Deno.serve(createHandler(databaseRpc(Deno.env.get('SUPABASE_URL'), Deno.env.get('SUPABASE_SERVICE_ROLE_KEY'))));
