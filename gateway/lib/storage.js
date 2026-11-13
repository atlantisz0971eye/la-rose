// Media storage. Uses Vercel Blob when BLOB_READ_WRITE_TOKEN is set, and
// local disk (.data/media) otherwise so the gateway runs without any cloud
// account during development.
import { randomUUID } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';

const LOCAL_DIR = path.join(process.cwd(), '.data', 'media');
const ID_PATTERN = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

const useBlob = () => Boolean(process.env.BLOB_READ_WRITE_TOKEN);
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
      access: 'public',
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
    const { head } = await import('@vercel/blob');
    let meta;
    try {
      meta = await head(blobPath(id));
    } catch {
      return null;
    }
    const response = await fetch(meta.url);
    if (!response.ok) return null;
    return Buffer.from(await response.arrayBuffer());
  }

  try {
    return await readFile(path.join(LOCAL_DIR, `${id}.jpg`));
  } catch {
    return null;
  }
}
