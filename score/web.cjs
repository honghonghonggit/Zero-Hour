// 화면을 실제 브라우저로 눌러 본다. 먼저: cd web && npm run build && npx vite preview --port 4173
// node score/web.cjs [그림을 둘 폴더]   (playwright 필요)
const { chromium } = require('playwright');
const out = process.argv[2];
let bad = 0;
const ok = (name, v) => { console.log(v ? '통과' : '실패', name); bad += !v; };
(async () => {
  const b = await chromium.launch();
  const open = async (w, h) => {
    const p = await b.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: 2 });
    p.on('pageerror', (e) => ok('오류 없음: ' + e.message, false));
    await p.goto('http://localhost:4173/');
    await p.waitForSelector('.card');
    return p;
  };
  const shot = (p, n) => out && p.screenshot({ path: `${out}/${n}.png` });
  const pixels = (p) => p.evaluate(() => [...document.querySelectorAll('#photos canvas')].map((c) => c.toDataURL()).join());
  const run = async (p, k) => { await p.click(`.card:nth-child(${k})`); if (k < 3) await p.click('#fast'); await p.waitForSelector('#dialog:not([hidden])', { timeout: 60000 }); };
  const still = (p) => p.waitForTimeout(1500);

  const locker = async () => {
    const p = await open(1440, 900), clean = await pixels(p);
    await shot(p, '1-start');
    await run(p, 1);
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
    await run(p, 3);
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
    await run(p, 2);
    await p.click('.main');
    await still(p);
    ok('휴대폰에서 옆으로 넘치지 않음', (await p.evaluate(() => document.documentElement.scrollWidth)) === 390);
    ok('시계로 만든 열쇠를 알아봄', (await p.textContent('.key b')) === '시계로 만든 열쇠');
    await shot(p, '5-phone');
  };
  await Promise.all([locker(), backup(), phone()]);
  await b.close();
  process.exit(bad ? 1 : 0);
})();
