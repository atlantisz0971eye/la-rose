// Browser sign-in for pages served by this gateway.
//   GET    /api/session  -> whether signed in; when signed in, the MQTT
//                           connection details the page needs
//   POST   /api/session  -> { "accessKey": "..." } starts a session
//   DELETE /api/session  -> signs out
import { json } from '../lib/http.js';
import {
  accessKeyMatches,
  clearedSessionCookie,
  hasSession,
  sessionCookie,
  sessionsConfigured,
} from '../lib/session.js';

// MQTT account for web pages (EMQX "larose-web"). Handed only to signed-in
// browsers so the password never has to be typed into or stored by a page.
function mqttSettings() {
  const { MQTT_WEB_HOST: host, MQTT_WEB_USER: username, MQTT_WEB_PASS: password } = process.env;
  if (!host || !username || !password) return null;
  return { host, port: Number(process.env.MQTT_WEB_PORT || 8084), username, password };
}

function withCookie(response, cookie) {
  response.headers.append('Set-Cookie', cookie);
  return response;
}

export function GET(request) {
  const authorized = hasSession(request);
  const body = { ok: true, configured: sessionsConfigured(), authorized };
  if (authorized) body.mqtt = mqttSettings();
  return json(200, body);
}

export async function POST(request) {
  if (!sessionsConfigured()) {
    return json(503, { ok: false, error: 'sign-in is not configured on the gateway' });
  }
  let body;
  try {
    body = await request.json();
  } catch {
    return json(400, { ok: false, error: 'body must be JSON' });
  }
  if (!accessKeyMatches(body.accessKey)) {
    return json(401, { ok: false, error: 'wrong access key' });
  }
  return withCookie(json(200, { ok: true, authorized: true, mqtt: mqttSettings() }), sessionCookie());
}

export function DELETE() {
  return withCookie(json(200, { ok: true, authorized: false }), clearedSessionCookie());
}
