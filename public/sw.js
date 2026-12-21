// 설치한 앱이 인터넷 없이도 열리도록: 같은 사이트 파일을 저장해 두고, 접속되면 새 파일로 갱신한다
const CACHE = 'shadows-v12';

self.addEventListener('install', (e) => {
  e.waitUntil(caches.open(CACHE).then((c) => c.addAll(['./', './index.html', './manifest.webmanifest'])).then(() => self.skipWaiting()));
});

self.addEventListener('activate', (e) => {
  e.waitUntil(
    caches
      .keys()
      .then((keys) => Promise.all(keys.filter((k) => k !== CACHE).map((k) => caches.delete(k))))
      .then(() => self.clients.claim()),
  );
});

self.addEventListener('fetch', (e) => {
  const req = e.request;
  if (req.method !== 'GET' || new URL(req.url).origin !== self.location.origin) return;
  // 배경음처럼 나눠 받는 소리 파일은 브라우저에 그대로 맡긴다
  if (req.headers.has('range') || req.destination === 'audio') return;
  // 페이지는 새 버전을 먼저(오프라인이면 저장본), 나머지 파일은 저장본을 먼저 쓰고 뒤에서 갱신
  if (req.mode === 'navigate') {
    e.respondWith(
      // 브라우저에 남은 옛 페이지(GitHub Pages 는 10분 동안 재사용)를 건너뛰고 늘 새로 받는다
      fetch(req, { cache: 'no-store' })
        .then((res) => {
          caches.open(CACHE).then((c) => c.put('./index.html', res.clone()));
          return res;
        })
        .catch(() => caches.match('./index.html')),
    );
    return;
  }
  e.respondWith(
    caches.match(req).then((hit) => {
      const net = fetch(req)
        .then((res) => {
          if (res.status === 200) caches.open(CACHE).then((c) => c.put(req, res.clone()));
          return res;
        })
        .catch(() => hit);
      return hit || net;
    }),
  );
});
