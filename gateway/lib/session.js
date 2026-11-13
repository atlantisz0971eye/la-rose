// Browser sessions: one access key is exchanged for a signed, httpOnly
// cookie. Same scheme as the Alex Workspace login.
import { createHmac, timingSafeEqual } from 'node:crypto';
import { json, requireToken } from './http.js';

export const SESSION_COOKIE = 'larose_session';
const SESSION_AGE_SECONDS = 30 * 24 * 60 * 60;
const MIN_ACCESS_KEY_LENGTH = 20;
const MIN_SESSION_SECRET_LENGTH = 32;

function secrets() {
  const accessKey = process.env.GATEWAY_ACCESS_KEY;
  const sessionSecret = process.env.GATEWAY_SESSION_SECRET;
  return accessKey && accessKey.length >= MIN_ACCESS_KEY_LENGTH
    && sessionSecret && sessionSecret.length >= MIN_SESSION_SECRET_LENGTH
    ? { accessKey, sessionSecret }
    : null;
}

export function sessionsConfigured() {
  return secrets() !== null;
}

function equal(a, b) {
  const left = Buffer.from(a);
  const right = Buffer.from(b);
  return left.length === right.length && timingSafeEqual(left, right);
}

const sign = (payload, secret) =>
  createHmac('sha256', secret).update(`la-rose-gateway:${payload}`).digest('base64url');

export function accessKeyMatches(value) {
  const config = secrets();
  return Boolean(config) && typeof value === 'string' && equal(value, config.accessKey);
}

// Cookie attributes. Secure is left off only for plain-HTTP local development.
function cookieAttributes(maxAge) {
  const secure = process.env.VERCEL || process.env.NODE_ENV === 'production' ? '; Secure' : '';
  return `Path=/; HttpOnly; SameSite=Strict; Max-Age=${maxAge}${secure}`;
}

// `expires.signature`: the signature covers the expiry time.
export function sessionCookie() {
  const config = secrets();
  if (!config) throw new Error('gateway sessions are not configured');
  const expiresAt = String(Math.floor(Date.now() / 1000) + SESSION_AGE_SECONDS);
  const value = `${expiresAt}.${sign(expiresAt, config.sessionSecret)}`;
  return `${SESSION_COOKIE}=${value}; ${cookieAttributes(SESSION_AGE_SECONDS)}`;
}

export function clearedSessionCookie() {
  return `${SESSION_COOKIE}=; ${cookieAttributes(0)}`;
}

function readCookie(request, name) {
  const header = request.headers.get('cookie') || '';
  for (const part of header.split(';')) {
    const index = part.indexOf('=');
    if (index > 0 && part.slice(0, index).trim() === name) return part.slice(index + 1).trim();
  }
  return '';
}

export function hasSession(request) {
  const config = secrets();
  const value = readCookie(request, SESSION_COOKIE);
  if (!config || !value) return false;

  const parts = value.split('.');
  if (parts.length !== 2) return false;
  const [expiresAt, provided] = parts;
  const now = Math.floor(Date.now() / 1000);
  const live = /^\d+$/.test(expiresAt) && Number(expiresAt) > now && Number(expiresAt) <= now + SESSION_AGE_SECONDS;
  return live && equal(provided, sign(expiresAt, config.sessionSecret));
}

// Web callers are either a signed-in browser on this origin (session cookie)
// or another service holding GATEWAY_WEB_TOKEN. Returns null when allowed,
// otherwise the error response to send.
export function requireWebAccess(request) {
  if (hasSession(request)) return null;
  if (request.headers.get('authorization')) return requireToken(request, 'GATEWAY_WEB_TOKEN');
  return json(401, { ok: false, error: 'sign in required' });
}
