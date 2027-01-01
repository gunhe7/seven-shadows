// 예전에 이 주소에서 게임을 한 브라우저에 저장된 게임을 치운다. 이제 여기서는 홈페이지로 넘어간다
'use strict';
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (e) => e.waitUntil((async () => {
  for (const k of await caches.keys()) if (k.startsWith('shadows-v')) await caches.delete(k); // 같은 주소를 쓰는 다른 게임의 저장소와 계정 기록은 건드리지 않는다
  await self.registration.unregister();
  for (const c of await self.clients.matchAll({ type: 'window' })) c.navigate(c.url).catch(() => {});
})()));
