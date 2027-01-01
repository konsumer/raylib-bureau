/** Serves the web build, with the headers that its threads need. */
import { extname, fromFileUrl, join, normalize } from '@std/path'

const SITE = fromFileUrl(new URL('../build/web/site', import.meta.url))
const PORT = Number(Deno.env.get('PORT') ?? 8080)

const TYPES: Record<string, string> = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.wasm': 'application/wasm'
}

Deno.serve({ port: PORT, hostname: '127.0.0.1', onListen: () => console.log(`http://localhost:${PORT}`) }, async (request) => {
  const path = decodeURIComponent(new URL(request.url).pathname)
  const file = join(SITE, normalize(path.endsWith('/') ? `${path}index.html` : path))
  const headers = {
    'Content-Type': TYPES[extname(file)] ?? 'application/octet-stream',
    'Cache-Control': 'no-cache',
    'Cross-Origin-Opener-Policy': 'same-origin',
    'Cross-Origin-Embedder-Policy': 'require-corp'
  }
  try {
    return new Response((await Deno.open(file)).readable, { headers })
  } catch {
    return new Response('not found', { status: 404, headers })
  }
})
