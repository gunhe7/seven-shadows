// GitHub Pages 배포: 빌드한 dist 폴더를 gh-pages 브랜치로 통째로 올린다.
// 사용법: npm run deploy  (origin 원격 저장소가 있어야 함)
import { execSync } from 'node:child_process';
import { writeFileSync, rmSync } from 'node:fs';

const run = (cmd, opts = {}) => execSync(cmd, { stdio: 'inherit', ...opts });
const out = (cmd) => execSync(cmd).toString().trim();

const remote = out('git remote get-url origin');
const name = out('git config user.name');
const email = out('git config user.email');
const rev = out('git rev-parse --short HEAD');

run('npx vite build --outDir dist --emptyOutDir');
writeFileSync('dist/.nojekyll', ''); // 밑줄로 시작하는 파일도 그대로 서비스

const opts = { cwd: 'dist' };
rmSync('dist/.git', { recursive: true, force: true });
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
