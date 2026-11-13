// Media storage. Uses a private Vercel Blob store when one is connected to
// the project, and local disk (.data/media) otherwise so the gateway runs
// without any cloud account during development.
import { randomUUID } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';

const LOCAL_DIR = path.join(process.cwd(), '.data', 'media');
const ID_PATTERN = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

// A connected store sets BLOB_STORE_ID (the SDK then authenticates on its
// own); older setups provide BLOB_READ_WRITE_TOKEN instead.
const useBlob = () => Boolean(process.env.BLOB_STORE_ID || process.env.BLOB_READ_WRITE_TOKEN);
const blobPath = id => `media/${id}.jpg`;

// IDs are random UUIDs: unguessable, and safe to use in a file path.
export function isValidId(id) {
  return ID_PATTERN.test(id);
}

export async function saveJpeg(bytes) {
  const id = randomUUID();
  if (useBlob()) {
    const { put } = await import('@vercel/blob');
    await put(blobPath(id), bytes, {
      // Photos from someone's home: readable only through this gateway
      access: 'private',
      addRandomSuffix: false,
      contentType: 'image/jpeg',
    });
  } else {
    await mkdir(LOCAL_DIR, { recursive: true });
    await writeFile(path.join(LOCAL_DIR, `${id}.jpg`), bytes);
  }
  return id;
}

// Returns the JPEG bytes, or null when the id does not exist.
export async function loadJpeg(id) {
  if (!isValidId(id)) return null;

  if (useBlob()) {
    const { get } = await import('@vercel/blob');
    const result = await get(blobPath(id), { access: 'private' });
    if (!result || !result.stream) return null;
    return Buffer.from(await new Response(result.stream).arrayBuffer());
  }

  try {
    return await readFile(path.join(LOCAL_DIR, `${id}.jpg`));
  } catch {
    return null;
  }
}
