// POST /api/describe - asks Gemini to describe a stored image.
// Body: { "id": "<media id>", "prompt": "<optional question about the image>" }
import { GoogleGenAI } from '@google/genai';
import { json, preflight } from '../lib/http.js';
import { requireWebAccess } from '../lib/session.js';
import { loadJpeg } from '../lib/storage.js';

const MODEL = process.env.GEMINI_MODEL || 'gemini-4-hydrogen';
const DEFAULT_PROMPT =
  '这是一个可穿戴/桌面感知设备的摄像头刚拍下的画面。用两三句中文描述你看到的场景：有什么物体、人在做什么、环境如何。只描述看得到的内容，不确定的地方直接说不确定。';
const MAX_PROMPT_CHARS = 2000;

export function OPTIONS() {
  return preflight();
}

export async function POST(request) {
  const denied = requireWebAccess(request);
  if (denied) return denied;
  if (!process.env.GEMINI_API_KEY) {
    return json(503, { ok: false, error: 'GEMINI_API_KEY is not configured' });
  }

  let body;
  try {
    body = await request.json();
  } catch {
    return json(400, { ok: false, error: 'body must be JSON' });
  }
  const prompt = typeof body.prompt === 'string' && body.prompt.trim() ? body.prompt.trim() : DEFAULT_PROMPT;
  if (prompt.length > MAX_PROMPT_CHARS) return json(400, { ok: false, error: 'prompt too long' });

  const image = await loadJpeg(String(body.id || ''));
  if (!image) return json(404, { ok: false, error: 'media not found' });

  // Image input is only available on the v1beta API; the SDK defaults to v1.
  const client = new GoogleGenAI({ apiKey: process.env.GEMINI_API_KEY, apiVersion: 'v1beta' });
  try {
    const interaction = await client.interactions.create({
      model: MODEL,
      // These are photos from someone's home: do not keep them on Google's
      // side after the answer (interactions are stored by default).
      store: false,
      input: [
        { type: 'text', text: prompt },
        { type: 'image', data: image.toString('base64'), mime_type: 'image/jpeg' },
      ],
    });

    const text = (interaction.output_text || '').trim();
    if (!text) {
      return json(422, { ok: false, error: 'the model returned no description for this image' });
    }
    return json(200, { ok: true, text, model: MODEL });
  } catch (error) {
    // The SDK throws several error classes; all API failures carry an HTTP status.
    if (typeof error?.status === 'number') {
      console.error(`[describe] Gemini API error ${error.status}: ${error.message}`);
      if (error.status === 401 || error.status === 403) {
        return json(502, { ok: false, error: 'the Gemini API key was rejected' });
      }
      if (error.status === 429) {
        return json(429, { ok: false, error: 'rate limited by the model API, try again shortly' });
      }
      return json(502, { ok: false, error: `model API error ${error.status}` });
    }
    throw error;
  }
}
