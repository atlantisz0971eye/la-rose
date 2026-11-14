// POST /api/media - the board uploads one JPEG, gets back a media id.
import { json, preflight, requireToken } from '../lib/http.js';
import { pruneExpired, saveJpeg } from '../lib/storage.js';

const MAX_BYTES = 2 * 1024 * 1024;

export function OPTIONS() {
  return preflight();
}

export async function POST(request) {
  const denied = requireToken(request, 'GATEWAY_DEVICE_TOKEN');
  if (denied) return denied;

  const declared = Number(request.headers.get('content-length') || 0);
  if (declared > MAX_BYTES) return json(413, { ok: false, error: 'image too large' });

  const bytes = Buffer.from(await request.arrayBuffer());
  if (bytes.length === 0) return json(400, { ok: false, error: 'empty body' });
  if (bytes.length > MAX_BYTES) return json(413, { ok: false, error: 'image too large' });
  // Every JPEG starts with the SOI marker FF D8
  if (bytes[0] !== 0xff || bytes[1] !== 0xd8) {
    return json(415, { ok: false, error: 'body is not a JPEG image' });
  }

  const id = await saveJpeg(bytes);
  const device = request.headers.get('x-device-id') || 'unknown';
  console.log(`[media] stored ${id} from ${device}, ${bytes.length} bytes`);

  // Housekeeping must never fail an upload that already succeeded
  try {
    const removed = await pruneExpired();
    if (removed) console.log(`[media] removed ${removed} expired item(s)`);
  } catch (error) {
    console.error('[media] cleanup failed:', error?.message || error);
  }
  return json(201, { ok: true, id, bytes: bytes.length });
}
