import 'pretendard/dist/web/variable/pretendardvariable-dynamic-subset.css';
import '@fontsource/jetbrains-mono/400.css';
import '@fontsource/jetbrains-mono/700.css';
import './style.css';
import { Core, get, type End, type Ev, type Report, type State } from './core';
import { Clock, hhmmss, sec } from './clock';
import { base, belongings, drawBmp, H, HOME, type Item, MARK, nice, W } from './files';
import { BUTTONS, josa, key, KINDS, op, verdict } from './words';
import { Windows } from './windows';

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
  { file: 'window.exe', name: '사진 정리 도우미.exe', text: '창이 떠요. 단추는 직접 눌러 보세요', brisk: true },
  { file: 'locker.exe', name: '사진 자동 정리.exe', text: '켜기만 하면 사진을 정리해 준다는 프로그램' },
  { file: 'clock.exe', name: '사진 자동 정리 2.exe', text: '위와 닮았지만 속이 조금 다른 프로그램' },
  { file: 'backup.exe', name: '사진 백업.exe', text: '사진과 문서를 다른 폴더에 복사해 준다는 프로그램' },
];
const SPEED = 0.5, FAST = 8;
/** 이만큼(ms) 아무 일도 없으면 할 일을 마친 것으로 보고 정리해 준다. */
const QUIET = 2500;

/** 파일 하나와 그것을 보여 주는 화면 조각. 이름이 바뀌어도 번호(id)로 같은 파일임을 안다. */
type Tile = { item: Item; id: number; ver: number; box: HTMLElement; name: HTMLElement; canvas: HTMLCanvasElement | null; body: HTMLElement | null };
/** 이어진 읽기와 쓰기를 한 줄로 묶은 일지 */
type Row = { ms: number; last: number; file: number; kind: string; path: string; detail: string; count: number; wrote: number; first: number; box: HTMLElement | null };

let items: Item[] = [];
let core: Core | null = null;
let tiles: Tile[] = [];
let st: State | null = null;
/** 가짜 PC가 살아온 한 갈래의 시간. "그때 막았다면"을 하면 하나가 더 생긴다. */
type World = {
  clock: Clock; rows: Row[];
  events: Ev[]; // 잠든 것은 뺀 일지
  count: number; // 잠든 것까지 합친 수
  reports: Map<number, Report>;
  ending: End | null; // 맨 앞(가장 나중) 시점에서 멈춘 까닭
  idle: number | null; // 할 일이 없어서 이 시각(ms)까지 기다리는 중
  front: number; // 여기까지 지났다(ms)
  ran: number; // 그중 본체가 아는 시각. 기다리는 동안은 front만 앞서간다
  seen: number; // 마지막으로 일지에 무언가 적힌 때
  fork: number | null; // 갈라져 나온 시각
  safe: Set<number> | null; // 끝까지 멀쩡했던 파일
};
const world = (): World => ({ clock: new Clock(), events: [], count: 0, rows: [], reports: new Map(), ending: null, idle: null, front: 0, ran: 0, seen: 0, fork: null, safe: null });
let here = world();
let there: World | null = null; // 다른 쪽 세상
let now = 0; // 지금 보고 있는 시각(ms)
let playing = false, speed = SPEED, last = 0, gliding = 0;
let brisk = false; // 창을 쓰는 프로그램처럼 할 일이 있을 때는 힘껏, 없을 때는 제 속도로 돌린다
let rested = 0; // 멈춰 선 진짜 시각
let exeName = '';
let view: 'pick' | 'log' | 'case' | 'what' = 'pick';
const guest = new Windows($('guest'), touch);
let focus: { id: number; bad: boolean } | null = null;

// ---- 고르기 ----

function pick() {
  stopAll();
  core = null; st = null; view = 'pick'; here = world(); there = null; now = 0; focus = null;
  document.body.dataset.state = 'pick';
  guest.clear();
  sides();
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
      const b = button('', 'card', async () => start(new Uint8Array(await (await get('samples/' + s.file)).arrayBuffer()), s.name, s.brisk));
      b.append(el('i', 'exe'), el('b', '', s.name), el('span', '', s.text));
      return b;
    })),
    drop,
    el('p', 'note', '견본은 모두 이 프로젝트에서 직접 만든 연습용이에요. 가짜 PC 밖에서는 아무 일도 하지 않아요.'),
  );
  draw();
}
async function own(f: File) {
  start(new Uint8Array(await f.arrayBuffer()), f.name, true);
}

async function start(exe: Uint8Array, name: string, quick = false) {
  stopAll();
  here = world(); there = null; now = 0; focus = null; brisk = quick; speed = brisk ? 1 : SPEED;
  const c = await Core.open();
  const r = c.boot(exe, `${HOME}Desktop\\${name}`, [...items.map((i): [string, Uint8Array] => [i.path, i.data]), MARK], guest.fit());
  exeName = name;
  if (!r.ok) {
    $('panel').replaceChildren(el('h2', '', '이 파일은 켤 수 없어요'), el('p', 'lead', r.why ?? ''), button('다른 파일 고르기', 'main', pick));
    return;
  }
  core = c;
  $('again').hidden = false;
  document.body.dataset.state = 'on';
  guest.clear();
  sides();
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
    if (now > here.front) {
      if (!here.ending) advance();
      // 끝을 이미 실행해 봤어도 화면의 시각이 거기 닿아야 끝난 것이다.
      if (here.ending && now >= here.front) { now = here.front; playing = false; rested = t; finish(); }
      else if (resting()) finish();
    }
    show();
    if (view === 'log') head();
    if (playing) last = requestAnimationFrame(step);
  };
  last = requestAnimationFrame(step);
}
/** 창을 띄운 채 한동안 아무 일도 하지 않는가 */
const resting = () => (here.idle !== null || here.ending?.kind === 'idle') && now - here.seen > QUIET;
/** 아직 가 보지 않은 시간을 실행한다. 한 화면에 너무 오래 붙잡혀 있지 않게 끊는다. */
function advance() {
  const until = performance.now() + 24;
  while (!here.ending && performance.now() < until) {
    if (here.idle !== null) {
      if (now < here.idle) break;
      core!.input(here.idle - here.ran);
      take();
    } else {
      if (!brisk && here.front >= now) break;
      core!.run(brisk ? 300_000 : Math.min(500_000, Math.max(200, (now - here.front) * 10_000)));
      take();
    }
  }
  if (here.idle !== null) here.front = now = Math.max(now, here.front);
  else if (brisk || here.front < now) now = here.front;
}
function take() {
  for (const e of core!.events(here.count)) {
    here.count++;
    here.clock.add(e);
    if (e.kind === '잠') continue;
    here.events.push(e);
    note(e);
    if (e.kind !== '시계') here.seen = here.clock.toMs(e.n);
  }
  st = core!.state();
  here.idle = st.end?.kind === 'idle' ? st.end.until : null;
  here.ending = here.idle === null ? st.end : null;
  here.front = here.clock.toMs(st.frontier);
  here.ran = st.ms;
}
/** 창 위에서 마우스를 움직이거나 글쇠를 누른다. */
function touch(msg: number, w: number, l: number) {
  if (!core || (here.ending && here.ending.kind !== 'idle')) return;
  if (now < here.front - 50) {
    // 지난 시간은 바꿀 수 없다. 누르려고 하면 지금으로 데려온다.
    if (msg !== 0x200 && msg !== 0x202 && msg !== 0x101 && !playing) glide(here.front);
    return;
  }
  if (here.ending) now += Math.min(1500, performance.now() - rested);
  core.input(here.ending || here.idle !== null ? Math.max(0, Math.round(now - here.ran)) : 0, msg, w, l);
  here.ending = null;
  here.idle = null;
  if (!playing) { playing = true; loop(); }
}
function go(ms: number) {
  now = Math.max(0, Math.min(ms, here.front));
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

/** 사건이나 파일을 다시 그리게 한다. */
function stale() {
  freshKey = filmKey = '';
  for (const t of tiles) t.ver = -1;
}
let freshKey = '';
/** 지금 시각의 가짜 PC를 그린다. */
function show() {
  if (!core) return;
  const atEnd = now >= here.front;
  core.seek(atEnd ? st!.frontier : here.clock.toN(now));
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
  guest.draw(core);
  const d = $('dialog'), w = atEnd && here.ending?.kind === 'wait' ? here.ending : null;
  if (d.hidden === !!w) {
    d.hidden = !w;
    if (w) {
      d.querySelector('h2')!.textContent = w.title;
      d.querySelector('p')!.textContent = w.text;
      const all = BUTTONS[w.style & 15] ?? BUTTONS[0], usual = (w.style >> 8) & 3;
      d.querySelector('div')!.replaceChildren(...all.map(([id, text], i) => button(text, i === usual ? 'usual' : '', () => reply(id))));
    }
  }
  $('exe').classList.toggle('run', !(atEnd && here.ending && !['wait', 'idle'].includes(here.ending.kind)));
  $('clock').textContent = hhmmss(now);
  draw();
}

// ---- 오른쪽: 일지 ----

function note(e: Ev) {
  if (e.kind === '없는 기능') return; // 가짜 윈도우의 사정이지 프로그램이 한 일이 아니다
  const io = ['읽기', '쓰기', '시계'].includes(e.kind);
  // 복사처럼 두 파일을 번갈아 다루는 때도 묶이게 바로 앞 두 줄까지 본다.
  const r = io ? here.rows.slice(-2).find((r) => r.file === e.file && r.count && (r.kind === '시계') === (e.kind === '시계')) : undefined;
  if (r) {
    r.count++; r.last = e.ms;
    if (e.kind === '쓰기') { r.wrote++; r.kind = r.kind === '읽기' ? '고쳐 쓰기' : r.kind; }
    if (view === 'log' && r.box) paint(r);
    return;
  }
  const n: Row = { ms: here.clock.toMs(e.n), last: e.ms, file: e.file, kind: e.kind, path: e.path, detail: e.detail, count: +io, wrote: +(e.kind === '쓰기'), first: e.i, box: null };
  here.rows.push(n);
  if (view === 'log') append(n);
}
function paint(r: Row) {
  const times = r.wrote || r.count, many = times > 1 ? `${times}번` : '';
  const what = r.kind === '고쳐 쓰기' ? '읽고 그 위에 덮어썼어요' : r.kind === '막음' ? r.detail.replace(/막음$/, '막았어요') : KINDS[r.kind] ?? r.kind;
  const who = r.kind === '알림창' || r.kind === '창' ? r.path || '제목 없는 창' : r.kind === '예외' ? '프로그램 안의 오류' : r.kind === '시계' ? '컴퓨터 시계' : r.kind === '뒤지기' ? base(r.path.replace(/\\[^\\]*$/, '')) + ' 폴더' : r.path ? nice(r.path) : r.kind === '난수' ? '난수 ' + r.detail : r.detail;
  r.box!.className = 'row ' + (r.kind === '고쳐 쓰기' ? 'hot' : ['난수', '시계'].includes(r.kind) ? 'born' : ['레지스트리', '배경화면', '지우기', '이름 바꾸기'].includes(r.kind) ? 'warm' : r.kind === '막음' ? 'safe' : '');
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
  for (const r of here.rows) append(r);
  head();
}
/** 원래 있던 파일 가운데 내용이 바뀐 것과 그 첫 쓰기 */
function touched(): { t: Tile; e: Ev }[] {
  return tiles.flatMap((t) => {
    const e = here.events.find((e) => e.kind === '쓰기' && e.file === t.id);
    return e ? [{ t, e }] : [];
  });
}
function report(i: number): Report {
  let r = here.reports.get(i);
  if (!r) here.reports.set(i, (r = core!.investigate(i)));
  return r;
}
let headKey = '';
function head(again = false) {
  const s = document.querySelector('#panel .sum');
  if (!s) return;
  const end = here.ending ?? (resting() ? { kind: 'idle' as const, until: null } : null), busy = !end || (playing && !resting());
  // 창 위에서 마우스만 움직여도 여기로 온다. 달라진 것이 없으면 누르던 단추를 갈아 끼우지 않는다.
  const k = [here.fork, busy, end?.kind, here.rows.length, here.reports.size, !!there].join();
  if (k === headKey && s.childElementCount && !again) return;
  headKey = k;
  if (busy) {
    s.replaceChildren(el('h2', '', '지금 하고 있는 일'), el('p', 'lead', `${josa(exeName.replace(/\.exe$/i, ''), '이', '가')} 윈도우에 부탁한 일을 모두 적고 있어요.`));
    return;
  }
  // 조사는 하나에 1초 가까이 걸릴 수 있어서 화면을 그리는 틈틈이 하나씩 한다.
  const all = touched(), left = all.find(({ e }) => !here.reports.has(e.i));
  if (left) {
    const c = core, w = here;
    setTimeout(() => {
      if (core !== c || here !== w || view !== 'log') return;
      report(left.e.i);
      head(true);
    }, 30);
  }
  const hurt = all.filter(({ e }) => here.reports.has(e.i) && verdict(here.reports.get(e.i)!).bad);
  const kids: Kid[] = [], lost = tiles.filter((t) => !st!.files.some((f) => f.id === t.id));
  if (end.kind === 'missing') kids.push(el('h2', '', '여기까지만 켤 수 있어요'), el('p', 'lead', `${end.text}. 가짜 윈도우에 아직 없는 기능이라 멈췄어요. 여기까지의 시간은 되감아 볼 수 있어요.`));
  else if (end.kind === 'crash') kids.push(el('h2', '', '프로그램이 스스로 고장 났어요'), el('p', 'lead', end.text));
  if (left && end.kind !== 'missing' && end.kind !== 'crash') {
    kids.push(el('h2', 'bad', `파일 ${all.length}개의 내용이 바뀌었어요`), el('p', 'lead', `누가 무엇을 했는지 하나씩 살펴보는 중이에요 (${all.filter(({ e }) => here.reports.has(e.i)).length}/${all.length})`));
  } else if (hurt.length) {
    const p = hurt.filter((h) => h.t.item.photo).length, d = hurt.length - p;
    kids.push(el('h2', 'bad', `${josa([p && `사진 ${p}장`, d && `문서 ${d}개`].filter(Boolean).join('과 '), '이', '가')} 망가졌어요`),
      el('p', 'lead', '시간을 되감아 누가, 언제, 무엇으로 망쳤는지 찾아볼게요. 가짜 PC에서 망가진 파일을 눌러도 돼요.'),
      button('되감아서 범인 찾기', 'main', () => inspect(hurt.reduce((a, b) => (a.e.n < b.e.n ? a : b)).t.id)));
  } else if (lost.length) {
    kids.push(el('h2', 'bad', `원래 있던 파일 ${lost.length}개가 지워졌어요`), el('p', 'lead', '내용을 바꾸지는 않고 통째로 없앴어요. 시간 막대를 앞으로 끌면 지워지기 전으로 돌아가요.'));
  } else if (end.kind === 'idle' && !here.events.some((e) => e.kind === '쓰기')) {
    kids.push(el('h2', '', '창이 떴어요'), el('p', 'lead', '가짜 PC 속의 창을 직접 눌러 보고 글자도 쳐 보세요. 그동안 무슨 일을 하는지 모두 적어 둘게요.'));
  } else if (['exit', 'wait', 'idle'].includes(end.kind)) {
    const made = here.events.some((e) => e.kind === '쓰기');
    kids.push(el('h2', 'ok', '망가진 파일이 없어요'), el('p', 'lead', made ? '파일을 쓰기는 했지만 원래 있던 사진과 문서는 그대로예요. 새로 생긴 파일을 누르면 어디서 온 내용인지 알려 드려요.' : here.events.length ? '원래 있던 사진과 문서는 그대로예요.' : '파일이나 설정을 건드린 적이 한 번도 없어요.'));
  }
  if (here.fork !== null && there) kids.push(button('원래 일어난 일과 비교하기', 'link', compare));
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
  if (!core || !here.events.length) return;
  stopAll();
  const e = here.events.find((e) => e.kind === '쓰기' && e.file === id), no = here.events.filter((e) => e.kind === '막음' && e.file === id);
  const t = tiles.find((t) => t.id === id);
  if (!e) {
    focus = { id, bad: false };
    view = 'case';
    $('panel').replaceChildren(back(), el('h2', 'ok', `${josa(t?.item.label ?? '이 파일', '은', '는')} 멀쩡해요`), el('p', 'lead', no.length ? '프로그램이 건드리려 했지만 막아서 그대로예요.' : '지금까지 이 파일에 무언가를 쓴 적이 없어요.'));
    show();
    return;
  }
  const r = report(e.i), v = verdict(r);
  focus = { id, bad: v.bad };
  const at = here.clock.toMs(e.n);
  // 망가지기 직전이 아니라 망가지는 한가운데를 보여 줘야 눈에 들어온다.
  const w = here.events.filter((x) => x.kind === '쓰기' && x.file === id);
  const mid = here.clock.toMs(w[Math.floor(w.length * 0.45)].n + 1);
  story(e, r, t, at, mid);
  glide(v.bad ? mid : here.clock.toMs(w[w.length - 1].n + 1));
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
      k && el('li', 'key', el('header', '', el('time', '', sec(here.clock.toMs(k.n))), el('b', '', words!.title)), strip(k.value, 'k'), el('p', '', words!.text), jump('열쇠가 태어난 순간으로', here.clock.toMs(k.n))),
      el('li', 'mix', el('header', '', el('time', '', sec(here.clock.toMs(m.n))), el('b', '', '열쇠와 내용을 섞은 곳')),
        el('div', 'code', ...m.around.slice(...around(m)).map(([a, x]) => el('code', a === m.eip ? 'hit' : '', el('span', '', a.toString(16).padStart(8, '0')), x))),
        el('p', '', `${josa(op(m.text), '이에요', '예요')}. 프로그램 속 ${m.func.toString(16).padStart(8, '0')} 번지에서 시작하는 함수 안에 있어요.`), jump('섞는 순간으로', here.clock.toMs(m.n))),
      el('li', 'hurt', el('header', '', el('time', '', sec(at)), el('b', '', '원본 위에 덮어쓰기')),
        el('div', 'pair', el('span', '', '원래'), strip(r.before, 'o'), el('span', '', '바뀐 뒤'), strip(r.after, 'x')),
        el('p', '', readable(r.before) ? `“${readable(r.before)}…”로 시작하던 글이 알아볼 수 없는 값이 됐어요.` : '칸 하나가 1바이트예요. 열쇠와 섞여서 원래 값을 알아볼 수 없어요.'),
        el('div', 'jumps', jump('망가지기 직전', at - 0.02), jump('망가지는 중', mid)))));
    if (here.fork === null) kids.push(button('바로 이 순간에 막았다면?', 'main calm', () => block(at)));
  } else {
    if (from) kids.push(el('div', 'plain', el('header', '', el('time', '', sec(here.clock.toMs(from.n))), el('b', '', `${nice(from.path)}에서 읽음`)), strip(from.value || r.after, 'o')));
    kids.push(el('div', 'plain', el('header', '', el('time', '', sec(at)), el('b', '', `${nice(e.path)}에 씀`)), strip(r.after, r.verdict === 'Changed' ? 'x' : 'o'), readable(r.after) && el('p', '', `“${readable(r.after)}…”`)));
  }
  kids.push(el('p', 'note', `쓰인 ${r.len.toLocaleString()}바이트가 어디서 왔는지 실행을 거꾸로 따라갔어요. ${r.skipped ? `시간을 ${r.walked + r.skipped}토막으로 나눠 ${r.walked}토막을 다시 살펴봤고, 이 내용과 상관없는 ${r.skipped}토막은 건너뛰었어요.` : ''}`));
  const rest = touched().filter((x) => x.t !== t), more = rest.filter((x) => here.reports.has(x.e.i) && verdict(here.reports.get(x.e.i)!).bad);
  if (v.bad && more.length && rest.every((x) => here.reports.has(x.e.i))) {
    const same = more.filter((x) => here.reports.get(x.e.i)!.mix?.func === r.mix?.func).length;
    kids.push(el('p', 'same', same === more.length ? `나머지 ${more.length}개 파일도 모두 같은 함수가 망쳤어요.` : `나머지 ${more.length}개 가운데 ${same}개도 같은 함수가 망쳤어요.`));
  }
  $('panel').replaceChildren(...kids.filter((k): k is Node => !!k));
  $('panel').scrollTop = 0;
}

// ---- 그때 막았다면 ----

/** 두 세상을 오가는 단추. 갈라진 세상이 있을 때만 보인다. */
function sides() {
  document.body.dataset.world = here.fork === null ? 'real' : 'saved';
  $('worlds').hidden = !there;
  $('worlds').querySelectorAll('button').forEach((b, i) => b.setAttribute('aria-pressed', String(!i === (here.fork === null))));
}
function cross() {
  if (!there) return;
  stopAll();
  core!.swap();
  [here, there] = [there, here];
  now = Math.min(now, here.front);
  stale();
  sides();
}
/** 끝까지 처음 그대로인 파일. 이름과 내용을 모두 견준다. */
function intact(): Set<number> {
  core!.seek(st!.frontier);
  const files = core!.state().files;
  return new Set(tiles.filter((t) => {
    const f = files.find((f) => f.id === t.id);
    if (!f || f.path !== t.item.path || f.size !== t.item.data.length) return false;
    const b = core!.file(f.path);
    return t.item.data.every((v, i) => v === b[i]);
  }).map((t) => t.id));
}
/** ms부터 원래 파일을 지키게 하고 같은 프로그램을 다시 돌린다. */
function block(ms: number) {
  if (here.fork !== null) cross(); // 언제나 원래 세상에서 갈라져 나온다
  stopAll();
  here.safe ??= intact();
  const real = here;
  core!.branch(ms >= here.front ? st!.frontier : here.clock.toN(ms));
  there = real;
  here = { ...world(), fork: ms };
  view = 'what'; focus = null;
  take();
  now = here.front;
  stale();
  sides();
  document.body.dataset.state = 'busy';
  $('panel').replaceChildren(el('h2', 'ok', '막고 다시 돌리는 중이에요'), el('p', 'lead', `${sec(ms)}부터 원래 있던 사진과 문서를 아무도 못 바꾸게 하고, 같은 프로그램을 똑같이 켰어요.`));
  // 너무 빨라서 못 보고 지나가지 않게 1초쯤에 걸쳐 보여 준다.
  const pace = Math.max(1, (real.front - ms) / 60), limit = real.front + 3000;
  let goal = now;
  const step = () => {
    goal += pace;
    const until = performance.now() + 24;
    let more = true;
    while (more && here.front < goal && performance.now() < until) {
      more = core!.follow(200_000);
      take();
    }
    now = here.front;
    show();
    if (more && here.front < limit) { last = requestAnimationFrame(step); return; }
    document.body.dataset.state = 'on';
    rested = performance.now();
    here.safe = intact();
    show();
    compare();
  };
  last = requestAnimationFrame(step);
}
function compare() {
  if (here.fork === null || !there) return;
  view = 'what'; focus = null;
  const real = there, ms = here.fork, a = real.safe!.size, b = here.safe!.size, saved = b - a, tried = here.events.filter((e) => e.kind === '막음');
  const side = (name: string, w: World, n: number) => el('div', 'side', el('header', '', el('b', '', name), el('span', '', `${tiles.length}개 중 ${n}개가 그대로`)),
    el('div', 'cells', ...tiles.map((t) => {
      const c = el('i', w.safe!.has(t.id) ? '' : 'lost', t.item.photo ? thumb(t.item) : el('i', 'page'));
      c.title = t.item.label + (w.safe!.has(t.id) ? ' 그대로' : ' 망가짐');
      return c;
    })));
  $('panel').replaceChildren(
    button('← 전체 기록', 'link', () => { log(); show(); }),
    el('h2', saved > 0 ? 'ok' : '', saved > 0 ? `${saved}개를 지켰어요` : a === tiles.length ? '막지 않아도 멀쩡했어요' : '이때는 이미 늦었어요'),
    el('p', 'lead', `${sec(ms)}부터 원래 있던 사진과 문서를 못 바꾸게 막고, 같은 프로그램을 똑같이 다시 돌린 결과예요.`),
    side('원래 일어난 일', real, a), side('그때 막았다면', here, b),
    el('p', '', tried.length ? `막은 뒤에도 프로그램은 파일을 ${tried.length}번 더 건드리려 했어요.` : '막은 뒤로 파일을 건드리려 한 적은 없어요.'),
    el('div', 'jumps', button('막은 순간으로', 'jump', () => glide(ms)), button('맨 끝으로', 'jump', () => glide(here.front))),
    el('p', 'note', '시간 막대를 다른 때로 옮기고 “여기서부터 막아 보기”를 누르면 그때부터 막았을 때를 볼 수 있어요. 처음부터 있던 파일만 지켜서, 설정을 바꾸거나 새 파일을 만드는 일은 그대로 일어나요.'),
  );
  $('panel').scrollTop = 0;
  show();
}

// ---- 아래: 시간 막대 ----

const COLORS: Record<string, string> = { '쓰기': '#e5432d', '난수': '#d99a1c', '시계': '#d99a1c', '레지스트리': '#7b5ea7', '배경화면': '#7b5ea7', '알림창': '#7b5ea7', '이름 바꾸기': '#a34a3a', '창': '#3c5fa8', '막음': '#1f7a80', '읽기': '#1f7a80' };
const PINS: Record<string, string> = { '난수': '열쇠 재료', '시계': '시계 확인', '레지스트리': '설정 변경', '배경화면': '배경화면', '창': '창이 뜸' };
let filmKey = '';
const span = () => (here.ending && !playing ? here.front : Math.max(here.front * 1.04, 9000)) || 9000;

function draw() {
  const all = span(), pos = (ms: number) => `${(Math.min(ms, all) / all) * 100}%`;
  $('head').style.left = pos(now);
  $('track').style.setProperty('--done', pos(here.front));
  $('track').setAttribute('aria-valuenow', String(Math.round((now / all) * 100)));
  $('track').setAttribute('aria-valuetext', hhmmss(now));
  $('time').textContent = hhmmss(now);
  $('count').textContent = st ? `명령 ${Math.min(here.clock.toN(now), st.frontier).toLocaleString()}번째` : '아직 시작하지 않았어요';
  $('play').className = playing ? 'pause' : now >= here.front && here.ending ? 'replay' : '';
  $('play').setAttribute('aria-label', playing ? '멈춤' : '재생');
  ($('play') as HTMLButtonElement).disabled = !core;
  $('fast').hidden = !core || !!here.ending || resting();
  $('guard').hidden = !core || playing || here.fork !== null || now >= here.front - 1 || !here.events.some((e) => e.kind === '쓰기' || e.kind === '지우기');
  const k = `${here.events.length}:${Math.round(all)}:${$('track').clientWidth}:${focus?.id}:${here.fork}`;
  if (k === filmKey) return;
  filmKey = k;
  // 파일마다 쓰인 구간을 사진 조각으로 놓는다.
  const film: HTMLElement[] = [];
  for (const t of tiles) {
    const w = here.events.filter((e) => e.kind === '쓰기' && e.file === t.id);
    if (!w.length) continue;
    const a = here.clock.toMs(w[0].n), b = here.clock.toMs(w[w.length - 1].n);
    const f = button('', 'clip' + (focus?.id === t.id ? ' sel' : ''), () => inspect(t.id));
    f.style.left = pos(a); f.style.width = `max(6px, ${((b - a) / all) * 100}%)`;
    f.setAttribute('aria-label', t.item.label);
    f.append(t.item.photo ? thumb(t.item) : el('i', 'page'));
    film.push(f);
  }
  $('film').replaceChildren(...film);
  const marks = here.rows.filter((r) => r.kind in PINS).filter((r, i, l) => l.findIndex((x) => x.kind === r.kind) === i)
    // 막은 자리의 이름표와 겹치면 감춘다.
    .filter((r) => here.fork === null || Math.abs(((r.ms - here.fork) / all) * $('track').clientWidth) > 100);
  const pins: { ms: number; kinds: string[] }[] = [];
  for (const m of marks) {
    const p = pins[pins.length - 1];
    if (p && ((m.ms - p.ms) / all) * $('track').clientWidth < 90) p.kinds.push(m.kind);
    else pins.push({ ms: m.ms, kinds: [m.kind] });
  }
  const cut = here.fork === null ? null : el('div', 'cut', el('span', here.fork > all * 0.85 ? 'flip' : '', '여기부터 막음'));
  if (cut) cut.style.left = pos(here.fork!);
  $('pins').replaceChildren(...(cut ? [cut] : []), ...pins.map((m) => {
    const p = button(m.kinds.map((k) => PINS[k]).join(', '), 'pin' + (m.ms > all * 0.85 ? ' flip' : ''), () => glide(m.ms + 0.01));
    p.style.left = pos(m.ms);
    p.style.setProperty('--c', COLORS[m.kinds[0]]);
    return p;
  }));
  const c = $<HTMLCanvasElement>('ticks'), d = devicePixelRatio, cw = c.clientWidth, ch = c.clientHeight;
  c.width = cw * d; c.height = ch * d;
  const g = c.getContext('2d')!;
  g.scale(d, d);
  for (const e of here.events) {
    g.fillStyle = COLORS[e.kind] ?? '#b9ae9d';
    g.globalAlpha = e.kind === '읽기' || e.kind === '쓰기' ? 0.5 : 1;
    const y = e.kind === '읽기' ? ch / 2 : 0;
    g.fillRect((here.clock.toMs(e.n) / all) * cw, y, 1, ch / 2);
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
  if (here.ending && now >= here.front) now = 0;
  speed = brisk ? 1 : SPEED;
  playing = true;
  loop();
});
$('fast').addEventListener('click', () => { if (!core) return; stopAll(); speed = FAST; now = here.front; playing = true; loop(); });
$('again').addEventListener('click', pick);
/** 알림창의 단추를 누른다. */
function reply(id: number) {
  if (!core || here.ending?.kind !== 'wait') return;
  core.answer(id);
  here.ending = null;
  now = here.front;
  playing = true;
  loop();
}
$('worlds').querySelectorAll('button').forEach((b, i) => b.addEventListener('click', () => {
  if (!i === (here.fork === null)) return;
  cross();
  if (here.fork === null) log(); else compare();
  show();
}));
$('guard').addEventListener('click', () => block(now));
addEventListener('resize', () => { guest.resize(); if (core) show(); filmKey = ''; draw(); });
addEventListener('dragover', (e) => { e.preventDefault(); document.body.classList.add('over'); });
addEventListener('dragleave', (e) => { if (!e.relatedTarget) document.body.classList.remove('over'); });
addEventListener('drop', (e) => {
  e.preventDefault();
  document.body.classList.remove('over');
  const f = e.dataTransfer?.files[0];
  if (f) own(f);
});

belongings().then((i) => { items = i; pick(); });
