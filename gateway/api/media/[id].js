// GET /api/media/<id> - a signed-in page (or a service with the web token)
// reads back one stored JPEG.
import { binary, json, lastSegment, preflight } from '../../lib/http.js';
import { requireWebAccess } from '../../lib/session.js';
import { loadJpeg } from '../../lib/storage.js';

export function OPTIONS() {
  return preflight();
}

export async function GET(request) {
  const denied = requireWebAccess(request);
  if (denied) return denied;

  const bytes = await loadJpeg(lastSegment(request));
  if (!bytes) return json(404, { ok: false, error: 'media not found' });
  return binary(bytes, 'image/jpeg');
}
