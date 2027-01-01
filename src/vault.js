// 비밀번호를 지키는 계산. 프로그램에서는 C++ (native/src/app/vault.cpp), 웹에서는 브라우저가 한다. 어디서 하든 값이 같다.
//   derive(비밀번호, 소금, 되풀이) -> { auth: 서버에 보내는 암호, key: 봉할 때 쓰는 열쇠 }. 일부러 오래 걸리게 해 넘겨짚기 어렵게 한다
//   seal(열쇠, 글, 이름표) / unseal(열쇠, 봉한 것, 이름표). AES-256-GCM. 열쇠나 이름표가 다르면 null
const text = (s) => new TextEncoder().encode(s);
const web = import.meta.env?.NATIVE
  ? null
  : {
      async derive(word, salt, rounds) {
        const s = crypto.subtle;
        const k = await s.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt: text(salt), iterations: rounds }, await s.importKey('raw', text(word), 'PBKDF2', false, ['deriveBits']), 256);
        const h = await s.importKey('raw', k, { name: 'HMAC', hash: 'SHA-256' }, false, ['sign']);
        const mac = async (q) => [...new Uint8Array(await s.sign('HMAC', h, text(q)))].map((b) => b.toString(16).padStart(2, '0')).join('');
        return { auth: (await mac('auth')).slice(0, 48), key: await mac('vault') };
      },
      async seal(key, say, label) {
        const iv = crypto.getRandomValues(new Uint8Array(12));
        const c = new Uint8Array(await crypto.subtle.encrypt({ name: 'AES-GCM', iv, additionalData: text(label) }, await aes(key), text(say)));
        return btoa(String.fromCharCode(...iv, ...c.slice(-16), ...c.slice(0, -16))); // 무작위 값 12 + 도장 16 + 잠근 글
      },
      async unseal(key, box, label) {
        try {
          const b = Uint8Array.from(atob(box), (c) => c.charCodeAt(0));
          return new TextDecoder().decode(await crypto.subtle.decrypt({ name: 'AES-GCM', iv: b.slice(0, 12), additionalData: text(label) }, await aes(key), new Uint8Array([...b.slice(28), ...b.slice(12, 28)])));
        } catch {
          return null;
        }
      },
    };
const aes = import.meta.env?.NATIVE ? null : (key) => crypto.subtle.importKey('raw', Uint8Array.from(key.match(/../g), (h) => parseInt(h, 16)), 'AES-GCM', false, ['encrypt', 'decrypt']);
export const vault = globalThis.nativeVault || web;
