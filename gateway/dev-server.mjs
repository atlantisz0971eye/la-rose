// Local development server. Runs the same handlers Vercel runs in
// production (api/*.js) and serves public/ as static files.
//
//   npm run dev            -> http://localhost:3210
//
// It listens on all interfaces so the board can reach it over the LAN.
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.dirname(fileURLToPath(import.meta.url));
const PORT = Number(process.env.PORT || 3210);

// Handlers resolve storage paths from the working directory, as on Vercel.
process.chdir(root);

// Minimal .env.local loader (KEY=value lines); real env vars take priority.
const envFile = path.join(root, '.env.local');
if (existsSync(envFile)) {
  for (const line of readFileSync(envFile, 'utf8').split('\n')) {
    const match = /^\s*([A-Z0-9_]+)\s*=\s*(.*)\s*$/.exec(line);
    if (!match || line.trim().startsWith('#')) continue;
    const value = match[2].replace(/^["']|["']$/g, '');
    if (value && process.env[match[1]] === undefined) process.env[match[1]] = value;
  }
}

const ROUTES = [
  { pattern: /^\/api\/media$/, module: './api/media.js' },
  { pattern: /^\/api\/media\/[^/]+$/, module: './api/media/[id].js' },
  { pattern: /^\/api\/describe$/, module: './api/describe.js' },
  { pattern: /^\/api\/session$/, module: './api/session.js' },
];

const STATIC_TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
};

async function readBody(req) {
  const chunks = [];
  for await (const chunk of req) chunks.push(chunk);
  return Buffer.concat(chunks);
}

async function handleApi(req, res, route, url) {
  const handlers = await import(route.module);
  const handler = handlers[req.method];
  if (!handler) {
    res.writeHead(405, { 'Content-Type': 'application/json' });
    return res.end(JSON.stringify({ ok: false, error: 'method not allowed' }));
  }
  const hasBody = req.method !== 'GET' && req.method !== 'HEAD';
  const request = new Request(url, {
    method: req.method,
    headers: req.headers,
    body: hasBody ? await readBody(req) : undefined,
  });
  const response = await handler(request);
  const headers = Object.fromEntries(response.headers);
  const cookies = response.headers.getSetCookie();
  if (cookies.length) headers['set-cookie'] = cookies;
  res.writeHead(response.status, headers);
  res.end(Buffer.from(await response.arrayBuffer()));
}

async function handleStatic(res, pathname) {
  const relative = pathname === '/' ? 'index.html' : pathname.slice(1);
  const file = path.join(root, 'public', relative);
  // Refuse anything that resolves outside public/
  if (!file.startsWith(path.join(root, 'public') + path.sep)) {
    res.writeHead(403);
    return res.end();
  }
  try {
    const data = await readFile(file);
    res.writeHead(200, { 'Content-Type': STATIC_TYPES[path.extname(file)] || 'application/octet-stream' });
    res.end(data);
  } catch {
    res.writeHead(404, { 'Content-Type': 'text/plain' });
    res.end('not found');
  }
}

createServer(async (req, res) => {
  const url = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
  try {
    const route = ROUTES.find(r => r.pattern.test(url.pathname));
    if (route) await handleApi(req, res, route, url);
    else await handleStatic(res, url.pathname);
  } catch (error) {
    console.error('[dev-server]', error?.stack || error);
    if (!res.headersSent) res.writeHead(500, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ ok: false, error: 'internal error' }));
  }
}).listen(PORT, '0.0.0.0', () => {
  console.log(`La Rose gateway (dev) on http://localhost:${PORT}`);
});
