// GitHub Pages 배포: docs 폴더를 gh-pages 브랜치로 통째로 올린다. 브라우저에서 하는 게임은 올리지 않는다.
// 설치된 게임과 SHADOW.net 이 app.json 과 manifest.webmanifest 를 읽으므로 둘은 꼭 있어야 한다.
// 사용법: npm run deploy  (origin 원격 저장소가 있어야 함)
import { execSync } from 'node:child_process';
import { cpSync, existsSync, readFileSync, rmSync } from 'node:fs';

const run = (cmd, opts = {}) => execSync(cmd, { stdio: 'inherit', ...opts });
const out = (cmd) => execSync(cmd).toString().trim();

const remote = out('git remote get-url origin');
const name = out('git config user.name');
const email = out('git config user.email');
const rev = out('git rev-parse --short HEAD');

for (const f of ['.nojekyll', 'index.html', 'sw.js', 'manifest.webmanifest', 'app.json']) if (!existsSync(`docs/${f}`)) throw new Error(`docs/${f} 이 없습니다`);
const list = JSON.parse(readFileSync('docs/app.json', 'utf8'));
if (!/^\d+\.\d+\.\d+$/.test(list.version) || list.files?.length !== 2) throw new Error('docs/app.json 이 잘못되었습니다');
rmSync('dist', { recursive: true, force: true });
cpSync('docs', 'dist', { recursive: true });

const opts = { cwd: 'dist' };
run('git init -q -b gh-pages', opts);
run(`git config user.name "${name}"`, opts);
run(`git config user.email "${email}"`, opts);
// 원래 저장소에 설정된 인증 도우미(예: gh auth git-credential)를 그대로 쓴다
let helper = '';
try {
  helper = out('git config --get credential.helper');
} catch {}
if (helper) run(`git config credential.helper "${helper.replace(/"/g, '\\"')}"`, opts);
run('git add -A', opts);
run(`git commit -q -m "deploy ${rev}"`, opts);
run(`git push -f "${remote}" gh-pages`, opts);
rmSync('dist/.git', { recursive: true, force: true });
console.log('\n배포 완료 - 1~2분 뒤 GitHub Pages 에 반영됩니다.');
