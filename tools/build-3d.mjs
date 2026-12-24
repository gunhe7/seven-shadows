// C++ 3D 엔진(cpp/) 을 WebAssembly 로 빌드한다: npm run build:3d
// 필요한 도구: Zig (winget install zig.zig). 게임을 하거나 배포할 때는 필요 없다 - 결과물을 저장소에 함께 둔다.
import { spawn } from 'node:child_process';
import { existsSync, readdirSync, statSync } from 'node:fs';
import { join } from 'node:path';

function findZig() {
  if (process.env.ZIG) return process.env.ZIG;
  // winget 으로 막 설치하면 열려 있던 터미널의 PATH 에는 아직 없다
  const base = join(process.env.LOCALAPPDATA || '', 'Microsoft', 'WinGet', 'Packages');
  if (existsSync(base))
    for (const d of readdirSync(base).filter((n) => n.startsWith('zig.zig')))
      for (const e of readdirSync(join(base, d))) {
        const p = join(base, d, e, 'zig.exe');
        if (existsSync(p)) return p;
      }
  return 'zig';
}

const zig = findZig();
const build = (src, out) =>
  new Promise((done) => {
    const args = [
      'c++', '-target', 'wasm32-wasi', '-mexec-model=reactor', '-std=c++20', '-O3', '-ffast-math', '-fno-exceptions', '-fno-rtti',
      '-Wall', '-Wno-unused-value', '-Wno-comma', '-Wno-unused-const-variable', '-Wl,--strip-all', '-o', out, src,
    ];
    const p = spawn(zig, args, { stdio: 'inherit' });
    p.on('error', (e) => (console.error(`Zig 를 실행하지 못했습니다: ${e.message}`), done(false)));
    p.on('close', (code) => {
      if (code) console.error(`${src} 빌드 실패 (${code})`);
      else console.log(`${out} ${(statSync(out).size / 1024).toFixed(1)} KB`);
      done(!code);
    });
  });
// 판과 말, 방 / 홈의 글씨와 버튼, 카드, 동전, 구슬 / 공용 원판 / 홈의 차원문 회랑
const only = process.argv[2];
const jobs = [['cpp/engine.cpp', 'src/board3d.wasm'], ['cpp/forge.cpp', 'src/forge.wasm'], ['cpp/wheel.cpp', 'src/wheel.wasm'], ['cpp/gate.cpp', 'src/gate.wasm']].filter(([s]) => !only || s.includes(only));
const ok = await Promise.all(jobs.map(([s, o]) => build(s, o)));
if (ok.includes(false)) process.exit(1);
