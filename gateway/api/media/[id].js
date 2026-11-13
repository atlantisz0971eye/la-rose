// GET /api/media/<id> - a web page reads back one stored JPEG.
import { binary, json, lastSegment, preflight, requireToken } from '../../lib/http.js';
import { loadJpeg } from '../../lib/storage.js';

export function OPTIONS() {
  return preflight();
}

export async function GET(request) {
  const denied = requireToken(request, 'GATEWAY_WEB_TOKEN');
  if (denied) return denied;

  const bytes = await loadJpeg(lastSegment(request));
  if (!bytes) return json(404, { ok: false, error: 'media not found' });
  return binary(bytes, 'image/jpeg');
}
