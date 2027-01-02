// 화면을 실제 브라우저로 눌러 본다. 먼저: cd web && npm run build && npx vite preview --port 4173
// node score/web.cjs [그림을 둘 폴더]   (playwright 필요)
const { chromium } = require('playwright');
const fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process');
const out = process.argv[2];
let bad = 0;
const ok = (name, v) => { console.log(v ? '통과' : '실패', name); bad += !v; };
(async () => {
  const b = await chromium.launch();
  const open = async (w, h) => {
    const p = await b.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: 2 });
    p.on('pageerror', (e) => { ok('오류 없음: ' + e.stack, false); process.exit(1); }); // 기다려 봐야 소용없다
    await p.goto('http://localhost:4173/');
    await p.waitForSelector('.card');
    return p;
  };
  const shot = (p, n) => out && p.screenshot({ path: `${out}/${n}.png` });
  const pixels = (p) => p.evaluate(() => [...document.querySelectorAll('#photos canvas')].map((c) => c.toDataURL()).join());
  const card = (n) => `.card:has(b:text-is("${n}.exe"))`;
  const run = async (p, k) => { await p.click(card(k)); if (/자동 정리/.test(k)) await p.click('#fast'); await p.waitForSelector('#dialog:not([hidden])', { timeout: 120000 }); }; // 문서 정리 도우미는 혼자 돌아도 50초가 넘는다
  const still = (p) => p.waitForTimeout(1500);

  const locker = async () => {
    const p = await open(1440, 900), clean = await pixels(p);
    await shot(p, '1-start');
    await run(p, '사진 자동 정리');
    await p.waitForSelector('.main');
    ok('파일 11개가 모두 잠김', (await p.locator('.locked').count()) === 11);
    ok('망가진 파일을 셈', (await p.textContent('.sum h2')) === '사진 8장과 문서 3개가 망가졌어요');
    await shot(p, '2-ruined');
    await p.click('.main');
    await still(p);
    ok('범인을 짚음', /잠근 순간을 찾았어요/.test(await p.textContent('#panel h2')) && (await p.locator('.code .hit').count()) === 1);
    ok('나머지도 같은 함수', /나머지 10개 파일도 모두 같은 함수/.test(await p.textContent('.same')));
    await shot(p, '3-culprit');
    await p.click('.key .jump');
    await still(p);
    ok('열쇠가 태어난 때로 가면 모두 멀쩡함', (await pixels(p)) === clean && (await p.locator('.locked').count()) === 0);
    await p.focus('#track'); await p.keyboard.press('End');
    ok('맨 끝으로 가면 다시 잠김', (await p.locator('.locked').count()) === 11);
    await p.keyboard.press('Home');
    ok('맨 처음으로 가면 원래 사진과 같음', (await pixels(p)) === clean);
  };
  const backup = async () => {
    const p = await open(1440, 900), clean = await pixels(p);
    await run(p, '사진 백업');
    await p.waitForSelector('.sum .ok, h2.ok');
    ok('착한 프로그램에 누명 없음', (await p.textContent('.sum h2')) === '망가진 파일이 없어요' && (await pixels(p)) === clean);
    await p.click('#dialog button');
    await p.click('.file');
    await still(p);
    ok('복사본은 그대로 베꼈다고 함', (await p.textContent('#panel h2')) === '망치지 않았어요');
    await shot(p, '4-backup');
  };
  const phone = async () => {
    const p = await open(390, 844);
    await run(p, '사진 자동 정리 2');
    await p.click('.main');
    await still(p);
    ok('휴대폰에서 옆으로 넘치지 않음', (await p.evaluate(() => document.documentElement.scrollWidth)) === 390);
    ok('시계로 만든 열쇠를 알아봄', (await p.textContent('.key b')) === '시계로 만든 열쇠');
    await shot(p, '5-phone');
  };
  const windowed = async () => {
    const p = await open(1440, 900), clean = await pixels(p), canvas = p.locator('#guest canvas');
    const live = () => p.evaluate(() => document.querySelector('#guest canvas').toDataURL());
    await p.click(card('사진 정리 도우미'));
    await canvas.waitFor();
    await still(p);
    const c = await canvas.boundingBox(), before = await live();
    ok('누르기 전에는 아무 일도 없음', (await p.textContent('.sum h2')) === '창이 떴어요' && (await pixels(p)) === clean);
    await p.mouse.move(c.x + 200, c.y + 15); await p.mouse.down(); await p.mouse.move(c.x + 100, c.y - 85, { steps: 6 }); await p.mouse.up();
    await still(p);
    const d = await canvas.boundingBox();
    ok('제목을 끌면 창이 옮겨짐', Math.round(d.x - c.x) === -100 && Math.round(d.y - c.y) === -100);
    await p.mouse.click(d.x + 320, d.y + 187);
    await p.waitForSelector('.main', { timeout: 60000 });
    ok('창의 단추를 누르면 모두 잠김', (await p.locator('.locked').count()) === 11 && (await live()) !== before);
    await shot(p, '6-window');
    await p.click('.main');
    await still(p);
    await p.click('.main.calm');
    await p.waitForSelector('.side');
    ok('첫 쓰기 때 막으면 11개를 모두 지킴', (await p.textContent('#panel h2')) === '11개를 지켰어요' && (await pixels(p)) === clean);
    await shot(p, '7-blocked');
    await p.click('#worlds button:nth-child(1)');
    await p.focus('#track'); await p.keyboard.press('End');
    ok('원래 일어난 일은 그대로 남아 있음', (await p.locator('.locked').count()) === 11);
    const t = await p.locator('#track').boundingBox();
    await p.mouse.click(t.x + t.width * 0.55, t.y + 80);
    // 쓰다 만 사진도 망가진 것이므로 이름이 아니라 그림으로 센다.
    const now = (await pixels(p)).split(',data:'), was = clean.split(',data:');
    const safe = now.filter((v, i) => v === was[i]).length + 3 - (await p.locator('.doc.locked').count());
    await p.click('#guard');
    await p.waitForSelector('.side');
    ok(`가운데에서 막으면 그때 멀쩡하던 ${safe}개를 지킴`, safe > 0 && safe < 11 && (await p.textContent('#panel h2')) === `${safe}개를 지켰어요`);
    await shot(p, '8-middle');
  };
  // 가짜 인터넷으로 파일을 보내는 견본: 파일은 멀쩡한데 내용이 나갔다.
  const courier = async () => {
    const p = await open(1440, 900), clean = await pixels(p);
    await run(p, '오늘의 날씨');
    await p.waitForSelector('.sum .main');
    ok('파일은 멀쩡해도 내용이 나간 것을 앎', /내용이 밖으로 나갔어요/.test(await p.textContent('.sum h2')) && (await pixels(p)) === clean);
    await shot(p, '9-courier');
    await p.click('.sum .main');
    await p.waitForSelector('.drop-to');
    ok('어디로 갔는지 보여 줌', /example/.test(await p.textContent('.drop-to')) && (await p.locator('.said.hot').count()) > 0);
    await shot(p, '10-net');
    await p.locator('.said.hot').first().click();
    await still(p);
    ok('보낸 것이 어느 파일이었는지 앎', /보낸 순간이에요/.test(await p.textContent('#panel h2')) && (await p.locator('.chain li').count()) >= 2);
    await shot(p, '11-parcel');
  };
  // 프로그램을 여럿 켜서 나눠 잠그는 견본
  const relay = async () => {
    const p = await open(1440, 900);
    await p.click(card('사진 영상 만들기')); // 끝에 알림창 대신 메모장이 떠 있다
    await p.waitForSelector('.sum .more', { timeout: 60000 });
    await shot(p, '12-relay');
    ok('켜진 프로그램을 셈', /프로그램 \d+개가 이어서 켜졌어요/.test(await p.textContent('.more')));
    await p.locator('.more button', { hasText: '이어서 켜졌어요' }).click();
    ok('수상한 명령을 짚음', (await p.locator('.proc.bad').count()) > 0 && (await p.locator('.proc').count()) > 2);
    await shot(p, '13-tree');
    await p.click('.link');
    await p.click('.sum .main');
    await still(p);
    ok('열쇠를 건넨 프로그램과 잠근 프로그램을 가름', /에게 건네졌어요/.test(await p.textContent('.chain')));
    await shot(p, '14-handed');
  };
  // 윈도우 암호 함수로 잠그는 견본과, 그 보고서
  const winlock = async () => {
    const p = await open(1440, 900);
    await run(p, '문서 정리 도우미');
    await p.waitForSelector('.sum .main');
    const [file] = await Promise.all([p.waitForEvent('download'), p.click('text=분석 보고서 저장')]);
    const at = (out || require('os').tmpdir()) + '/report.html';
    await file.saveAs(at);
    await p.click('.sum .main');
    await still(p);
    const text = await p.textContent('.chain');
    ok('윈도우 암호의 이름과 열쇠를 앎', /AES-256/.test(text) && /RSA-1024/.test(text));
    await shot(p, '15-winlock');
    const r = await b.newPage({ viewport: { width: 900, height: 1200 } }), asked = [];
    r.on('request', (q) => asked.push(q.url()));
    r.on('pageerror', (e) => ok('보고서 오류 없음: ' + e.message, false));
    await r.goto('file://' + at);
    const body = await r.textContent('body'), key = /열쇠([0-9a-f ]{40,})/.exec(await r.textContent('dl:nth-of-type(1) ~ dl, h2 + dl'))?.[1];
    ok('보고서에 판정, 열쇠, 파일 표가 모두 있음', /해로운 행동이 있었습니다/.test(body) && !!key && (await r.locator('.shots').count()) === 8 && /AES-256/.test(body));
    ok('보고서는 파일 하나로 열림', asked.length === 1 + (await r.locator('img').count()) || asked.every((u) => /^(file|data):/.test(u)));
    ok('보고서에 실행되는 것이 없음', (await r.locator('script, iframe, [onclick], [onerror]').count()) === 0);
    if (out) { await r.screenshot({ path: `${out}/16-report.png`, fullPage: true }); await r.pdf({ path: `${out}/report.pdf` }); }
  };
  // 압축해 둔 견본: 풀린 순간으로 가면 아직 아무 사진도 잠기지 않았다
  const packed = async () => {
    const p = await open(1440, 900), clean = await pixels(p);
    await run(p, '사진 용량 줄이기');
    await p.waitForSelector('.sum .main');
    await p.locator('#panel button', { hasText: '풀' }).first().click();
    await still(p);
    ok('압축이 풀린 순간을 찾음', /진짜 코드가 나온 순간/.test(await p.textContent('#panel h2')) && (await p.locator('.chain .code .hit').count()) === 1);
    ok('풀린 순간에는 사진이 모두 멀쩡함', (await pixels(p)) === clean && (await p.locator('.locked').count()) === 0);
    await shot(p, '17-unpack');
  };
  // 사용자가 넣은 64비트 exe: 같은 범인 화면이 나오고 명령이 64비트 이름으로 보인다
  const long = async () => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'zh')), src = path.join(__dirname, '../samples');
    const cc = ['-Os', '-s', '-w', '-mwindows', '-finput-charset=UTF-8'];
    try {
      execFileSync('x86_64-w64-mingw32-gcc', [...cc, `${src}/locker.c`, '-o', `${dir}/locker64.exe`, '-ladvapi32']);
      execFileSync('x86_64-w64-mingw32-gcc', [...cc, '-DWRAP', `${src}/winlock.c`, '-o', `${dir}/winlock64.exe`, '-ladvapi32', '-lbcrypt']);
    } catch { return console.log('건너뜀 64비트(x86_64-w64-mingw32-gcc 없음)'); }
    for (const [i, n] of ['locker64', 'winlock64'].entries()) {
      const p = await open(1440, 900), clean = await pixels(p);
      await p.setInputFiles('input[type=file]', `${dir}/${n}.exe`);
      if (await p.locator('#fast').isVisible()) await p.click('#fast');
      await p.waitForSelector('.sum .main', { timeout: 60000 });
      await p.click('.sum .main');
      await still(p);
      const code = await p.locator('.code').first().textContent();
      ok(`${n}: 범인을 짚고 64비트 이름으로 보임`, /잠근 순간을 찾았어요/.test(await p.textContent('#panel h2')) && (await p.locator('.code .hit').count()) === 1 && /\b(r[a-ds][xpi]|r\d+d?)\b/.test(code) && !/sse|x87/.test(code));
      await shot(p, `${18 + i}-${n}`);
      await p.click('.key .jump');
      await still(p);
      ok(`${n}: 열쇠가 태어난 때로 가면 모두 멀쩡함`, (await pixels(p)) === clean && (await p.locator('.locked').count()) === 0);
      await p.close();
    }
    fs.rmSync(dir, { recursive: true });
  };
  // .NET exe: 바뀐 파일은 바뀌었다고만 하고, 열쇠로 잠근 파일은 범인을 함수 이름으로 말한다
  const net = async () => {
    let exe;
    try { exe = execFileSync('python3', [path.join(__dirname, 'clr/run.py'), '--build', 'w_photo.cs'], { stdio: ['ignore', 'pipe', 'ignore'] }).toString().trim(); } catch { return console.log('건너뜀 .NET(dotnet SDK 없음)'); }
    const p = await open(1440, 900), clean = await pixels(p);
    await p.setInputFiles('input[type=file]', exe);
    if (await p.locator('#fast').isVisible()) await p.click('#fast');
    await p.waitForSelector('.sum .main', { timeout: 60000 });
    ok('.NET: 바뀐 파일 8개를 셈', /파일 8개의 내용이 바뀌었어요/.test(await p.textContent('.sum h2')));
    ok('.NET: 한글이 그대로 찍힘', /안녕하세요, \.NET/.test(await p.textContent('body')));
    await shot(p, '20-net');
    await p.click('.sum .main');
    await still(p);
    ok('.NET: 열쇠 없이 바꾼 것은 잠갔다고 하지 않음', /단정하지 않아요/.test(await p.textContent('#panel')) && !/범인 함수/.test(await p.textContent('#panel')));
    ok('.NET: 원본이 된 파일을 짚음', /에서 읽음/.test(await p.textContent('#panel')));
    await shot(p, '20-net-from');
    await p.focus('#track'); await p.keyboard.press('Home');
    ok('.NET: 처음으로 가면 모두 멀쩡함', (await pixels(p)) === clean);
  };
  const netlock = async () => {
    let exe;
    try { exe = execFileSync('python3', [path.join(__dirname, 'clr/run.py'), '--build', 'w_lock.cs'], { stdio: ['ignore', 'pipe', 'ignore'] }).toString().trim(); } catch { return; }
    const p = await open(1440, 900);
    await p.setInputFiles('input[type=file]', exe);
    if (await p.locator('#fast').isVisible()) await p.click('#fast');
    await p.waitForSelector('.sum .main', { timeout: 60000 });
    ok('.NET 잠금: 사진이 망가졌다고 함', /사진 \d+장이 망가졌어요/.test(await p.textContent('.sum h2')));
    await p.click('.sum .main');
    await still(p);
    ok('.NET 잠금: 범인을 C# 함수 이름으로 말함', (await p.textContent('.name b')) === 'PhotoBox.LockPicture');
    ok('.NET 잠금: 난수로 만든 열쇠를 찾음', /난수로 만든 열쇠/.test(await p.textContent('#panel')));
    await shot(p, '20-net-lock');
  };
  // 첫 화면의 C# 견본: 사진을 골라 보고, 단추를 누르고, 범인을 찾고, 막아 본다
  const album = async () => {
    const p = await open(1440, 900), clean = await pixels(p), canvas = p.locator('#guest canvas');
    const live = () => p.evaluate(() => document.querySelector('#guest canvas').toDataURL());
    await p.click(card('추억 앨범'));
    await canvas.waitFor();
    await still(p);
    const c = await canvas.boundingBox(), before = await live();
    await p.mouse.click(c.x + 60, c.y + 136);
    await still(p);
    ok('C# 견본: 사진을 고르면 미리 보기가 바뀜', (await live()) !== before && (await pixels(p)) === clean);
    await shot(p, '22-album');
    await p.mouse.click(c.x + c.width - 70, c.y + c.height - 30);
    await p.waitForSelector('.sum .main', { timeout: 100000 });
    ok('C# 견본: 단추를 누르면 모두 잠김', (await p.textContent('.sum h2')) === '사진 8장과 문서 3개가 망가졌어요' && (await p.locator('.locked').count()) === 11);
    await shot(p, '23-album-ruined');
    await p.click('.sum .main');
    await p.waitForTimeout(3000);
    ok('C# 견본: 범인 함수를 짚음', (await p.textContent('.name b')) === 'MemoryVault.LockMemory');
    ok('C# 견본: 코드에 적힌 비밀번호를 보여 줌', /‘zero-hour-album-1234’/.test(await p.textContent('.chain .key')));
    await shot(p, '24-album-culprit');
    await p.click('.main.calm');
    await p.waitForSelector('.side');
    ok('C# 견본: 첫 쓰기 때 막으면 11개를 모두 지킴', (await p.textContent('#panel h2')) === '11개를 지켰어요' && (await pixels(p)) === clean);
  };
  // 분석 중인지 확인하는 프로그램: 확인한 것의 목록이 나온다
  const wary = async () => {
    const exe = path.join(require('os').tmpdir(), `zh-ask-${process.pid}.exe`);
    try { execFileSync('i686-w64-mingw32-gcc', ['-O2', '-w', '-DW=50', path.join(__dirname, 'probe/ask.c'), '-o', exe]); } catch { return; }
    const p = await open(1440, 900);
    await p.setInputFiles('input[type=file]', exe);
    const b = p.locator('.more button', { hasText: '분석 중인지' });
    await b.waitFor({ timeout: 60000 });
    ok('확인한 것을 셈', /분석 중인지 5가지로 확인했어요/.test(await b.textContent()));
    ok('얌전한 척일 수 있다고 알림', /얌전한 척했을 수도/.test(await p.textContent('.sum')));
    await shot(p, '25-wary-end');
    await b.click();
    const t = await p.textContent('#panel');
    ok('확인한 것의 목록', ['디버거가 붙었다는 표시를 메모리에서 직접 읽음', 'VMware Tools', '회사의 이름을 물음', '잠든 시간이 정말로 흘렀는지 잼', '마지막으로 마우스나 글쇠를'].every((w) => t.includes(w)) && (await p.locator('.ask').count()) === 4);
    ok('흔한 확인은 따로 접어 둠', /흔히 하는 확인 2가지/.test(t) && !(await p.locator('.usual .said').first().isVisible()));
    await shot(p, '26-wary');
    await p.locator('.ask .said').first().click();
    await still(p);
    ok('한 줄을 누르면 그 순간으로', (await p.locator('.ask').count()) === 4);
    require('fs').rmSync(exe);
  };
  // 얌전한 척하는 견본: 평소에는 조용하고, 답을 바꾸면 본모습이 나오고, 거기서 범인까지 찾는다
  const fortune = async () => {
    const p = await open(1440, 900), clean = await pixels(p), h2 = () => p.textContent('#panel h2');
    await run(p, '오늘의 운세');
    await p.waitForSelector('.sum .main');
    ok('얌전한 척: 평소에는 아무것도 안 망가짐', (await h2()) === '망가진 파일이 없어요' && (await pixels(p)) === clean);
    await shot(p, '27-fortune');
    await p.click('.sum .main');
    await p.waitForSelector('.turns'); await p.waitForTimeout(150); await shot(p, '28-turns');
    await p.waitForSelector('.side', { timeout: 60000 });
    ok('얌전한 척: 답을 바꾸면 들킴', (await h2()) === '얌전한 척하고 있었어요' && !(await p.locator('#fresh .file').count()) && (await p.locator('.side').nth(0).locator('.lost').count()) === 0 && (await p.locator('.side').nth(1).locator('.lost').count()) === 11);
    ok('얌전한 척: 무엇을 보고 숨었는지', (await p.locator('#panel > .faces b').allTextContents()).join() === '마우스가 움직이나,최근에 연 문서가 있나');
    await shot(p, '29-posed');
    await p.click('#panel .main');
    await p.click('.sum .main');
    await still(p);
    ok('얌전한 척: 본모습에서 범인을 찾음', /잠근 순간을 찾았어요/.test(await h2()) && (await p.locator('.code .hit').count()) === 1);
    await shot(p, '30-posed-culprit');
    await p.click('#worlds button:first-child');
    await still(p);
    ok('얌전한 척: 원래 세상은 그대로', (await pixels(p)) === clean && (await h2()) === '망가진 파일이 없어요');
    await p.locator('.more button', { hasText: '다시 켠 결과' }).click();
    await p.waitForSelector('.side', { timeout: 60000 });
    ok('얌전한 척: 결과를 다시 볼 수 있음', (await h2()) === '얌전한 척하고 있었어요');
  };
  // 숨기는 것이 없는 프로그램은 휴대폰에서
  const honest = async () => {
    const p = await open(390, 844);
    await run(p, '사진 백업');
    await p.locator('.more button', { hasText: '얌전한 척하는지' }).click();
    await p.waitForFunction(() => /똑같이 움직였어요/.test(document.querySelector('#panel h2')?.textContent ?? ''), null, { timeout: 60000 });
    ok('숨기지 않는 프로그램은 답을 바꿔도 같다고 함', /안전하다는 뜻은 아니에요/.test(await p.textContent('#panel')) && !(await p.locator('.side').count()));
    await p.click('.usual summary');
    ok('휴대폰에서 바꾼 답 목록이 넘치지 않음', (await p.evaluate(() => document.documentElement.scrollWidth)) === 390 && (await p.locator('.usual .faces > div').count()) === 11);
    await p.screenshot({ path: `${out ?? '/tmp'}/31-honest.png`, fullPage: true });
  };
  // C#으로 만든 창: 글자를 치고 단추를 누르고 닫는다
  const netwin = async () => {
    let exe;
    try { exe = execFileSync('python3', [path.join(__dirname, 'clr/run.py'), '--build', 'w_hello.cs'], { stdio: ['ignore', 'pipe', 'ignore'] }).toString().trim(); } catch { return; }
    const p = await open(1440, 900), canvas = p.locator('#guest canvas');
    await p.setInputFiles('input[type=file]', exe);
    await canvas.waitFor({ timeout: 60000 });
    await still(p);
    const c = await canvas.boundingBox(), live = () => p.evaluate(() => document.querySelector('#guest canvas').toDataURL()), before = await live();
    ok('.NET 창: 뜸', await p.waitForFunction(() => /창이 떴어요/.test(document.querySelector('.sum h2')?.textContent ?? ''), null, { timeout: 30000 }).then(() => true, () => false));
    await p.mouse.click(c.x + 120, c.y + 56);
    await p.keyboard.press('Shift+K'); await p.keyboard.type('im');
    await still(p);
    const typed = await live();
    ok('.NET 창: 글자가 들어감', typed !== before);
    await p.mouse.click(c.x + 240, c.y + 56);
    await still(p);
    ok('.NET 창: 단추를 누르면 인사함', (await live()) !== typed);
    await shot(p, '21-netwin');
  };
  const parcel = async () => {
    const p = await open(1440, 900), clean = await pixels(p), t0 = Date.now();
    await p.click('.card:has(b:text-is("택배 배송 조회.js"))');
    await p.waitForSelector('.sum .main', { timeout: 100000 });
    if (out) console.log(`스크립트 견본이 끝날 때까지 ${((Date.now() - t0) / 1000).toFixed(1)}초`);
    ok('스크립트 견본: 사진과 문서가 모두 잠김', (await p.textContent('.sum h2')) === '사진 8장과 문서 3개가 망가졌어요' && (await pixels(p)).split(',data:').every((c, i) => c !== clean.split(',data:')[i]));
    ok('스크립트 견본: 메모장에 쪽지가 열림', (await p.locator('#guest canvas').count()) > 0);
    await shot(p, '30-parcel-ruined');
    await p.click('.sum .main');
    await p.waitForTimeout(3000);
    ok('스크립트 견본: 범인 함수의 이름을 짚음', (await p.textContent('.name b')) === 'mixBytes');
    const src = fs.readFileSync(path.join(__dirname, '../samples/js/parcel.js'), 'utf8').split('\n'), hit = await p.textContent('.code .hit'), no = +/^\d+/.exec(hit)[0];
    ok('스크립트 견본: 섞는 줄을 그대로 보여 줌', /\^ key\[/.test(src[no - 1]) && hit.slice(String(no).length).trim() === src[no - 1].trim());
    ok('스크립트 견본: 열쇠는 Math.random', /Math\.random/.test(await p.textContent('.chain .key')));
    await shot(p, '31-parcel-culprit');
    await p.focus('#track'); await p.keyboard.press('Home');
    ok('스크립트 견본: 되감으면 처음과 같음', (await pixels(p)) === clean);
    await p.click('.main.calm');
    await p.waitForSelector('.side', { timeout: 60000 });
    ok('스크립트 견본: 첫 쓰기 때 막으면 11개를 모두 지킴', (await p.textContent('#panel h2')) === '11개를 지켰어요' && (await pixels(p)) === clean);
  };
  const script = async () => {
    // 직접 넣은 평범한 스크립트. 사진을 세고 목록을 적은 다음 알림창을 띄운다
    const js = path.join(os.tmpdir(), `zh-list-${process.pid}.js`);
    fs.writeFileSync(js, `var f = new ActiveXObject('Scripting.FileSystemObject'), e = new Enumerator(f.GetFolder('C:\\\\Zero-Hour\\\\Photos').Files), n = 0, t = f.CreateTextFile('C:\\\\Zero-Hour\\\\Desktop\\\\list.txt', true);
for (; !e.atEnd(); e.moveNext()) { t.WriteLine(e.item().Name + ' ' + e.item().Size); n++; }
t.Close(); WScript.Echo('사진은 ' + n + '장이에요');`);
    const p = await open(390, 844), clean = await pixels(p);
    await p.setInputFiles('input[type=file]', js);
    await p.waitForSelector('#dialog:not([hidden])', { timeout: 60000 });
    ok('내 스크립트: 알림창이 뜸', /사진은 8장이에요/.test(await p.textContent('#dialog')));
    await p.click('#dialog button');
    await p.waitForSelector('.sum .ok, h2.ok', { timeout: 60000 });
    ok('내 스크립트: 누명 없음', (await p.textContent('.sum h2')) === '망가진 파일이 없어요' && (await pixels(p)) === clean);
    ok('내 스크립트: 휴대폰에서 옆으로 넘치지 않음', (await p.evaluate(() => document.documentElement.scrollWidth)) === 390);
    await shot(p, '32-script');
    fs.unlinkSync(js);
  };
  const quote = async () => {
    const p = await open(1440, 900), clean = await pixels(p), t0 = Date.now();
    await p.click('.card:has(b:text-is("견적서.xlsm"))');
    await p.waitForSelector('#guest canvas', { timeout: 60000 });
    await p.waitForTimeout(700);
    await shot(p, '33-quote-open');
    await p.waitForSelector('.sum .main', { timeout: 100000 });
    if (out) console.log(`엑셀 견본이 끝날 때까지 ${((Date.now() - t0) / 1000).toFixed(1)}초`);
    ok('엑셀 견본: 사진과 문서가 모두 잠김', (await p.textContent('.sum h2')) === '사진 8장과 문서 3개가 망가졌어요');
    ok('엑셀 견본: 엑셀과 메모장 창이 보임', (await p.locator('#guest canvas').count()) > 0);
    await shot(p, '34-quote-ruined');
    await p.click('.sum .main');
    await p.waitForTimeout(3000);
    await shot(p, '35-quote-culprit');
    await p.focus('#track'); await p.keyboard.press('Home');
    ok('엑셀 견본: 되감으면 처음과 같음', (await pixels(p)) === clean);
    await p.click('.main.calm');
    await p.waitForSelector('.side', { timeout: 60000 });
    ok('엑셀 견본: 첫 쓰기 때 막으면 11개를 모두 지킴', (await p.textContent('#panel h2')) === '11개를 지켰어요' && (await pixels(p)) === clean);
  };
  const sheet = async () => {
    // 직접 넣은 매크로 없는 엑셀 파일(.xlsx). 칸을 누르고 고쳐 보면 계산이 따라온다
    const f = path.join(os.tmpdir(), `zh-sum-${process.pid}.xlsx`);
    require('child_process').execFileSync('python3', ['-c', `import sys, zipfile; sys.path.insert(0, sys.argv[1]); from pack import book
f = book([('ThisWorkbook', '', 0), ('Sheet1', '', 0)]); f.pop('xl/vbaProject.bin'); k = '<c r="A%d"><v>%d</v></c>'
f['xl/worksheets/sheet1.xml'] = f['xl/worksheets/sheet1.xml'].replace('<sheetData/>', '<sheetData>' + ''.join('<row r="%d">' % r + k % (r, r * 10) + ('<c r="B1"><f>SUM(A1:A3)</f><v>60</v></c>' if r == 1 else '') + '</row>' for r in (1, 2, 3)) + '</sheetData>')
z = zipfile.ZipFile(sys.argv[2], 'w'); [z.writestr(a, b) for a, b in f.items()]; z.close()`, path.join(__dirname, '../samples/macro'), f]);
    const p = await open(1440, 900), clean = await pixels(p), live = () => p.evaluate(() => document.querySelector('#guest canvas').toDataURL());
    await p.setInputFiles('input[type=file]', f);
    await p.waitForSelector('#guest canvas', { timeout: 60000 });
    await still(p);
    const c = await p.locator('#guest canvas').first().boundingBox(), k = c.width / 880, was = await live();
    await shot(p, '36-sheet');
    await p.mouse.click(c.x + 80 * k, c.y + 190 * k); // A2. A1은 처음부터 골라져 있다
    await still(p);
    ok('내 엑셀 파일: 칸을 누르면 골라짐', (await live()) !== was);
    await p.mouse.click(c.x + 80 * k, c.y + 168 * k); // A1
    await still(p);
    const picked = await live();
    await p.keyboard.type('500'); await p.keyboard.press('Enter');
    await still(p);
    ok('내 엑셀 파일: 칸을 고치면 화면이 바뀜', (await live()) !== picked);
    await shot(p, '37-sheet-typed');
    ok('내 엑셀 파일: 내 파일은 그대로', (await pixels(p)) === clean);
    fs.unlinkSync(f);
  };
  const all = { quote, sheet, parcel, script, net, album, wary, fortune, honest, netlock, netwin, locker, backup, phone, windowed, courier, relay, winlock, packed, long };
  // 셋째 인자로 이름을 골라 그것만 눌러 볼 수 있다
  await Promise.all(Object.entries(all).filter(([n]) => !process.argv[3] || process.argv[3].split(',').includes(n)).map(([, f]) => f()));
  await b.close();
  process.exit(bad ? 1 : 0);
})();
