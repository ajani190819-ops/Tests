/* Public HTTPS boundary; the database and operator APIs are NOT public.
   No service credential is returned to the native app or written to logs. */
export const MAX_NOTE_BYTES = 64000;
const DEVICE = /^d_[a-f0-9]{64}$/;
const KEY = /^[A-Za-z0-9_-]{8,80}$/;
const RECEIPT = /^r_[A-Za-z0-9_-]{16,77}$/;

function response(body, status = 200, text = false) {
  return new Response(text ? body : JSON.stringify(body), { status, headers: {
    'Content-Type': text ? 'text/plain; charset=utf-8' : 'application/json; charset=utf-8',
    'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff',
    'Referrer-Policy': 'no-referrer', ...(status === 429 ? { 'Retry-After': '60' } : {}),
  }});
}
async function deviceHash(request, optional, cryptoImpl) {
  const key = request.headers.get('X-Agent-Device-Key');
  if (key === null && optional) return null;
  if (!key || !DEVICE.test(key)) return false;
  const bytes = await cryptoImpl.subtle.digest('SHA-256', new TextEncoder().encode(key));
  return Array.from(new Uint8Array(bytes), b => b.toString(16).padStart(2, '0')).join('');
}
async function boundedBody(request) {
  const length = request.headers.get('Content-Length') || '';
  if (!/^[0-9]{1,5}$/.test(length) || +length < 1 || +length > MAX_NOTE_BYTES || !request.body)
    return null;
  const reader = request.body.getReader();
  const parts = []; let size = 0, expired = false;
  const timer = setTimeout(() => { expired = true; void reader.cancel().catch(() => {}); }, 10000);
  try {
    for (;;) {
      const { value, done } = await reader.read();
      if (done) break;
      size += value.byteLength;
      if (size > +length || size > MAX_NOTE_BYTES) { await reader.cancel(); return null; }
      parts.push(value);
    }
    if (expired || size !== +length) return null;
    const bytes = new Uint8Array(size); let offset = 0;
    for (const part of parts) { bytes.set(part, offset); offset += part.byteLength; }
    const text = new TextDecoder('utf-8', { fatal: true }).decode(bytes);
    return text.trim() && !text.includes('\0') ? text : null;
  } catch { return null; }
  finally { clearTimeout(timer); reader.releaseLock(); }
}
export function createHandler(rpc, cryptoImpl = globalThis.crypto) {
  return async request => {
    try {
      const url = new URL(request.url);
      const match = /^\/(?:functions\/v1\/)?agent-notes(\/.*)?$/.exec(url.pathname);
      if (!match || url.search) return response({ error: 'not found' }, 404);
      const path = match[1] || '/';
      if (request.method !== 'GET' && request.method !== 'POST')
        return response({ error: 'method not allowed' }, 405);
      if (request.method === 'GET' && path === '/health') return response('ok', 200, true);
      let result;
      if (request.method === 'GET' && path === '/status') {
        const hash = await deviceHash(request, true, cryptoImpl);
        if (hash === false) return response({ error: 'device authentication required' }, 401);
        result = await rpc('agent_notes_status', { p_device_hash: hash });
      } else if (request.method === 'GET' && path.startsWith('/receipt/')) {
        const hash = await deviceHash(request, false, cryptoImpl);
        if (!hash) return response({ error: 'device authentication required' }, 401);
        const receipt = path.slice('/receipt/'.length);
        if (!RECEIPT.test(receipt)) return response({ error: 'receipt not found' }, 404);
        result = await rpc('agent_notes_receipt', { p_device_hash: hash, p_receipt: receipt });
      } else if (request.method === 'POST' && path === '/note') {
        if (request.headers.has('Origin')) return response({ error: 'browser writes refused' }, 403);
        const hash = await deviceHash(request, false, cryptoImpl);
        if (!hash) return response({ error: 'device authentication required' }, 401);
        if ((request.headers.get('Content-Type') || '').split(';')[0].trim().toLowerCase() !== 'text/plain')
          return response({ error: 'text/plain required' }, 415);
        const key = request.headers.get('X-Agent-Note-Key') || '';
        if (!KEY.test(key)) return response({ error: 'invalid note key' }, 400);
        const body = await boundedBody(request);
        if (body === null) return response({ error: 'invalid or incomplete note' }, 400);
        result = await rpc('agent_notes_submit', { p_device_hash: hash, p_key: key, p_body: body });
      } else return response({ error: 'not found' }, 404);
      if (!result || !Number.isInteger(result.code) || result.code < 200 || result.code > 599 ||
          !result.body || typeof result.body !== 'object' || Array.isArray(result.body))
        throw new Error('invalid database envelope');
      return response(result.body, result.code);
    } catch { return response({ error: 'receiver temporarily unavailable' }, 503); }
  };
}
export function databaseRpc(base, secret, fetchImpl = fetch) {
  if (!/^https:\/\/[a-z]{20}\.supabase\.co$/.test(base || '') || !secret)
    throw new Error('receiver configuration unavailable');
  return async (name, args) => {
    if (!['agent_notes_status', 'agent_notes_receipt', 'agent_notes_submit'].includes(name))
      throw new Error('operator API not exposed');
    const reply = await fetchImpl(`${base}/rest/v1/rpc/${name}`, {
      method: 'POST', redirect: 'error', signal: AbortSignal.timeout(5000),
      headers: { apikey: secret, Authorization: `Bearer ${secret}`, 'Content-Type': 'application/json' },
      body: JSON.stringify(args),
    });
    if (!reply.ok) throw new Error('database unavailable');
    const text = await reply.text();
    if (text.length > 4096) throw new Error('invalid database envelope');
    return JSON.parse(text);
  };
}
if (typeof Deno !== 'undefined') {
  Deno.serve(createHandler(databaseRpc(Deno.env.get('SUPABASE_URL'), Deno.env.get('SUPABASE_SERVICE_ROLE_KEY'))));
}
