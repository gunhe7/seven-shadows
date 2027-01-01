// 설치한 앱이 인터넷 없이도 열리도록: 같은 사이트 파일을 저장해 두고, 접속되면 새 파일로 갱신한다
const CACHE = 'shadows-v58';

/** 받은 파일을 저장한다. 사본은 여기서 바로 떠야 한다 (페이지가 먼저 읽어 버리면 사본을 뜰 수 없다) */
function keep(key, res) {
  const copy = res.clone();
  return caches.open(CACHE).then((c) => c.put(key, copy)).catch(() => {});
}

/** 게임 파일과 그림을 미리 받아 둔다: 첫 페이지 -> 코드와 스타일 -> 그 안에 적힌 그림과 엔진. 못 받은 것은 나중에 쓸 때 저장된다 */
async function prefetch() {
  const c = await caches.open(CACHE);
  const page = await (await c.match('./index.html')).text();
  const main = [...new Set(page.match(/assets\/[\w.-]+\.(?:js|css)/g))];
  const texts = await Promise.all(main.map((u) => c.add('./' + u).then(() => c.match('./' + u)).then((r) => r.text()).catch(() => '')));
  const art = new Set(texts.join(' ').match(/[\w-]+\.(?:webp|wasm|bin)\b|intro\.m4a/g));
  await Promise.all([...art].map((n) => c.add('./assets/' + n).catch(() => {})));
}

self.addEventListener('install', (e) => {
  e.waitUntil(
    caches
      .open(CACHE)
      .then((c) => c.addAll(['./', './index.html', './manifest.webmanifest']))
      .then(() => prefetch().catch(() => {}))
      .then(() => self.skipWaiting()),
  );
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
  if (req.url.endsWith('/app.json')) return; // 윈도우용 프로그램의 새 버전 목록은 늘 새로 받는다
  // 배경음처럼 나눠 받는 소리 파일은 브라우저에 그대로 맡긴다
  if (req.headers.has('range') || req.destination === 'audio') return;
  // 페이지는 새 버전을 먼저(오프라인이면 저장본), 나머지 파일은 저장본을 먼저 쓰고 뒤에서 갱신
  if (req.mode === 'navigate') {
    e.respondWith(
      // 브라우저에 남은 옛 페이지(GitHub Pages 는 10분 동안 재사용)를 건너뛰고 늘 새로 받는다
      fetch(req, { cache: 'no-store' })
        .then((res) => {
          if (res.ok) e.waitUntil(keep('./index.html', res));
          return res;
        })
        .catch(() => caches.match('./index.html')),
    );
    return;
  }
  // 설치 목록(이름, 아이콘)도 새것 먼저. 옛 목록이 이미 없어진 아이콘을 가리키면 앱을 설치할 수 없다
  // (icons/icon-192, icon-512, maskable-512 는 옛 목록을 아직 기억하는 브라우저를 위해 새 그림을 옛 이름으로도 둔 것)
  if (req.destination === 'manifest') {
    e.respondWith(
      fetch(req, { cache: 'no-store' })
        .then((res) => {
          if (res.ok) e.waitUntil(keep(req, res));
          return res;
        })
        .catch(() => caches.match(req)),
    );
    return;
  }
  let saving;
  const net = fetch(req).then((res) => {
    if (res.status === 200) saving = keep(req, res);
    return res;
  });
  e.waitUntil(net.then(() => saving).catch(() => {})); // 저장이 끝날 때까지 일꾼이 꺼지지 않게
  e.respondWith(caches.match(req).then((hit) => hit || net));
});
