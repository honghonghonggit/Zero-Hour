import 'pretendard/dist/web/variable/pretendardvariable-dynamic-subset.css';
import '@fontsource/jetbrains-mono/400.css';
import '@fontsource/jetbrains-mono/700.css';
import './style.css';
import { Core, get, type End, type Ev, type Proc, type Report, type State, type Twin } from './core';
import { Clock, hhmmss, sec } from './clock';
import { base, belongings, drawBmp, H, HOME, type Item, MARK, nice, W } from './files';
import { ask, BUTTONS, josa, key, KINDS, op, verdict, weight } from './words';
import { asks, type Ask, because, FACES, GROUPS, HUMAN, LAB, TWIN } from './asked';
import { Windows } from './windows';
import { button, el, type Kid } from './dom';
import { explain, procName, tree } from './procs';
import { count as tally, drops, leaked, load, port, saying, sends, told } from './sent';
import { keep, print } from './report';

const $ = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T;

const SAMPLES = [
  { file: 'window.exe', name: '사진 정리 도우미.exe', text: '창이 떠요. 단추는 직접 눌러 보세요', brisk: true },
  { file: 'album.exe', name: '추억 앨범.exe', text: 'C#으로 만든 창이에요. 사진을 앨범으로 묶어 준대요', brisk: true },
  { file: 'quote.xlsm', name: '견적서.xlsm', text: '속에 매크로를 숨긴 엑셀 파일', brisk: true },
  { file: 'parcel.js', name: '택배 배송 조회.js', text: '메일에 붙어 온 것처럼 꾸민 스크립트 파일', brisk: true },
  { file: 'locker.exe', name: '사진 자동 정리.exe', text: '켜기만 하면 사진을 정리해 준다는 프로그램' },
  { file: 'clock.exe', name: '사진 자동 정리 2.exe', text: '위와 닮았지만 속이 조금 다른 프로그램' },
  { file: 'backup.exe', name: '사진 백업.exe', text: '사진과 문서를 다른 폴더에 복사해 준다는 프로그램' },
  { file: 'fortune.exe', name: '오늘의 운세.exe', text: '운세만 보여 준다는데, 정말 그게 다일까요?' },
  { file: 'courier.exe', name: '오늘의 날씨.exe', text: '날씨를 알려 준다는 프로그램' },
  { file: 'relay.exe', name: '사진 영상 만들기.exe', text: '다른 프로그램을 여럿 켜서 일을 시켜요' },
  { file: 'winlock.exe', name: '문서 정리 도우미.exe', text: '윈도우에 든 암호 기능을 쓰는 프로그램' },
  { file: 'packed.exe', name: '사진 용량 줄이기.exe', text: '속을 압축해 둔 프로그램. 켜지면 스스로 풀려요' },
];
const SPEED = 0.5, FAST = 8;
/** 이만큼(ms) 아무 일도 없으면 할 일을 마친 것으로 보고 정리해 준다. */
const QUIET = 2500;

/** 파일 하나와 그것을 보여 주는 화면 조각. 이름이 바뀌어도 번호(id)로 같은 파일임을 안다. */
type Tile = { item: Item; id: number; ver: number; box: HTMLElement; name: HTMLElement; canvas: HTMLCanvasElement | null; body: HTMLElement | null };
/** 이어진 읽기와 쓰기를 한 줄로 묶은 일지 */
type Row = { proc: number; ms: number; last: number; file: number; kind: string; path: string; detail: string; count: number; wrote: number; first: number; box: HTMLElement | null };

let items: Item[] = [];
let core: Core | null = null;
let tiles: Tile[] = [];
let st: State | null = null;
/** 가짜 PC가 살아온 한 갈래의 시간. "그때 막았다면"을 하면 하나가 더 생긴다. */
type World = {
  clock: Clock; rows: Row[];
  crew: Proc[]; // 지금까지 켜진 프로그램
  events: Ev[]; // 잠든 것은 뺀 일지
  count: number; // 잠든 것까지 합친 수
  reports: Map<number, Report>;
  ending: End | null; // 맨 앞(가장 나중) 시점에서 멈춘 까닭
  idle: number | null; // 할 일이 없어서 이 시각(ms)까지 기다리는 중
  front: number; // 여기까지 지났다(ms)
  ran: number; // 그중 본체가 아는 시각. 기다리는 동안은 front만 앞서간다
  seen: number; // 마지막으로 일지에 무언가 적힌 때
  fork: number | null; // 갈라져 나온 시각
  face: number; // 다르게 답한 것들(asked.ts의 FACES). 0이면 평소대로
  given: Set<number>; // 답을 바꾸느라 우리가 놓아둔 파일. 프로그램이 만든 것으로 보이면 안 된다
  safe: Set<number> | null; // 끝까지 멀쩡했던 파일
};
const world = (): World => ({ clock: new Clock(), crew: [], events: [], count: 0, rows: [], reports: new Map(), ending: null, idle: null, front: 0, ran: 0, seen: 0, fork: null, face: 0, given: new Set(), safe: null });
let twin: { t: Twin; count: number } | null = null; // 답을 바꿔 다시 돌려 본 결과와 그때까지의 기록 수
let here = world();
let there: World | null = null; // 다른 쪽 세상
let now = 0; // 지금 보고 있는 시각(ms)
let playing = false, speed = SPEED, last = 0, gliding = 0;
let brisk = false; // 창을 쓰는 프로그램처럼 할 일이 있을 때는 힘껏, 없을 때는 제 속도로 돌린다
let rested = 0; // 멈춰 선 진짜 시각
let exeName = '', exeData = new Uint8Array();
let view: 'pick' | 'log' | 'case' | 'what' | 'net' | 'tree' | 'ask' | 'twin' = 'pick';
const guest = new Windows($('guest'), touch);
let focus: { id: number; bad: boolean } | null = null;

// ---- 고르기 ----

function pick() {
  stopAll();
  core = null; st = null; view = 'pick'; here = world(); there = twin = null; now = 0; focus = null;
  document.body.dataset.state = 'pick';
  guest.clear();
  sides();
  $('again').hidden = true;
  $('exe').hidden = $('dialog').hidden = true;
  desk();
  const drop = el('label', 'drop', el('b', '', '내 파일 넣어 보기'), el('span', '', 'exe, 스크립트(js), 엑셀 파일(xlsx, xlsm, xls) 가운데 하나를 끌어다 놓거나 눌러서 고르세요. exe는 32비트와 64비트 모두 돼요. 파일은 어디로도 보내지 않고 이 브라우저 안에서만 돌아가요.'));
  const input = el('input');
  input.type = 'file'; input.accept = '.exe,.js,.xlsx,.xlsm,.xls';
  input.addEventListener('change', () => input.files?.[0] && own(input.files[0]));
  drop.append(input);
  $('panel').replaceChildren(
    el('h2', '', '어떤 프로그램을 켜 볼까요?'),
    el('p', 'lead', '화면 속 PC는 진짜가 아닌 연습용이에요. 무엇을 켜도 내 컴퓨터에는 아무 일도 없어요.'),
    el('div', 'cards', ...SAMPLES.map((s) => {
      const b = button('', 'card', async () => start(new Uint8Array(await (await get('samples/' + s.file)).arrayBuffer()), s.name, s.brisk));
      b.append(el('i', /\.js$/.test(s.file) ? 'exe js' : /\.xl/.test(s.file) ? 'exe xl' : 'exe'), el('b', '', s.name), el('span', '', s.text));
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
  here = world(); there = twin = null; now = 0; focus = null; brisk = quick; speed = brisk ? 1 : SPEED;
  const c = await Core.open();
  const r = c.boot(exe, `${HOME}Desktop\\${name}`, [...items.map((i): [string, Uint8Array] => [i.path, i.data]), MARK], guest.fit());
  exeName = name; exeData = exe as Uint8Array<ArrayBuffer>;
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
  $('exe').querySelector('span')!.textContent = name + (r.long ? ' (64비트)' : '');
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
  // 사건의 주인 이름을 적으려면 켜진 프로그램부터 알아야 한다. 되감아도 줄지 않게 맨 앞의 것을 간직한다.
  st = core!.state();
  here.crew = st.procs;
  for (const e of core!.events(here.count)) {
    here.count++;
    here.clock.add(e);
    if (e.kind === '잠') continue;
    here.events.push(e);
    note(e);
    if (e.kind !== '시계') here.seen = here.clock.toMs(e.n);
  }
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
  const fresh = st.files.filter((f) => !known.has(f.id) && !here.given.has(f.id) && f.path !== MARK[0] && !f.path.startsWith('C:\\Windows\\') && !f.path.startsWith('C:\\Program Files\\Microsoft Office\\') && !f.path.endsWith('\\' + exeName));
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
  const d = $('dialog'), w = atEnd ? st.dialog : null;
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
  if (e.kind === '없는 기능' || e.kind === '못함' || (e.kind === '받음' && !e.len)) return; // 가짜 윈도우의 사정이지 프로그램이 한 일이 아니다
  const io = ['읽기', '쓰기', '시계'].includes(e.kind);
  // 복사처럼 두 파일을 번갈아 다루는 때도 묶이게 바로 앞 두 줄까지 본다.
  const r = io ? here.rows.slice(-2).find((r) => r.file === e.file && r.proc === e.proc && r.count && (r.kind === '시계') === (e.kind === '시계')) : undefined;
  if (r) {
    r.count++; r.last = e.ms;
    if (e.kind === '쓰기') { r.wrote++; r.kind = r.kind === '읽기' ? '고쳐 쓰기' : r.kind; }
    if (view === 'log' && r.box) paint(r);
    return;
  }
  if (e.kind === '흔한 확인') return; // 목록에는 있지만(wary) 한 일의 기록에 늘어놓으면 멀쩡한 프로그램이 수상해 보인다
  const n: Row = { proc: e.proc, ms: here.clock.toMs(e.n), last: e.ms, file: e.file, kind: e.kind, path: e.path, detail: e.detail, count: +io, wrote: +(e.kind === '쓰기'), first: e.i, box: null };
  here.rows.push(n);
  if (view === 'log') append(n);
}
function paint(r: Row) {
  const times = r.wrote || r.count, many = times > 1 ? `${times}번` : '';
  const what = r.kind === '암호' ? `윈도우의 암호 기능으로 ${r.detail === '풀기' ? '풀었어요' : '잠갔어요'}` : r.kind === '보냄' ? `${r.detail}${/바이트/.test(r.detail) ? '를' : ''} 보냈어요`.replace(')를', ')') : r.kind === '인터넷' ? r.detail : r.kind === '고쳐 쓰기' ? '읽고 그 위에 덮어썼어요' : r.kind === '막음' ? r.detail.replace(/막음$/, '막았어요') : KINDS[r.kind] ?? r.kind;
  const who = r.kind === '확인' ? r.detail.split('|')[0] : r.kind === '풀림' ? (r.path ? base(r.path) : '메모리에 만든 코드') : r.kind === '알림창' || r.kind === '창' ? r.path || '제목 없는 창' : NET.includes(r.kind) || r.kind === '암호' || r.kind === '열쇠' ? r.path : r.kind === '예외' ? '프로그램 안의 오류' : r.kind === '시계' ? '컴퓨터 시계' : r.kind === '뒤지기' ? base(r.path.replace(/\\[^\\]*$/, '')) + ' 폴더' : r.path ? nice(r.path) : r.kind === '난수' ? '난수 ' + r.detail : r.detail;
  r.box!.className = 'row ' + (r.kind === '고쳐 쓰기' ? 'hot' : ['난수', '시계', '열쇠', '암호'].includes(r.kind) ? 'born' : r.kind === '보냄' ? 'out' : r.kind === '풀림' ? 'open' : ['켜기', '끼어들기', '끄기'].includes(r.kind) ? 'run' : ['레지스트리', '배경화면', '지우기', '이름 바꾸기'].includes(r.kind) ? 'warm' : r.kind === '막음' ? 'safe' : '');
  r.box!.replaceChildren(el('time', '', sec(r.ms)), el('b', '', who, here.crew.length > 1 && el('i', '', procName(here.crew, r.proc))), el('span', '', what, many && el('em', '', many)));
}
const NET = ['인터넷', '연결', '보냄', '받음', '문 열기', '주소 찾기'];
function append(r: Row) {
  const list = document.querySelector('#panel .log');
  if (!list) return;
  r.box = button('', 'row', () => (r.kind === '풀림' && !playing ? unwrap(here.events.find((e) => e.i === r.first)!) : glide(r.ms + 0.01)));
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
  const k = [here.fork, busy, end?.kind, here.rows.length, here.reports.size, !!there, twin?.count].join();
  if (k === headKey && s.childElementCount && !again) return;
  headKey = k;
  if (busy) {
    s.replaceChildren(el('h2', '', '지금 하고 있는 일'), el('p', 'lead', `${josa(exeName.replace(/\.(exe|js)$/i, ''), '이', '가')} 윈도우에 부탁한 일을 모두 적고 있어요.`));
    return;
  }
  // 조사는 하나에 1초 가까이 걸릴 수 있어서 화면을 그리는 틈틈이 하나씩 한다.
  const all = touched(), out = sends(here.events), todo = [...all.map(({ e }) => e), ...out], left = todo.find((e) => !here.reports.has(e.i));
  if (left) {
    const c = core, w = here;
    setTimeout(() => {
      if (core !== c || here !== w || view !== 'log') return;
      report(left.i);
      head(true);
    }, 30);
  }
  const hurt = all.filter(({ e }) => here.reports.has(e.i) && verdict(here.reports.get(e.i)!).bad);
  const net = drops(here.events, here.reports), gone = leaked(net);
  const kids: Kid[] = [], lost = tiles.filter((t) => !st!.files.some((f) => f.id === t.id));
  if (end.kind === 'missing') kids.push(el('h2', '', '여기까지만 켤 수 있어요'), el('p', 'lead', `${end.text}. 가짜 윈도우에 아직 없는 기능이라 멈췄어요. 여기까지의 시간은 되감아 볼 수 있어요.`));
  else if (end.kind === 'crash') kids.push(el('h2', '', '프로그램이 스스로 고장 났어요'), el('p', 'lead', end.text));
  if (left && end.kind !== 'missing' && end.kind !== 'crash') {
    kids.push(el('h2', 'bad', all.length ? `파일 ${all.length}개의 내용이 바뀌었어요` : '밖으로 무언가를 보냈어요'), el('p', 'lead', `누가 무엇을 했는지 하나씩 살펴보는 중이에요 (${todo.filter((e) => here.reports.has(e.i)).length}/${todo.length})`));
  } else if (hurt.length) {
    const p = hurt.filter((h) => h.t.item.photo).length, d = hurt.length - p;
    kids.push(el('h2', 'bad', `${josa([p && `사진 ${p}장`, d && `문서 ${d}개`].filter(Boolean).join('과 '), '이', '가')} 망가졌어요`),
      el('p', 'lead', '시간을 되감아 누가, 언제, 무엇으로 망쳤는지 찾아볼게요. 가짜 PC에서 망가진 파일을 눌러도 돼요.'),
      button('되감아서 범인 찾기', 'main', () => inspect(hurt.reduce((a, b) => (a.e.n < b.e.n ? a : b)).t.id)));
  } else if (gone.length) {
    kids.push(el('h2', 'bad', `${tally(gone)}의 내용이 밖으로 나갔어요`), el('p', 'lead', '파일은 멀쩡해 보이지만, 그 내용을 몰래 어딘가로 보냈어요. 가짜 인터넷이라 진짜로 나간 것은 없어요.'), button('어디로 무엇을 보냈는지 보기', 'main', outside));
  } else if (lost.length) {
    kids.push(el('h2', 'bad', `원래 있던 파일 ${lost.length}개가 지워졌어요`), el('p', 'lead', '내용을 바꾸지는 않고 통째로 없앴어요. 시간 막대를 앞으로 끌면 지워지기 전으로 돌아가요.'));
  } else if (all.length && altered()) {
    const n = altered();
    kids.push(el('h2', 'bad', `원래 있던 파일 ${n}개의 내용이 바뀌었어요`), el('p', 'lead', '열쇠로 잠근 흔적은 찾지 못했어요. 일부러 망가뜨린 것인지 고쳐 쓴 것인지는 단정하지 않아요. 파일을 누르면 무엇이 쓰였는지 보여 드려요.'),
      button('처음 바뀐 순간 보기', 'main', () => inspect(all.reduce((a, b) => (a.e.n < b.e.n ? a : b)).t.id)));
  } else if (end.kind === 'idle' && !here.events.some((e) => e.kind === '쓰기')) {
    kids.push(el('h2', '', '창이 떴어요'), el('p', 'lead', '가짜 PC 속의 창을 직접 눌러 보고 글자도 쳐 보세요. 그동안 무슨 일을 하는지 모두 적어 둘게요.'));
  } else if (['exit', 'wait', 'idle'].includes(end.kind)) {
    const made = here.events.some((e) => e.kind === '쓰기');
    kids.push(el('h2', 'ok', '망가진 파일이 없어요'), el('p', 'lead', made ? '파일을 쓰기는 했지만 원래 있던 사진과 문서는 그대로예요. 새로 생긴 파일을 누르면 어디서 온 내용인지 알려 드려요.' : here.events.length ? '원래 있던 사진과 문서는 그대로예요.' : '파일이나 설정을 건드린 적이 한 번도 없어요.'));
  }
  const sly = asks(here.events).filter((a) => !a.common);
  if (!left) {
    const real = here.fork === null && ['exit', 'wait', 'idle'].includes(end.kind), old = twin?.count === here.count;
    const doubt = real && !old && sly.length && !hurt.length && !gone.length && !lost.length && !altered();
    if (doubt) kids.push(el('p', 'note', '다만 이 프로그램은 누가 들여다보고 있는지 확인했어요. 그 답을 보고 얌전한 척했을 수도 있어요.'), button('답을 바꿔 다시 켜 보기', 'main', disguise));
    const more = el('div', 'more');
    if (net.length && !(gone.length && !hurt.length)) more.append(button('', '', outside));
    if (more.lastElementChild) more.lastElementChild.append(el('b', gone.length ? 'bad' : '', gone.length ? `${tally(gone)}의 내용도 밖으로 나갔어요` : '인터넷에 말을 걸었어요'), el('span', '', gone.length ? '어디로 무엇을 보냈는지 보기' : '파일 내용을 보낸 적은 없어요. 무슨 말을 했는지 보기'));
    if (here.crew.length > 1) {
      const b = button('', '', family);
      b.append(el('b', '', `프로그램 ${here.crew.length}개가 이어서 켜졌어요`), el('span', '', '누가 누구를 켰고 무엇을 시켰는지 보기'));
      more.append(b);
    }
    const open = here.events.find((e) => e.kind === '풀림');
    if (open) {
      const b = button('', '', () => unwrap(open));
      b.append(el('b', '', open.path ? '압축해 둔 코드를 풀고 시작했어요' : '메모리에 코드를 만들어 실행했어요'), el('span', '', open.path ? '풀리는 순간에 무엇이 드러났는지 보기' : '무슨 코드인지 보기'));
      more.prepend(b);
    }
    if (sly.length) {
      const b = button('', '', wary);
      b.append(el('b', 'bad', `분석 중인지 ${sly.length}가지로 확인했어요`), el('span', '', `${[...new Set(sly.map((a) => a.group))].join(', ')}. 무엇을 물었는지 보기`));
      more.append(b);
    }
    if (real && !doubt) {
      const b = button('', '', disguise);
      b.append(el('b', '', old ? '답을 바꿔 다시 켠 결과' : '얌전한 척하는지 시험해 보기'), el('span', '', old ? TWIN[twin!.t.verdict][0] : '사람이 쓰는 PC, 분석하는 PC처럼 답을 바꿔 다시 켜 봐요'));
      more.append(b);
    }
    if (more.childElementCount) kids.push(more);
    const lack = lacks(here.events);
    if (lack.length) kids.push(el('p', 'note', `가짜 윈도우에 아직 없는 기능 ${lack.length}가지(${lack.slice(0, 3).join(', ')}${lack.length > 3 ? ' 등' : ''})는 실패했다고 답했어요. 진짜 PC에서는 다르게 움직였을 수도 있어요.`));
    if (here.fork === null && here.events.length) kids.push(el('div', 'jumps', button('분석 보고서 저장', 'jump', () => keep(facts())), button('인쇄', 'jump', () => print(facts()))));
  }
  if (here.fork !== null && there) kids.push(button('원래 일어난 일과 비교하기', 'link', versus));
  s.replaceChildren(...kids.filter((k): k is Node => !!k));
}
/** 가짜 윈도우가 못 해서 실패라고 답한 함수들의 이름 */
export const lacks = (v: Ev[]) => [...new Set(v.filter((e) => e.kind === '못함').map((e) => e.path.split('의 ').pop()!))];
/** 보고서에 실을 것. 화면이 아는 것만 넘기고, 말을 다듬는 일은 report.ts가 한다. */
function facts() {
  const at = (n: number) => here.clock.toMs(n);
  core!.seek(st!.frontier);
  const last = core!.state();
  const now = new Map(tiles.map((t) => { const f = last.files.find((f) => f.id === t.id); return [t.id, f ? core!.file(f.path) : null] as const; }));
  const f = { name: exeName, exe: exeData, end: here.ending ?? { kind: 'idle' as const, until: null }, ms: here.front, at, items: tiles.map((t) => ({ item: t.item, after: now.get(t.id) ?? null, hit: touched().find((x) => x.t === t)?.e ?? null })),
    events: here.events, rows: here.rows, reports: here.reports, state: last, wrapped, lacks: lacks(here.events), twin: twin?.count === here.count ? twin.t : null,
    open: here.events.filter((e) => e.kind === '풀림').slice(0, 5).flatMap((e) => { const u = core!.unpacked(e.i); return u ? [{ e, u }] : []; }) };
  show();
  return f;
}
export type Facts = ReturnType<typeof facts>;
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
  // 파일을 비우고 나서 쓰는 프로그램은 비운 때부터 망가진 것이다
  const cut = here.events.filter((x) => x.kind === '비우기' && x.file === id && x.i < e.i).pop();
  const at = here.clock.toMs((cut ?? e).n);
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
/** 같은 파일에 뒤이어 쓴 것 가운데, 열쇠를 공개 열쇠로 다시 잠가 붙인 것이 있는가 */
function wrapped(e: Ev) {
  const x = here.events.find((x) => x.kind === '쓰기' && x.file === e.file && x.i > e.i && x.len <= 1024);
  const c = x && report(x.i).cipher;
  return c?.rsa ? c : null;
}
function story(e: Ev, r: Report, t: Tile | undefined, at: number, mid: number) {
  view = 'case';
  const v = verdict(r), kids: Kid[] = [back(), el('h2', v.bad ? 'bad' : 'ok', v.title), el('p', 'lead', v.text)];
  const keys = r.sources.filter((s) => ['random', 'clock', 'baked', 'net'].includes(s.kind));
  if (r.mix && v.bad) {
    const c = r.cipher, k = (c?.from.filter((s) => s.kind !== 'other' && s.kind !== 'file') ?? keys)[0] ?? keys[0], words = k && key(k), m = r.mix, all = here.crew, wrap = c && wrapped(e);
    kids.push(el('ol', 'chain',
      k && el('li', 'key', el('header', '', el('time', '', sec(here.clock.toMs(k.n))), el('b', '', words!.title)), strip(c?.key || k.value, 'k'), el('p', '', words!.text), k.proc !== m.proc && all[k.proc] && all[m.proc] && el('p', '', `이 열쇠는 ‘${procName(all, k.proc)}’에서 태어나 ‘${procName(all, m.proc)}’에게 건네졌어요. 잠근 쪽은 ‘${procName(all, m.proc)}’이에요.`), jump('열쇠가 태어난 순간으로', here.clock.toMs(k.n))),
      el('li', 'mix', el('header', '', el('time', '', sec(here.clock.toMs(m.n))), el('b', '', c ? `${c.name} 방식으로 잠근 곳` : '열쇠와 내용을 섞은 곳')),
        m.name && el('div', 'name', el('span', '', '범인 함수'), el('b', '', m.name)),
        el('div', 'code' + (m.lines ? ' lines' : ''), ...m.around.slice(...around(m)).map(([a, x]) => el('code', a === m.eip ? 'hit' : '', el('span', '', m.lines ? `${a}` : a.toString(16).padStart(8, '0')), x))),
        el('p', '', `${c ? ask(c.api, !!m.name) : josa(op(m.text), '이에요', '예요')}. ${m.lines ? `스크립트의 ${m.eip}째 줄이고, 함수 이름과 코드는 스크립트에 적힌 그대로예요.` : m.name ? '함수 이름은 실행 파일에 적혀 있던 것이에요.' : `프로그램 속 ${m.func.toString(16).padStart(8, '0')} 번지에서 시작하는 함수 안에 있어요.`}`), jump('섞는 순간으로', here.clock.toMs(m.n))),
      el('li', 'hurt', el('header', '', el('time', '', sec(at)), el('b', '', '원본 위에 덮어쓰기')),
        el('div', 'pair', el('span', '', '원래'), strip(r.before, 'o'), el('span', '', '바뀐 뒤'), strip(r.after, 'x')),
        el('p', '', readable(r.before) ? `“${readable(r.before)}…”로 시작하던 글이 알아볼 수 없는 값이 됐어요.` : '칸 하나가 1바이트예요. 열쇠와 섞여서 원래 값을 알아볼 수 없어요.'),
        el('div', 'jumps', jump('망가지기 직전', at - 0.02), jump('망가지는 중', mid))),
      wrap && el('li', 'key', el('header', '', el('time', '', sec(here.clock.toMs(wrap.n))), el('b', '', '열쇠까지 한 번 더 잠금')), el('p', '', `쓴 열쇠를 ${wrap.name} 공개 열쇠로 다시 잠가서 파일 뒤에 붙였어요. 원래는 짝이 되는 개인 열쇠를 가진 사람만 열쇠를 되찾을 수 있어요. 여기서는 되감아서 잠그기 전의 열쇠를 꺼냈어요.`))));
    if (here.fork === null) kids.push(button('바로 이 순간에 막았다면?', 'main calm', () => block(at)));
  } else {
    // 재료가 된 파일이 여럿이면 파일마다 한 줄씩
    const all = r.sources.filter((s, i, v) => s.kind === 'file' && v.findIndex((x) => x.kind === 'file' && x.path === s.path) === i);
    for (const from of all.slice(0, 4)) kids.push(el('div', 'plain', el('header', '', el('time', '', sec(here.clock.toMs(from.n))), el('b', '', `${nice(from.path)}에서 읽음`)), strip(from.value || r.after, 'o')));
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

// ---- 압축이 풀린 순간 ----

/** 메모리를 칸으로 나누어 얼마나 차 있는지. 진한 칸일수록 가득하다. */
function filled(map: string, was?: string) {
  const s = el('div', 'fill');
  [...map].forEach((c, i) => {
    const x = el('i', was && +c > +was[i] + 1 ? 'new' : '');
    x.style.setProperty('--v', String(+c / 9));
    s.append(x);
  });
  return s;
}
const code = (v: [number, string][]) => el('div', 'code', ...v.map(([a, x], i) => el('code', i ? '' : 'hit', el('span', '', hex8(a)), x)));
const hex8 = (n: number) => n.toString(16).padStart(8, '0');
const chips = (v: string[], most: number) => el('div', 'chips', ...v.slice(0, most).map((t) => el('span', '', t.length > 60 ? t.slice(0, 60) + '…' : t)), v.length > most && el('em', '', `그 밖에 ${v.length - most}개`));
function unwrap(e: Ev) {
  if (!core) return;
  stopAll();
  const u = core.unpacked(e.i);
  if (!u) return;
  view = 'case'; focus = null;
  const at = here.clock.toMs(e.n), empty = !u.before.length || u.before.every(([, t]) => t === 'add byte [eax], al');
  const kids: Kid[] = [
    back(),
    el('h2', '', u.apart ? '메모리에 만든 코드를 실행했어요' : '숨어 있던 진짜 코드가 나온 순간이에요'),
    el('p', 'lead', u.apart ? '파일에는 없던 코드를 메모리에 만들고 그리로 뛰었어요.' : '이 파일은 코드를 압축해 담아 두었어요. 켜지면 작은 풀기 코드가 먼저 돌아서 진짜 코드를 메모리에 펼쳐 놓고 그리로 뛰어요. 용량을 줄이려고도 쓰고, 속을 못 보게 하려고도 써요.'),
    el('ol', 'chain',
      !u.apart && el('li', '', el('header', '', el('time', '', sec(0)), el('b', '', '파일을 막 켰을 때')), filled(u.maps[0]), el('p', '', '칸 하나가 프로그램이 차지한 메모리의 한 토막이에요. 흰 칸은 비어 있어요.')),
      el('li', 'key', el('header', '', el('time', '', sec(at)), el('b', '', u.apart ? '코드가 실행된 순간' : '다 풀린 순간')), filled(u.maps[1], u.maps[0]),
        el('p', '', u.apart ? `새로 얻은 메모리 ${u.fresh.toLocaleString()}바이트 안에 있어요.` : `파일은 ${u.packed.toLocaleString()}바이트인데, 전에 없던 내용이 ${u.fresh.toLocaleString()}바이트 생겼어요.`)),
      el('li', 'mix', el('header', '', el('b', '', '처음 실행된 진짜 코드')), code(u.after),
        !u.apart && el('p', '', empty ? '파일을 켰을 때 이 자리는 비어 있었어요.' : '파일을 켰을 때 이 자리에는 다른 값이 들어 있었어요.'),
        el('div', 'jumps', jump('풀리기 직전', at - 0.02), jump('풀린 순간', at + 0.01)))),
    u.calls.length > 0 && el('h3', '', `드러난 윈도우 함수 ${u.calls.length}개`),
    u.calls.length > 0 && chips(u.calls, 24),
    u.words.length > 0 && el('h3', '', `드러난 글 ${u.words.length}개`),
    u.words.length > 0 && chips([...u.words].sort((a, b) => weight(b) - weight(a)), 14),
    el('p', 'note', '파일을 그냥 열어서는 보이지 않던 것만 추렸어요. 이 이름이 들어 있다고 모두 불렀다는 뜻은 아니에요.'),
  ];
  $('panel').replaceChildren(...kids.filter((k): k is Node => !!k));
  $('panel').scrollTop = 0;
  glide(at + 0.01);
}
// ---- 밖으로 나간 것 ----

const picture = (path: string) => {
  const i = items.find((i) => i.path === path), c = el('i', '', i?.photo ? thumb(i) : el('i', 'page'));
  c.title = nice(path);
  return c;
};
function outside() {
  view = 'net'; focus = null;
  const all = drops(here.events, here.reports), files = leaked(all), known = sends(here.events).length, total = here.events.filter((e) => e.kind === '보냄').length;
  $('panel').replaceChildren(
    button('← 전체 기록', 'link', () => { log(); show(); }),
    el('h2', files.length ? 'bad' : '', files.length ? `${tally(files)}의 내용이 밖으로 나갔어요` : '파일 내용은 나가지 않았어요'),
    el('p', 'lead', '받은 곳은 모두 가짜 PC 속의 가짜 서버예요. 진짜 인터넷으로는 한 글자도 나가지 않았어요.'),
    ...all.map((d) => el('div', 'drop-to', el('header', '', el('i', 'server'), el('b', '', d.to.split(':')[0]), el('span', '', port(d.to))),
      d.files.length ? el('div', 'cells', ...d.files.map(picture)) : null,
      ...told(d).map(({ e, load: l }) => {
        const b = button('', 'said' + (l?.files.length ? ' hot' : ''), () => (here.reports.has(e.i) ? parcel(e) : glide(here.clock.toMs(e.n))));
        b.append(el('time', '', sec(here.clock.toMs(e.n))), el('span', '', saying(e, l)));
        return b;
      }),
      !d.list.length && el('p', '', '잇기만 하고 아무 말도 하지 않았어요.'))),
    total > known ? el('p', 'note', `보낸 것이 ${total}번이라 앞의 ${known}번만 내용을 살펴봤어요.`) : '',
    el('p', 'note', '프로그램이 https처럼 잠가서 보내 달라고 한 것도, 윈도우에 넘기기 직전의 모습으로 보여 드려요. 보낸 것마다 앞의 4,096바이트까지 어디서 왔는지 거슬러 갔어요.'),
  );
  $('panel').scrollTop = 0;
  show();
}
/** 보낸 것 하나의 내력 */
function parcel(e: Ev) {
  stopAll();
  const r = report(e.i), l = load(r), at = here.clock.toMs(e.n), from = r.sources.find((s) => s.kind === 'file' && l.files.includes(s.path));
  const k = r.verdict === 'Locked' || r.verdict === 'Scrambled' ? (r.cipher?.from ?? r.sources).find((s) => ['random', 'clock', 'baked', 'net'].includes(s.kind)) : null;
  $('panel').replaceChildren(
    button('← 밖으로 나간 것', 'link', outside),
    el('h2', l.files.length ? 'bad' : '', l.files.length ? `${josa(l.files.map(nice).join(', '), '을', '를')} 보낸 순간이에요` : '이때 한 말이에요'),
    el('p', 'lead', `${saying(e, l)}.`.replace('요..', '요.')),
    el('ol', 'chain',
      from && el('li', '', el('header', '', el('time', '', sec(here.clock.toMs(from.n))), el('b', '', `${nice(from.path)}에서 읽음`)), strip(from.value, 'o'), readable(from.value) && el('p', '', `“${readable(from.value)}…”`), jump('읽는 순간으로', here.clock.toMs(from.n))),
      k && el('li', 'key', el('header', '', el('time', '', sec(here.clock.toMs(k.n))), el('b', '', key(k).title)), strip(r.cipher?.key || k.value, 'k'), jump('열쇠가 태어난 순간으로', here.clock.toMs(k.n))),
      el('li', l.files.length ? 'hurt' : '', el('header', '', el('time', '', sec(at)), el('b', '', `${e.path.split(':')[0]}에 보냄`)), strip(r.after, l.files.length && r.verdict !== 'Copied' ? 'x' : 'o'), readable(r.after) && el('p', '', `“${readable(r.after)}…”`), el('p', '', `${port(e.path)}으로 ${e.len.toLocaleString()}바이트가 나갔어요.`), jump('보내는 순간으로', at))),
  );
  $('panel').scrollTop = 0;
  glide(at + 0.01);
}

// ---- 이어서 켜진 프로그램 ----

function family() {
  view = 'tree'; focus = null;
  const all = here.crew, warn = all.filter((_, i) => explain(all, i).bad).length;
  $('panel').replaceChildren(
    button('← 전체 기록', 'link', () => { log(); show(); }),
    el('h2', warn ? 'bad' : '', `프로그램 ${all.length}개가 이어서 켜졌어요`),
    el('p', 'lead', warn ? `그 가운데 ${warn}개는 수상한 일을 시키려고 켰어요. 가짜 PC에서는 이런 명령이 시늉만 하고 끝나요.` : '한 프로그램이 다른 프로그램을 켜서 일을 나눠 맡긴 모습이에요.'),
    el('div', 'tree', ...tree(all).map(({ i, deep }) => {
      const p = all[i], x = explain(all, i), mine = here.events.filter((e) => e.proc === i), n = (k: string) => new Set(mine.filter((e) => e.kind === k).map((e) => e.path)).size;
      const did = [n('쓰기') && `파일 ${n('쓰기')}개에 씀`, n('보냄') && `${n('보냄')}곳에 보냄`, n('지우기') && `${n('지우기')}개 지움`].filter(Boolean).join(' · ');
      const b = button('', 'proc' + (x.bad ? ' bad' : ''), () => glide(here.clock.toMs(p.born) + 0.01));
      b.style.setProperty('--deep', String(deep));
      b.append(el('time', '', sec(here.clock.toMs(p.born))), el('b', '', procName(all, i)), ...(x.text ? [el('span', '', x.text)] : []), ...(p.up >= 0 ? [el('code', '', p.cmd)] : []), ...(did ? [el('em', '', did)] : []));
      return b;
    })),
    el('p', 'note', '하나를 누르면 그 프로그램이 켜진 순간으로 가요.'),
  );
  $('panel').scrollTop = 0;
  show();
}

// ---- 분석 중인지 확인한 것 ----

function wary() {
  view = 'ask'; focus = null;
  const all = asks(here.events), sure = all.filter((a) => !a.common), usual = all.filter((a) => a.common);
  const line = (a: Ask) => {
    const b = button('', 'said', () => glide(here.clock.toMs(a.e.n) + 0.01));
    b.append(el('time', '', sec(here.clock.toMs(a.e.n))), el('span', '', el('b', '', a.what), because(a) && el('small', '', because(a))));
    return b;
  };
  $('panel').replaceChildren(
    button('← 전체 기록', 'link', () => { log(); show(); }),
    el('h2', 'bad', `분석 중인지 ${sure.length}가지로 확인했어요`),
    el('p', 'lead', '숨는 프로그램은 누가 들여다보는 것 같으면 얌전한 척해요. 확인했다는 것만으로 나쁜 프로그램이라고 할 수는 없지만, 아무 일도 안 했다면 숨은 것일 수 있어요.'),
    ...GROUPS.filter(([g]) => sure.some((a) => a.group === g)).map(([g, why]) => el('div', 'drop-to ask', el('header', '', el('i', 'eye'), el('b', '', g), el('span', '', why)), ...sure.filter((a) => a.group === g).map(line))),
    usual.length ? el('details', 'usual', el('summary', '', `멀쩡한 프로그램도 흔히 하는 확인 ${usual.length}가지`), ...usual.map(line)) : '',
    el('p', 'note', '한 줄을 누르면 그 순간으로 가요. 프로그램에 든 코드가 스스로 물은 것만 적었어요. 이 가짜 PC가 모르는 방법으로 확인했다면 빠졌을 수 있어요.'),
  );
  $('panel').scrollTop = 0;
  show();
}

// ---- 그때 막았다면 ----

/** 두 세상을 오가는 단추. 갈라진 세상이 있을 때만 보인다. */
function sides() {
  document.body.dataset.world = here.fork === null ? 'real' : here.face ? 'masked' : 'saved';
  $('worlds').hidden = !there;
  $('worlds').lastElementChild!.textContent = here.face || there?.face ? '답을 바꿨다면' : '그때 막았다면';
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
/** 끝에 남아 있지만 내용이 처음과 달라진 원래 파일의 수 */
function altered(): number {
  const n = st!.n;
  here.safe ??= intact();
  core!.seek(n);
  return tiles.filter((t) => !here.safe!.has(t.id) && st!.files.some((f) => f.id === t.id)).length;
}
/** ms부터 원래 파일을 지키게 하고 같은 프로그램을 다시 돌린다. */
function block(ms: number) {
  part(ms, 0, '막고 다시 돌리는 중이에요', `${sec(ms)}부터 원래 있던 사진과 문서를 아무도 못 바꾸게 하고, 같은 프로그램을 똑같이 켰어요.`);
}
/** 원래 세상에서 갈라져 나온 세상을 끝까지 보여 준다. face가 있으면 답을 바꾼 세상, 없으면 ms부터 막은 세상이다. */
function part(ms: number, face: number, title: string, lead: string) {
  if (here.fork !== null) cross(); // 언제나 원래 세상에서 갈라져 나온다
  stopAll();
  here.safe ??= intact();
  const real = here;
  if (face) { core!.mask(face); core!.run(1); } // 답은 첫 명령 앞에서 바뀐다
  else core!.branch(ms >= here.front ? st!.frontier : here.clock.toN(ms));
  there = real;
  here = { ...world(), fork: ms, face };
  view = 'what'; focus = null;
  take();
  if (face) here.given = new Set(st!.files.map((f) => f.id));
  now = here.front;
  stale();
  sides();
  document.body.dataset.state = 'busy';
  $('panel').replaceChildren(el('h2', face ? '' : 'ok', title), el('p', 'lead', lead));
  // 너무 빨라서 못 보고 지나가지 않게 1초쯤에 걸쳐 보여 준다. 답을 바꾼 세상은 얼마나 길지 몰라 걸음을 정해 둔다.
  const pace = Math.max(1, (real.front - ms) / 60, face && 90), limit = face ? Infinity : real.front + 3000;
  let goal = now;
  const step = () => {
    goal = Math.max(goal, face && here.front) + pace;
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
    versus();
  };
  last = requestAnimationFrame(step);
}
const versus = () => (here.face || there?.face ? unmasked() : compare());
/** 끝에 남은 파일을 조각 그림으로. 망가진 것에는 가위표 */
const side = (name: string, w: World, n: number, ...more: Kid[]) => el('div', 'side', el('header', '', el('b', '', name), el('span', '', `${tiles.length}개 중 ${n}개가 그대로`)),
  el('div', 'cells', ...tiles.map((t) => {
    const c = el('i', w.safe!.has(t.id) ? '' : 'lost', t.item.photo ? thumb(t.item) : el('i', 'page'));
    c.title = t.item.label + (w.safe!.has(t.id) ? ' 그대로' : ' 망가짐');
    return c;
  })), ...more);

// ---- 답을 바꿔 다시 켜기 ----

function disguise() {
  if (!core) return;
  if (here.fork !== null) cross();
  stopAll();
  if (twin?.count === here.count) { reveal(); return; }
  view = 'twin'; focus = null;
  document.body.dataset.state = 'busy';
  const c = core, count = here.count, line = el('ol', 'turns'), names = ['평소대로 답하기', '사람이 쓰는 PC처럼 답하기', '분석하는 PC처럼 답하기'];
  let done = 0, was: number | null = null;
  const paint = () => line.replaceChildren(...[...names, ...(done > 2 ? [`무엇을 보고 그랬는지 답을 하나씩 바꿔 보기${done > 3 ? ` (${done - 2}번째)` : ''}`] : [])].map((n, i) => el('li', i < Math.min(done, 3) ? 'done' : i === Math.min(done, 3) ? 'now' : '', n)));
  const leave = () => { c.twinClose(); document.body.dataset.state = 'on'; };
  $('panel').replaceChildren(el('h2', '', '답을 바꿔 다시 켜 보는 중이에요'), el('p', 'lead', '숨는 프로그램은 누가 들여다보는지 먼저 물어봐요. 같은 프로그램을 처음부터 다시 켜고, 물어볼 때 하는 답만 바꿔 볼게요. 창에서 누른 것도 그대로 따라 눌러요.'), line,
    button('그만두기', 'link', () => { leave(); log(); show(); }));
  paint();
  c.twinOpen();
  const step = () => {
    if (core !== c || view !== 'twin') return;
    const until = performance.now() + 24;
    while (performance.now() < until) {
      const r = c.twinStep(200_000);
      if ('verdict' in r) { leave(); twin = { t: r, count }; reveal(); return; }
      if (was !== null && was !== r.bits) { done++; paint(); }
      was = r.bits;
    }
    last = requestAnimationFrame(step);
  };
  last = requestAnimationFrame(step);
}
/** 판정이 나왔다. 숨긴 것이 있으면 그 세상을 눈앞에서 다시 돌려 보여 준다. */
function reveal() {
  const v = twin!.t.verdict;
  if (v === 'Posed') part(0, HUMAN, '사람이 쓰는 PC처럼 답하는 중이에요', '마우스가 움직이고, 열어 본 문서가 많은 평범한 PC인 척하고 있어요. 왼쪽을 보세요.');
  else if (v === 'Shy') part(0, LAB, '분석하는 PC처럼 답하는 중이에요', '디버거와 분석 도구가 켜져 있는 PC인 척하고 있어요. 왼쪽을 보세요.');
  else unmasked();
}
function unmasked() {
  if (!twin) return;
  view = 'twin'; focus = null;
  const { verdict: v, why, alone } = twin.t, mask = here.face ? here : there?.face ? there : null, real = here.fork === null ? here : there!;
  const did = (w: World) => el('p', '', [`밖으로 보냄 ${w.events.filter((e) => e.kind === '보냄').length}번`, `켠 프로그램 ${w.crew.length - 1}개`].join(' · '));
  const asked = (bits: number[]) => el('div', 'faces', ...FACES.filter(([b]) => bits.includes(b)).map(([, q, a, b]) => el('div', '', el('b', '', q), el('span', '', el('s', '', a), el('em', '', b)))));
  const head = why.length === 1 ? { Posed: '이 답을 보고 숨었어요', Shy: '이 답을 보면 그만둬요' } : alone ? { Posed: '', Shy: '이 가운데 하나만 보여도 그만둬요' } : { Posed: '이 답을 모두 바꿔야 본모습이 나와요', Shy: '이 답이 모두 보이면 그만둬요' };
  $('panel').replaceChildren(
    button('← 전체 기록', 'link', () => { log(); show(); }),
    el('h2', v === 'Posed' ? 'bad' : v === 'Same' ? 'ok' : '', TWIN[v][0]), el('p', 'lead', TWIN[v][1]),
    ...(mask ? [side('평소대로 답했을 때', real, real.safe!.size, did(real)), side(v === 'Posed' ? '사람이 쓰는 PC처럼 답했을 때' : '분석하는 PC처럼 답했을 때', mask, mask.safe!.size, did(mask))] : []),
    ...(why.length ? [el('h3', '', v === 'Posed' || v === 'Shy' ? head[v] : '이 답에 따라 달라졌어요'), asked(why)] : []),
    ...(v === 'Posed' ? [button('본모습 들여다보기', 'main', () => { if (!here.face) cross(); log(); show(); })] : []),
    el('details', 'usual', el('summary', '', `바꿔 본 답 ${FACES.length}가지 모두 보기`), asked(FACES.map((f) => f[0]))),
    el('p', 'note', v === 'Same' ? '안전하다는 뜻은 아니에요. 여기서 바꾸지 않는 것, 이를테면 정해진 날짜나 회사 이름을 보고 숨으면 알 수 없어요. 창에서 아직 누르지 않은 단추가 하는 일도 모르니, 눌러 본 다음 다시 시험해 보세요.' : '답 말고는 모두 똑같이 두고 돌렸어요. 그래서 달라진 것은 그 답 때문이에요.'),
  );
  $('panel').scrollTop = 0;
  show();
}

function compare() {
  if (here.fork === null || !there) return;
  view = 'what'; focus = null;
  const real = there, ms = here.fork, a = real.safe!.size, b = here.safe!.size, saved = b - a, tried = here.events.filter((e) => e.kind === '막음');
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

const COLORS: Record<string, string> = { '풀림': '#1f7a80', '쓰기': '#e5432d', '난수': '#d99a1c', '시계': '#d99a1c', '레지스트리': '#7b5ea7', '배경화면': '#7b5ea7', '알림창': '#7b5ea7', '이름 바꾸기': '#a34a3a', '창': '#3c5fa8', '켜기': '#3c5fa8', '보냄': '#c2560c', '암호': '#d99a1c', '열쇠': '#d99a1c', '막음': '#1f7a80', '읽기': '#1f7a80' };
const PINS: Record<string, string> = { '풀림': '압축이 풀림', '난수': '열쇠 재료', '시계': '시계 확인', '레지스트리': '설정 변경', '배경화면': '배경화면', '창': '창이 뜸', '보냄': '밖으로 보냄', '켜기': '다른 프로그램 켬' };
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
  const k = `${here.events.length}:${Math.round(all)}:${$('track').clientWidth}:${focus?.id}:${here.fork}:${here.reports.size}`;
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
  // 파일은 멀쩡한데 내용이 나갔으면, 나간 순간에 그 조각을 놓는다.
  const net = drops(here.events, here.reports);
  for (const t of tiles.filter((t) => !here.events.some((e) => e.kind === '쓰기' && e.file === t.id))) {
    const x = net.flatMap((d) => d.list).find((x) => x.load?.files.includes(t.item.path));
    if (!x) continue;
    const f = button('', 'clip', () => parcel(x.e));
    f.style.left = pos(here.clock.toMs(x.e.n)); f.style.width = '34px';
    f.setAttribute('aria-label', `${t.item.label}, 밖으로 나감`);
    f.append(t.item.photo ? thumb(t.item) : el('i', 'page'));
    film.push(f);
  }
  $('film').replaceChildren(...film);
  const marks = here.rows.filter((r) => r.kind in PINS).filter((r, i, l) => l.findIndex((x) => x.kind === r.kind) === i)
    // 막은 자리의 이름표와 겹치면 감춘다.
    .filter((r) => here.fork === null || here.face || Math.abs(((r.ms - here.fork) / all) * $('track').clientWidth) > 100);
  const pins: { ms: number; kinds: string[] }[] = [];
  for (const m of marks) {
    const p = pins[pins.length - 1];
    if (p && ((m.ms - p.ms) / all) * $('track').clientWidth < 90) p.kinds.push(m.kind);
    else pins.push({ ms: m.ms, kinds: [m.kind] });
  }
  const cut = here.fork === null || here.face ? null : el('div', 'cut', el('span', here.fork > all * 0.85 ? 'flip' : '', '여기부터 막음'));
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
  if (!core || !st?.dialog) return;
  core.answer(id);
  here.ending = null;
  now = here.front;
  playing = true;
  loop();
}
$('worlds').querySelectorAll('button').forEach((b, i) => b.addEventListener('click', () => {
  if (!i === (here.fork === null)) return;
  cross();
  if (here.fork === null) log(); else versus();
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
