import 'pretendard/dist/web/variable/pretendardvariable-dynamic-subset.css';
import '@fontsource/jetbrains-mono/400.css';
import '@fontsource/jetbrains-mono/700.css';
import './style.css';
import { Core, get, type End, type Ev, type Report, type State } from './core';
import { Clock, hhmmss, sec } from './clock';
import { base, belongings, drawBmp, H, HOME, type Item, MARK, nice, W } from './files';
import { josa, key, KINDS, op, verdict } from './words';

const $ = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T;
type Kid = Node | string | null | false;
function el<K extends keyof HTMLElementTagNameMap>(tag: K, cls = '', ...kids: Kid[]): HTMLElementTagNameMap[K] {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  for (const k of kids) if (k) e.append(k);
  return e;
}
function button(text: string, cls: string, go: () => void) {
  const b = el('button', cls, text);
  b.addEventListener('click', go);
  return b;
}

const SAMPLES = [
  { file: 'locker.exe', name: '사진 정리 도우미.exe', text: '사진을 보기 좋게 정리해 준다는 프로그램' },
  { file: 'clock.exe', name: '사진 정리 도우미 2.exe', text: '위와 닮았지만 속이 조금 다른 프로그램' },
  { file: 'backup.exe', name: '사진 백업.exe', text: '사진과 문서를 다른 폴더에 복사해 준다는 프로그램' },
];
const SPEED = 0.5, FAST = 8;

/** 파일 하나와 그것을 보여 주는 화면 조각. 이름이 바뀌어도 번호(id)로 같은 파일임을 안다. */
type Tile = { item: Item; id: number; ver: number; box: HTMLElement; name: HTMLElement; canvas: HTMLCanvasElement | null; body: HTMLElement | null };
/** 이어진 읽기와 쓰기를 한 줄로 묶은 일지 */
type Row = { ms: number; last: number; file: number; kind: string; path: string; detail: string; count: number; wrote: number; first: number; box: HTMLElement | null };

let items: Item[] = [];
let core: Core | null = null;
let clock = new Clock();
let tiles: Tile[] = [];
let events: Ev[] = [];
let rows: Row[] = [];
let st: State | null = null;
let ending: End | null = null; // 맨 앞(가장 나중) 시점에서 멈춘 까닭
let front = 0; // 여기까지 실행해 봤다(ms)
let now = 0; // 지금 보고 있는 시각(ms)
let playing = false, speed = SPEED, last = 0, gliding = 0;
let exeName = '';
let view: 'pick' | 'log' | 'case' = 'pick';
let focus: { id: number; bad: boolean } | null = null;
const reports = new Map<number, Report>();

// ---- 고르기 ----

function pick() {
  stopAll();
  core = null; st = null; view = 'pick'; ending = null; events = []; rows = []; front = now = 0; focus = null;
  reports.clear();
  document.body.dataset.state = 'pick';
  $('again').hidden = true;
  $('exe').hidden = $('dialog').hidden = true;
  desk();
  const drop = el('label', 'drop', el('b', '', '내 파일 넣어 보기'), el('span', '', '32비트 exe 하나를 끌어다 놓거나 눌러서 고르세요. 파일은 어디로도 보내지 않고 이 브라우저 안에서만 돌아가요.'));
  const input = el('input');
  input.type = 'file'; input.accept = '.exe';
  input.addEventListener('change', () => input.files?.[0] && own(input.files[0]));
  drop.append(input);
  $('panel').replaceChildren(
    el('h2', '', '어떤 프로그램을 켜 볼까요?'),
    el('p', 'lead', '화면 속 PC는 진짜가 아닌 연습용이에요. 무엇을 켜도 내 컴퓨터에는 아무 일도 없어요.'),
    el('div', 'cards', ...SAMPLES.map((s) => {
      const b = button('', 'card', async () => start(new Uint8Array(await (await get('samples/' + s.file)).arrayBuffer()), s.name));
      b.append(el('i', 'exe'), el('b', '', s.name), el('span', '', s.text));
      return b;
    })),
    drop,
    el('p', 'note', '견본 세 개는 이 프로젝트에서 직접 만든 연습용이에요. 가짜 PC 밖에서는 아무 일도 하지 않아요.'),
  );
  draw();
}
async function own(f: File) {
  start(new Uint8Array(await f.arrayBuffer()), f.name);
}

async function start(exe: Uint8Array, name: string) {
  stopAll();
  reports.clear(); events = []; rows = []; clock = new Clock(); ending = null; front = now = 0; focus = null; speed = SPEED;
  const c = await Core.open();
  const r = c.boot(exe, `${HOME}Desktop\\${name}`, [...items.map((i): [string, Uint8Array] => [i.path, i.data]), MARK]);
  exeName = name;
  if (!r.ok) {
    $('panel').replaceChildren(el('h2', '', '이 파일은 켤 수 없어요'), el('p', 'lead', r.why ?? ''), button('다른 파일 고르기', 'main', pick));
    return;
  }
  core = c;
  $('again').hidden = false;
  document.body.dataset.state = 'on';
  st = c.state();
  desk();
  $('exe').hidden = false;
  $('exe').querySelector('span')!.textContent = name;
  log();
  playing = true;
  loop();
}

// ---- 시간 ----

function stopAll() {
  playing = false;
  cancelAnimationFrame(gliding);
  cancelAnimationFrame(last);
  $('stamp').hidden = true;
}
function loop() {
  cancelAnimationFrame(last);
  let t0 = performance.now();
  const step = (t: number) => {
    if (!playing || !core) return;
    const dt = Math.min(t - t0, 50);
    t0 = t;
    now += dt * speed;
    if (now > front) {
      if (!ending) advance();
      // 끝을 이미 실행해 봤어도 화면의 시각이 거기 닿아야 끝난 것이다.
      if (ending && now >= front) { now = front; playing = false; finish(); }
    }
    show();
    if (playing) last = requestAnimationFrame(step);
  };
  last = requestAnimationFrame(step);
}
/** 아직 가 보지 않은 시간을 실행한다. 한 화면에 너무 오래 붙잡혀 있지 않게 끊는다. */
function advance() {
  const until = performance.now() + 24;
  while (front < now && !ending && performance.now() < until) {
    core!.run(Math.min(500_000, Math.max(200, (now - front) * 10_000)));
    take();
  }
  if (front < now) now = front;
}
function take() {
  for (const e of core!.events(events.length)) {
    events.push(e);
    clock.add(e);
    note(e);
  }
  st = core!.state();
  ending = st.end;
  front = clock.toMs(st.frontier);
}
function go(ms: number) {
  now = Math.max(0, Math.min(ms, front));
  show();
}
/** 되감는 모습이 눈에 보이게 미끄러지듯 옮긴다. */
function glide(to: number, done?: () => void) {
  stopAll();
  const from = now, t0 = performance.now(), len = Math.min(1100, 350 + Math.abs(to - from) / 6);
  const back = to < from;
  $('stamp').textContent = back ? '되감는 중' : '앞으로';
  $('stamp').className = back ? 'back' : '';
  $('stamp').hidden = Math.abs(to - from) < 60;
  const step = (t: number) => {
    const x = Math.min(1, Math.max(0, (t - t0) / len)), y = x < 0.5 ? 2 * x * x : 1 - (2 - 2 * x) ** 2 / 2;
    go(from + (to - from) * y);
    if (x < 1) gliding = requestAnimationFrame(step);
    else { $('stamp').hidden = true; done?.(); }
  };
  gliding = requestAnimationFrame(step);
}

// ---- 왼쪽: 가짜 PC ----

function desk() {
  tiles = items.map((item) => {
    const id = st?.files.find((f) => f.path === item.path)?.id ?? -1;
    const name = el('span', '', item.label), box = el('button', item.photo ? 'photo' : 'doc');
    let canvas = null, body = null;
    if (item.photo) {
      canvas = el('canvas');
      canvas.width = W; canvas.height = H;
      drawBmp(canvas, item.data);
      box.append(canvas, name);
    } else {
      body = el('pre', '', new TextDecoder().decode(item.data).replace(/\s+/g, ' '));
      box.append(name, body);
    }
    const t: Tile = { item, id, ver: -1, box, name, canvas, body };
    box.addEventListener('click', () => st && inspect(t.id));
    return t;
  });
  $('photos').replaceChildren(...tiles.filter((t) => t.item.photo).map((t) => t.box));
  $('docs').replaceChildren(...tiles.filter((t) => !t.item.photo).map((t) => t.box));
}

let freshKey = '';
/** 지금 시각의 가짜 PC를 그린다. */
function show() {
  if (!core) return;
  const atEnd = now >= front;
  core.seek(atEnd ? st!.frontier : clock.toN(now));
  st = core.state();
  for (const t of tiles) {
    const f = st.files.find((f) => f.id === t.id);
    const ver = f ? f.ver : -2;
    t.box.classList.toggle('sel', focus?.id === t.id);
    if (ver === t.ver) continue;
    t.ver = ver;
    t.box.classList.toggle('gone', !f);
    t.box.classList.toggle('locked', !!f && f.path !== t.item.path);
    t.name.textContent = f ? (f.path === t.item.path ? t.item.label : `${t.item.label}${t.canvas ? ' ' : ''}.${f.path.split('.').pop()}`) : t.item.label + ' (지워짐)';
    if (!f) continue;
    const b = core.file(f.path);
    if (t.canvas) drawBmp(t.canvas, b);
    else t.body!.textContent = new TextDecoder().decode(b).replace(/\r\n/g, '\n').replace(/[\u0000-\u0008\u000b-\u001f]/g, '·').replace(/\n+/g, ' ');
  }
  const known = new Set(tiles.map((t) => t.id));
  const fresh = st.files.filter((f) => !known.has(f.id) && f.path !== MARK[0] && !f.path.endsWith('\\' + exeName));
  const k = fresh.map((f) => f.id + ':' + f.ver).join();
  if (k !== freshKey) {
    freshKey = k;
    document.querySelector<HTMLElement>('.fresh')!.hidden = !fresh.length;
    $('fresh').replaceChildren(...fresh.map((f) => {
      const b = button('', 'file', () => inspect(f.id));
      const c = f.path.endsWith('.bmp') && el('canvas');
      if (c) { c.width = W; c.height = H; drawBmp(c, core!.file(f.path)); }
      b.append(c || el('i'), el('span', '', nice(f.path)));
      return b;
    }));
  }
  document.querySelector<HTMLElement>('.console')!.hidden = !st.out;
  if ($('console').textContent !== st.out) $('console').textContent = st.out;
  $('screen').classList.toggle('taken', !!st.wallpaper);
  const d = $('dialog'), w = atEnd && ending?.kind === 'wait' ? ending : null;
  if (d.hidden === !!w) {
    d.hidden = !w;
    if (w) {
      d.querySelector('h2')!.textContent = w.title;
      d.querySelector('p')!.textContent = w.text;
    }
  }
  $('exe').classList.toggle('run', !(atEnd && ending && ending.kind !== 'wait'));
  $('clock').textContent = hhmmss(now);
  draw();
}

// ---- 오른쪽: 일지 ----

function note(e: Ev) {
  if (e.kind === '잠') return;
  const io = e.kind === '읽기' || e.kind === '쓰기';
  // 복사처럼 두 파일을 번갈아 다루는 때도 묶이게 바로 앞 두 줄까지 본다.
  const r = io ? rows.slice(-2).find((r) => r.file === e.file && r.count) : undefined;
  if (r) {
    r.count++; r.last = e.ms;
    if (e.kind === '쓰기') { r.wrote++; r.kind = r.kind === '읽기' ? '고쳐 쓰기' : r.kind; }
    if (view === 'log' && r.box) paint(r);
    return;
  }
  const n: Row = { ms: clock.toMs(e.n), last: e.ms, file: e.file, kind: e.kind, path: e.path, detail: e.detail, count: +io, wrote: +(e.kind === '쓰기'), first: e.i, box: null };
  rows.push(n);
  if (view === 'log') append(n);
}
function paint(r: Row) {
  const times = r.wrote || r.count, many = times > 1 ? `${times}번` : '';
  const what = r.kind === '고쳐 쓰기' ? '읽고 그 위에 덮어썼어요' : KINDS[r.kind] ?? r.kind;
  const who = r.kind === '알림창' ? r.path : r.kind === '뒤지기' ? base(r.path.replace(/\\[^\\]*$/, '')) + ' 폴더' : r.path ? nice(r.path) : r.kind === '난수' ? '난수 ' + r.detail : r.detail;
  r.box!.className = 'row ' + (r.kind === '고쳐 쓰기' ? 'hot' : ['난수', '시계'].includes(r.kind) ? 'born' : ['레지스트리', '배경화면', '지우기', '이름 바꾸기'].includes(r.kind) ? 'warm' : '');
  r.box!.replaceChildren(el('time', '', sec(r.ms)), el('b', '', who), el('span', '', what, many && el('em', '', many)));
}
function append(r: Row) {
  const list = document.querySelector('#panel .log');
  if (!list) return;
  r.box = button('', 'row', () => glide(r.ms + 0.01));
  paint(r);
  const stick = list.scrollTop + list.clientHeight > list.scrollHeight - 60;
  list.append(r.box);
  if (stick) list.scrollTop = list.scrollHeight;
}
function log() {
  view = 'log'; focus = null;
  $('panel').replaceChildren(el('div', 'sum'), el('div', 'log'));
  for (const r of rows) append(r);
  head();
}
/** 원래 있던 파일 가운데 내용이 바뀐 것과 그 첫 쓰기 */
function touched(): { t: Tile; e: Ev }[] {
  return tiles.flatMap((t) => {
    const e = events.find((e) => e.kind === '쓰기' && e.file === t.id);
    return e ? [{ t, e }] : [];
  });
}
function report(i: number): Report {
  let r = reports.get(i);
  if (!r) reports.set(i, (r = core!.investigate(i)));
  return r;
}
function head() {
  const s = document.querySelector('#panel .sum');
  if (!s) return;
  if (!ending || playing) {
    s.replaceChildren(el('h2', '', '지금 하고 있는 일'), el('p', 'lead', `${josa(exeName.replace(/\.exe$/i, ''), '이', '가')} 윈도우에 부탁한 일을 모두 적고 있어요.`));
    return;
  }
  // 조사는 하나에 1초 가까이 걸릴 수 있어서 화면을 그리는 틈틈이 하나씩 한다.
  const all = touched(), left = all.find(({ e }) => !reports.has(e.i));
  if (left) {
    const c = core, before = ending;
    setTimeout(() => {
      if (core !== c || ending !== before || view !== 'log') return;
      report(left.e.i);
      head();
    }, 30);
  }
  const hurt = all.filter(({ e }) => reports.has(e.i) && verdict(reports.get(e.i)!).bad);
  const kids: Kid[] = [];
  if (ending.kind === 'missing') kids.push(el('h2', '', '여기까지만 켤 수 있어요'), el('p', 'lead', `${ending.text}. 가짜 윈도우에 아직 없는 기능이라 멈췄어요. 여기까지의 시간은 되감아 볼 수 있어요.`));
  else if (ending.kind === 'crash') kids.push(el('h2', '', '프로그램이 스스로 고장 났어요'), el('p', 'lead', ending.text));
  if (left && ending.kind !== 'missing' && ending.kind !== 'crash') {
    kids.push(el('h2', 'bad', `파일 ${all.length}개의 내용이 바뀌었어요`), el('p', 'lead', `누가 무엇을 했는지 하나씩 살펴보는 중이에요 (${all.filter(({ e }) => reports.has(e.i)).length}/${all.length})`));
  } else if (hurt.length) {
    const p = hurt.filter((h) => h.t.item.photo).length, d = hurt.length - p;
    kids.push(el('h2', 'bad', `${josa([p && `사진 ${p}장`, d && `문서 ${d}개`].filter(Boolean).join('과 '), '이', '가')} 망가졌어요`),
      el('p', 'lead', '시간을 되감아 누가, 언제, 무엇으로 망쳤는지 찾아볼게요. 가짜 PC에서 망가진 파일을 눌러도 돼요.'),
      button('되감아서 범인 찾기', 'main', () => inspect(hurt.reduce((a, b) => (a.e.n < b.e.n ? a : b)).t.id)));
  } else if (ending.kind === 'exit' || ending.kind === 'wait') {
    const made = events.some((e) => e.kind === '쓰기');
    kids.push(el('h2', 'ok', '망가진 파일이 없어요'), el('p', 'lead', made ? '파일을 쓰기는 했지만 원래 있던 사진과 문서는 그대로예요. 새로 생긴 파일을 누르면 어디서 온 내용인지 알려 드려요.' : events.length ? '원래 있던 사진과 문서는 그대로예요.' : '파일이나 설정을 건드린 적이 한 번도 없어요.'));
  }
  s.replaceChildren(...kids.filter((k): k is Node => !!k));
}
function finish() {
  if (view === 'log') {
    head();
    const list = document.querySelector('#panel .log')!;
    list.scrollTop = list.scrollHeight;
  }
}

// ---- 오른쪽: 범인 ----

function strip(hex: string, cls: string) {
  const b = hex.match(/../g) ?? [];
  const s = el('div', 'strip ' + cls);
  for (let i = 0; i < (b.length > 16 ? 32 : 16); i++) {
    const c = el('i');
    if (b[i]) c.style.setProperty('--v', String(parseInt(b[i], 16) / 255));
    else c.className = 'none';
    s.append(c);
  }
  s.title = b.slice(0, 32).join(' ');
  return s;
}
/** 글로 읽히는 내용이면 글로도 보여 준다. */
function readable(hex: string): string {
  const s = new TextDecoder().decode(new Uint8Array((hex.match(/../g) ?? []).map((x) => parseInt(x, 16))));
  const good = [...s].filter((c) => /[\p{L}\p{N}\p{P} \r\n]/u.test(c)).length;
  return s.length > 5 && good > s.length * 0.9 ? s.replace(/\s+/g, ' ').slice(0, 26) : '';
}

function inspect(id: number) {
  if (!core || !events.length) return;
  stopAll();
  const e = events.find((e) => e.kind === '쓰기' && e.file === id);
  const t = tiles.find((t) => t.id === id);
  if (!e) {
    focus = { id, bad: false };
    view = 'case';
    $('panel').replaceChildren(back(), el('h2', 'ok', `${josa(t?.item.label ?? '이 파일', '은', '는')} 멀쩡해요`), el('p', 'lead', '지금까지 이 파일에 무언가를 쓴 적이 없어요.'));
    show();
    return;
  }
  const r = report(e.i), v = verdict(r);
  focus = { id, bad: v.bad };
  const at = clock.toMs(e.n);
  // 망가지기 직전이 아니라 망가지는 한가운데를 보여 줘야 눈에 들어온다.
  const w = events.filter((x) => x.kind === '쓰기' && x.file === id);
  const mid = clock.toMs(w[Math.floor(w.length * 0.45)].n + 1);
  story(e, r, t, at, mid);
  glide(v.bad ? mid : clock.toMs(w[w.length - 1].n + 1));
}
const back = () => button('← 전체 기록', 'link', () => { log(); show(); });

/** 섞는 명령 앞뒤로 세 줄씩만 */
function around(m: NonNullable<Report['mix']>): [number, number] {
  const i = m.around.findIndex(([a]) => a === m.eip);
  return [Math.max(0, i - 3), i + 3];
}
function jump(text: string, ms: number) {
  return button(text, 'jump', () => glide(ms));
}
function story(e: Ev, r: Report, t: Tile | undefined, at: number, mid: number) {
  view = 'case';
  const v = verdict(r), kids: Kid[] = [back(), el('h2', v.bad ? 'bad' : 'ok', v.title), el('p', 'lead', v.text)];
  const keys = r.sources.filter((s) => s.kind === 'random' || s.kind === 'clock' || s.kind === 'baked');
  const from = r.sources.find((s) => s.kind === 'file');
  if (r.mix && v.bad) {
    const k = keys[0], words = k && key(k), m = r.mix;
    kids.push(el('ol', 'chain',
      k && el('li', 'key', el('header', '', el('time', '', sec(clock.toMs(k.n))), el('b', '', words!.title)), strip(k.value, 'k'), el('p', '', words!.text), jump('열쇠가 태어난 순간으로', clock.toMs(k.n))),
      el('li', 'mix', el('header', '', el('time', '', sec(clock.toMs(m.n))), el('b', '', '열쇠와 내용을 섞은 곳')),
        el('div', 'code', ...m.around.slice(...around(m)).map(([a, x]) => el('code', a === m.eip ? 'hit' : '', el('span', '', a.toString(16).padStart(8, '0')), x))),
        el('p', '', `${josa(op(m.text), '이에요', '예요')}. 프로그램 속 ${m.func.toString(16).padStart(8, '0')} 번지에서 시작하는 함수 안에 있어요.`), jump('섞는 순간으로', clock.toMs(m.n))),
      el('li', 'hurt', el('header', '', el('time', '', sec(at)), el('b', '', '원본 위에 덮어쓰기')),
        el('div', 'pair', el('span', '', '원래'), strip(r.before, 'o'), el('span', '', '바뀐 뒤'), strip(r.after, 'x')),
        el('p', '', readable(r.before) ? `“${readable(r.before)}…”로 시작하던 글이 알아볼 수 없는 값이 됐어요.` : '칸 하나가 1바이트예요. 열쇠와 섞여서 원래 값을 알아볼 수 없어요.'),
        el('div', 'jumps', jump('망가지기 직전', at - 0.02), jump('망가지는 중', mid)))));
  } else {
    if (from) kids.push(el('div', 'plain', el('header', '', el('time', '', sec(clock.toMs(from.n))), el('b', '', `${nice(from.path)}에서 읽음`)), strip(from.value || r.after, 'o')));
    kids.push(el('div', 'plain', el('header', '', el('time', '', sec(at)), el('b', '', `${nice(e.path)}에 씀`)), strip(r.after, r.verdict === 'Changed' ? 'x' : 'o'), readable(r.after) && el('p', '', `“${readable(r.after)}…”`)));
  }
  kids.push(el('p', 'note', `쓰인 ${r.len.toLocaleString()}바이트가 어디서 왔는지 실행을 거꾸로 따라갔어요. ${r.skipped ? `시간을 ${r.walked + r.skipped}토막으로 나눠 ${r.walked}토막을 다시 살펴봤고, 이 내용과 상관없는 ${r.skipped}토막은 건너뛰었어요.` : ''}`));
  const rest = touched().filter((x) => x.t !== t), more = rest.filter((x) => reports.has(x.e.i) && verdict(reports.get(x.e.i)!).bad);
  if (v.bad && more.length && rest.every((x) => reports.has(x.e.i))) {
    const same = more.filter((x) => reports.get(x.e.i)!.mix?.func === r.mix?.func).length;
    kids.push(el('p', 'same', same === more.length ? `나머지 ${more.length}개 파일도 모두 같은 함수가 망쳤어요.` : `나머지 ${more.length}개 가운데 ${same}개도 같은 함수가 망쳤어요.`));
  }
  $('panel').replaceChildren(...kids.filter((k): k is Node => !!k));
  $('panel').scrollTop = 0;
}

// ---- 아래: 시간 막대 ----

const COLORS: Record<string, string> = { '쓰기': '#e5432d', '난수': '#d99a1c', '시계': '#d99a1c', '레지스트리': '#7b5ea7', '배경화면': '#7b5ea7', '알림창': '#7b5ea7', '이름 바꾸기': '#a34a3a', '읽기': '#1f7a80' };
const PINS: Record<string, string> = { '난수': '열쇠 재료', '시계': '시계 확인', '레지스트리': '설정 변경', '배경화면': '배경화면' };
let filmKey = '';
const span = () => (ending ? front : Math.max(front * 1.04, 9000)) || 9000;

function draw() {
  const all = span(), pos = (ms: number) => `${(Math.min(ms, all) / all) * 100}%`;
  $('head').style.left = pos(now);
  $('track').style.setProperty('--done', pos(front));
  $('track').setAttribute('aria-valuenow', String(Math.round((now / all) * 100)));
  $('track').setAttribute('aria-valuetext', hhmmss(now));
  $('time').textContent = hhmmss(now);
  $('count').textContent = st ? `명령 ${Math.min(clock.toN(now), st.frontier).toLocaleString()}번째` : '아직 시작하지 않았어요';
  $('play').className = playing ? 'pause' : now >= front && ending ? 'replay' : '';
  $('play').setAttribute('aria-label', playing ? '멈춤' : '재생');
  ($('play') as HTMLButtonElement).disabled = !core;
  $('fast').hidden = !core || !!ending;
  const k = `${events.length}:${Math.round(all)}:${$('track').clientWidth}:${focus?.id}`;
  if (k === filmKey) return;
  filmKey = k;
  // 파일마다 쓰인 구간을 사진 조각으로 놓는다.
  const film: HTMLElement[] = [];
  for (const t of tiles) {
    const w = events.filter((e) => e.kind === '쓰기' && e.file === t.id);
    if (!w.length) continue;
    const a = clock.toMs(w[0].n), b = clock.toMs(w[w.length - 1].n);
    const f = button('', 'clip' + (focus?.id === t.id ? ' sel' : ''), () => inspect(t.id));
    f.style.left = pos(a); f.style.width = `max(6px, ${((b - a) / all) * 100}%)`;
    f.setAttribute('aria-label', t.item.label);
    f.append(t.item.photo ? thumb(t.item) : el('i', 'page'));
    film.push(f);
  }
  $('film').replaceChildren(...film);
  const marks = rows.filter((r) => r.kind in PINS).filter((r, i, l) => l.findIndex((x) => x.kind === r.kind) === i);
  const pins: { ms: number; kinds: string[] }[] = [];
  for (const m of marks) {
    const p = pins[pins.length - 1];
    if (p && ((m.ms - p.ms) / all) * $('track').clientWidth < 90) p.kinds.push(m.kind);
    else pins.push({ ms: m.ms, kinds: [m.kind] });
  }
  $('pins').replaceChildren(...pins.map((m) => {
    const p = button(m.kinds.map((k) => PINS[k]).join(', '), 'pin' + (m.ms > all * 0.85 ? ' flip' : ''), () => glide(m.ms + 0.01));
    p.style.left = pos(m.ms);
    p.style.setProperty('--c', COLORS[m.kinds[0]]);
    return p;
  }));
  const c = $<HTMLCanvasElement>('ticks'), d = devicePixelRatio, cw = c.clientWidth, ch = c.clientHeight;
  c.width = cw * d; c.height = ch * d;
  const g = c.getContext('2d')!;
  g.scale(d, d);
  for (const e of events) {
    if (e.kind === '잠') continue;
    g.fillStyle = COLORS[e.kind] ?? '#b9ae9d';
    g.globalAlpha = e.kind === '읽기' || e.kind === '쓰기' ? 0.5 : 1;
    const y = e.kind === '읽기' ? ch / 2 : 0;
    g.fillRect((clock.toMs(e.n) / all) * cw, y, 1, ch / 2);
  }
}
const thumbs = new Map<Item, string>();
function thumb(i: Item) {
  if (!thumbs.has(i)) {
    const c = el('canvas');
    c.width = W; c.height = H;
    drawBmp(c, i.data);
    thumbs.set(i, c.toDataURL('image/png'));
  }
  const m = el('img');
  m.src = thumbs.get(i)!; m.alt = ''; m.draggable = false;
  return m;
}

// ---- 손대는 곳 ----

function drag(e: PointerEvent) {
  const b = $('track').getBoundingClientRect();
  go(((e.clientX - b.left) / b.width) * span());
}
$('track').addEventListener('pointerdown', (e) => {
  if (!core || (e.target as HTMLElement).closest('button')) return;
  stopAll();
  $('track').setPointerCapture(e.pointerId);
  drag(e);
});
$('track').addEventListener('pointermove', (e) => $('track').hasPointerCapture(e.pointerId) && drag(e));
$('track').addEventListener('keydown', (e) => {
  const d = { ArrowLeft: -100, ArrowRight: 100, Home: -1e12, End: 1e12 }[e.key];
  if (!core || d === undefined) return;
  e.preventDefault();
  stopAll();
  go(now + d);
});
$('play').addEventListener('click', () => {
  if (!core) return;
  if (playing) { stopAll(); draw(); return; }
  stopAll();
  if (ending && now >= front) now = 0;
  speed = SPEED;
  playing = true;
  loop();
});
$('fast').addEventListener('click', () => { if (!core) return; stopAll(); speed = FAST; now = front; playing = true; loop(); });
$('again').addEventListener('click', pick);
$('dialog').querySelector('button')!.addEventListener('click', () => {
  if (!core || ending?.kind !== 'wait') return;
  core.answer(1);
  ending = null;
  now = front;
  playing = true;
  loop();
});
addEventListener('resize', () => { filmKey = ''; draw(); });
addEventListener('dragover', (e) => { e.preventDefault(); document.body.classList.add('over'); });
addEventListener('dragleave', (e) => { if (!e.relatedTarget) document.body.classList.remove('over'); });
addEventListener('drop', (e) => {
  e.preventDefault();
  document.body.classList.remove('over');
  const f = e.dataTransfer?.files[0];
  if (f) own(f);
});

belongings().then((i) => { items = i; pick(); });
