const VERSION = "1";
const CACHE = "market-" + VERSION;
const HEAVY = ["market.wasm?v=" + VERSION, "brain.db?v=" + VERSION, "lexend.woff2"];
const LIGHT = ["./", "style.css", "app.js", "zh.js", "lookup.js", "art.js", "table.js", "worker.js", "manifest.webmanifest", "icon-180.png", "icon-512.png"];

self.addEventListener("install", e => e.waitUntil(caches.open(CACHE).then(c => c.addAll([...LIGHT, ...HEAVY])).then(() => self.skipWaiting())));
self.addEventListener("activate", e => e.waitUntil(
  caches.keys().then(names => Promise.all(names.filter(n => n !== CACHE).map(n => caches.delete(n)))).then(() => self.clients.claim())
));

async function answer(request) {
  const cache = await caches.open(CACHE), heavy = HEAVY.some(f => request.url.endsWith(f));
  const kept = await cache.match(request, { ignoreSearch: !heavy });
  if (heavy && kept) return kept;
  try {
    const fresh = await fetch(request);
    if (fresh.ok) cache.put(request, fresh.clone());
    return fresh;
  } catch (e) {
    if (kept) return kept;
    throw e;
  }
}
self.addEventListener("fetch", e => {
  if (e.request.method === "GET" && new URL(e.request.url).origin === location.origin) e.respondWith(answer(e.request));
});
