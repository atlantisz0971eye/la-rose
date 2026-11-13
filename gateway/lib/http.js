// Small helpers shared by the API handlers: JSON responses, CORS, bearer auth.
import { timingSafeEqual } from 'node:crypto';

// Pages on other origins (the other Vercel projects) call this gateway with a
// bearer token, never cookies, so allowing any origin does not leak a session.
const CORS_HEADERS = {
  'Access-Control-Allow-Origin': '*',
  'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
  'Access-Control-Allow-Headers': 'Authorization, Content-Type',
  'Access-Control-Max-Age': '86400',
};

export function json(status, body) {
  return new Response(JSON.stringify(body), {
    status,
    headers: { 'Content-Type': 'application/json', ...CORS_HEADERS },
  });
}

export function binary(bytes, contentType) {
  return new Response(bytes, {
    status: 200,
    headers: { 'Content-Type': contentType, 'Cache-Control': 'private, no-store', ...CORS_HEADERS },
  });
}

export function preflight() {
  return new Response(null, { status: 204, headers: CORS_HEADERS });
}

function safeEqual(a, b) {
  const left = Buffer.from(a);
  const right = Buffer.from(b);
  return left.length === right.length && timingSafeEqual(left, right);
}

// Returns null when the request carries the expected bearer token, otherwise
// the error response to send. An unset token on the server rejects everyone.
export function requireToken(request, envName) {
  const expected = process.env[envName];
  if (!expected) return json(503, { ok: false, error: `${envName} is not configured` });

  const header = request.headers.get('authorization') || '';
  const match = /^Bearer\s+(.+)$/i.exec(header);
  if (!match || !safeEqual(match[1].trim(), expected)) {
    return json(401, { ok: false, error: 'invalid or missing token' });
  }
  return null;
}

// Last path segment, for dynamic routes such as /api/media/<id>.
export function lastSegment(request) {
  const parts = new URL(request.url).pathname.split('/').filter(Boolean);
  return decodeURIComponent(parts[parts.length - 1] || '');
}
