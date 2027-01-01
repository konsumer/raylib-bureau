// Threads need the headers Cross-Origin-Opener-Policy and Cross-Origin-Embedder-Policy. On a host that can't
// send them, like GitHub Pages, this adds them in a service worker, and reloads the page once. Where the host
// does send them, like `deno run web`, it does nothing.

if (typeof window === 'undefined') {
  self.addEventListener('install', () => self.skipWaiting())
  self.addEventListener('activate', (event) => event.waitUntil(self.clients.claim()))
  self.addEventListener('fetch', (event) => {
    const { request } = event
    if (request.cache === 'only-if-cached' && request.mode !== 'same-origin') return
    event.respondWith(
      fetch(request).then((response) => {
        if (response.status === 0) return response
        const headers = new Headers(response.headers)
        headers.set('Cross-Origin-Opener-Policy', 'same-origin')
        headers.set('Cross-Origin-Embedder-Policy', 'require-corp')
        return new Response(response.body, { status: response.status, statusText: response.statusText, headers })
      })
    )
  })
} else if (!window.crossOriginIsolated && window.isSecureContext && navigator.serviceWorker) {
  const reloadOnce = () => {
    if (sessionStorage.getItem('coi')) return
    sessionStorage.setItem('coi', 'reloaded')
    window.location.reload()
  }
  navigator.serviceWorker
    .register(document.currentScript.src)
    .then(() => navigator.serviceWorker.ready)
    .then(reloadOnce)
} else {
  sessionStorage.removeItem('coi')
}
