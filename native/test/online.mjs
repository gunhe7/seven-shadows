// 온라인 대전 시험: 두 손님을 켜서 방을 만들고 들어가게 한다. 바깥으로 나가지 않는다 (이름표 서버와 기록 서버를 이 컴퓨터에 띄운다)
//   node native/test/online.mjs <방장이 할 일 파일> <손님이 할 일 파일> <결과 폴더> [방장=cpp|web] [손님=cpp|web] [초=150]
// keep <무엇> | <이름> 으로 적은 글을 다른 쪽이 fill <칸> | <이름> 으로 받아 친다 (방 코드)
import fs from 'node:fs';
import path from 'node:path';
import { play } from './play.mjs';
import { web } from './web.mjs';
import { startNames } from './names.mjs';
import { startFake } from '../../tools/fake-firebase.mjs';

const [, , fileA, fileB, dir, hostIs = 'cpp', guestIs = 'cpp', sec = '150'] = process.argv, to = path.resolve(dir);
fs.mkdirSync(to, { recursive: true });
for (const f of fs.readdirSync(to)) if (f.endsWith('.word')) fs.rmSync(path.join(to, f));
const names = await startNames(), cloud = await startFake(), port = +new URL(cloud.cloud.hosts.auth).port;
const go = async (kind, file, name) => {
  const lines = fs.readFileSync(file, 'utf8').split(/\r?\n/).filter(Boolean);
  if (kind === 'web') return web(lines, to, { name, names: names.port, cloud: port });
  const r = await play(lines, to, { name, sec: +sec, env: { SHADOWS_NAMES: String(names.port), SHADOWS_CLOUD: String(port) } });
  return r.log + (r.err ? '---- 말썽\n' + r.err.slice(0, 3000) : '') + `끝난 값 ${r.code}\n`;
};
const [a, b] = await Promise.all([go(hostIs, fileA, 'host'), go(guestIs, fileB, 'guest')]);
console.log(`==== 방장 (${hostIs})\n${a}\n==== 손님 (${guestIs})\n${b}\n==== 이름표 서버 ${names.log.slice(0, 12).join(' | ')}\n==== 기록 서버: 문서 ${[...cloud.docs.keys()].join(' ')}\n${cloud.log.slice(0, 10).join('\n')}`);
process.exit(0);
