// Media storage. Uses a private Vercel Blob store when one is connected to
// the project, and local disk (.data/media) otherwise so the gateway runs
// without any cloud account during development.
import { randomUUID } from 'node:crypto';
import { mkdir, readFile, readdir, stat, unlink, writeFile } from 'node:fs/promises';
import path from 'node:path';

const LOCAL_DIR = path.join(process.cwd(), '.data', 'media');
const ID_PATTERN = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;

// A connected store sets BLOB_STORE_ID (the SDK then authenticates on its
// own); older setups provide BLOB_READ_WRITE_TOKEN instead.
const useBlob = () => Boolean(process.env.BLOB_STORE_ID || process.env.BLOB_READ_WRITE_TOKEN);
const BLOB_PREFIX = 'media/';
const blobPath = id => `${BLOB_PREFIX}${id}.jpg`;

// Photos are kept this many days; MEDIA_RETENTION_DAYS=0 keeps them forever.
const DEFAULT_RETENTION_DAYS = 7;
const LIST_PAGE_SIZE = 1000;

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

export function retentionDays() {
  const raw = process.env.MEDIA_RETENTION_DAYS;
  if (raw === undefined || raw === '') return DEFAULT_RETENTION_DAYS;
  const days = Number(raw);
  return Number.isFinite(days) && days >= 0 ? days : DEFAULT_RETENTION_DAYS;
}

// Deletes media older than the retention period and returns how many were
// removed. Runs after each upload, so nothing needs to be scheduled.
export async function pruneExpired(now = Date.now()) {
  const days = retentionDays();
  if (days === 0) return 0;
  const cutoff = now - days * 24 * 60 * 60 * 1000;

  if (useBlob()) {
    const { del, list } = await import('@vercel/blob');
    const expired = [];
    let cursor;
    do {
      const page = await list({ prefix: BLOB_PREFIX, limit: LIST_PAGE_SIZE, cursor });
      for (const blob of page.blobs) {
        if (new Date(blob.uploadedAt).getTime() < cutoff) expired.push(blob.url);
      }
      cursor = page.hasMore ? page.cursor : undefined;
    } while (cursor);
    if (expired.length) await del(expired);
    return expired.length;
  }

  let names;
  try {
    names = await readdir(LOCAL_DIR);
  } catch {
    return 0;  // nothing stored yet
  }
  let removed = 0;
  for (const name of names) {
    if (!name.endsWith('.jpg')) continue;
    const file = path.join(LOCAL_DIR, name);
    if ((await stat(file)).mtimeMs < cutoff) {
      await unlink(file);
      removed++;
    }
  }
  return removed;
}
