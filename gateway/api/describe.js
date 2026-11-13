// POST /api/describe - asks Claude to describe a stored image.
// Body: { "id": "<media id>", "prompt": "<optional question about the image>" }
import Anthropic from '@anthropic-ai/sdk';
import { json, preflight, requireToken } from '../lib/http.js';
import { loadJpeg } from '../lib/storage.js';

const MODEL = process.env.ANTHROPIC_MODEL || 'claude-opus-5-5';
const DEFAULT_PROMPT =
  '这是一个可穿戴/桌面感知设备的摄像头刚拍下的画面。用两三句中文描述你看到的场景：有什么物体、人在做什么、环境如何。只描述看得到的内容，不确定的地方直接说不确定。';
const MAX_PROMPT_CHARS = 2000;

export function OPTIONS() {
  return preflight();
}

export async function POST(request) {
  const denied = requireToken(request, 'GATEWAY_WEB_TOKEN');
  if (denied) return denied;
  if (!process.env.ANTHROPIC_API_KEY) {
    return json(503, { ok: false, error: 'ANTHROPIC_API_KEY is not configured' });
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

  const client = new Anthropic();
  try {
    const response = await client.beta.messages.create({
      model: MODEL,
      max_tokens: 16000,
      // A short visual description does not need deep reasoning
      output_config: { effort: 'low' },
      // If a safety classifier declines, let the API retry on a fallback model
      betas: ['server-side-fallback-2026-07-01'],
      fallbacks: 'default',
      messages: [
        {
          role: 'user',
          content: [
            {
              type: 'image',
              source: { type: 'base64', media_type: 'image/jpeg', data: image.toString('base64') },
            },
            { type: 'text', text: prompt },
          ],
        },
      ],
    });

    if (response.stop_reason === 'refusal') {
      return json(422, { ok: false, error: 'the model declined to describe this image' });
    }
    const text = response.content
      .filter(block => block.type === 'text')
      .map(block => block.text)
      .join('\n')
      .trim();
    return json(200, { ok: true, text, model: response.model });
  } catch (error) {
    if (error instanceof Anthropic.AuthenticationError) {
      return json(502, { ok: false, error: 'the Anthropic API key was rejected' });
    }
    if (error instanceof Anthropic.RateLimitError) {
      return json(429, { ok: false, error: 'rate limited by the model API, try again shortly' });
    }
    if (error instanceof Anthropic.APIError) {
      console.error(`[describe] API error ${error.status}: ${error.message}`);
      return json(502, { ok: false, error: `model API error ${error.status}` });
    }
    throw error;
  }
}
