// 분석 보고서. 그림과 글이 모두 든 html 파일 하나로 만들어 저장하거나 인쇄한다(인쇄 창에서 PDF로도 저장된다).
// 화면이 이미 알아낸 것만 옮겨 적는다. 새로 짐작하는 말은 넣지 않는다.
import type { Facts } from './main';
import { hhmmss, sec } from './clock';
import { asks, because, FACES, TWIN } from './asked';
import type { Report, Source } from './core';
import { el, type Kid } from './dom';
import { drawBmp, H, nice, W } from './files';
import { explain, procName, tree } from './procs';
import { count, drops, leaked, port, saying, told } from './sent';
import { key, KINDS, op, verdict, weight } from './words';

const CSS = `
@page { size: A4; margin: 16mm 15mm; }
* { box-sizing: border-box; margin: 0; }
body { font: 14px/1.6 Pretendard, 'Apple SD Gothic Neo', 'Malgun Gothic', system-ui, sans-serif; color: #1d1b19; max-width: 860px; margin: 0 auto; padding: 36px 24px; word-break: keep-all; -webkit-print-color-adjust: exact; print-color-adjust: exact; }
header.top { border-bottom: 3px solid #1d1b19; padding-bottom: 14px; margin-bottom: 20px; }
.top small { font-weight: 700; color: #6d655a; }
h1 { font-size: 27px; letter-spacing: -.02em; line-height: 1.3; }
h2 { font-size: 18px; margin: 30px 0 10px; letter-spacing: -.01em; break-after: avoid; }
dl { display: grid; grid-template-columns: 110px 1fr; gap: 4px 12px; margin-top: 12px; }
dt { color: #6d655a; } dd { overflow-wrap: anywhere; }
.verdict { border-left: 5px solid #1f7a80; background: #eef6f5; padding: 13px 17px; font-size: 16px; }
.verdict.bad { border-color: #d63a25; background: #fdf0ed; }
.verdict b { display: block; font-size: 19px; }
table { border-collapse: collapse; width: 100%; font-size: 13px; }
th { text-align: left; color: #6d655a; font-weight: 600; border-bottom: 2px solid #1d1b19; padding: 5px 8px 5px 0; white-space: nowrap; }
td { border-bottom: 1px solid #ddd5c6; padding: 6px 8px 6px 0; vertical-align: top; overflow-wrap: anywhere; }
tr { break-inside: avoid; }
code, .mono, time { font-family: 'JetBrains Mono', Consolas, monospace; font-size: 12px; }
td code { word-break: break-all; }
.bad td b, b.bad { color: #d63a25; }
.shots { display: flex; gap: 6px; } .shots img { width: 78px; height: 52px; object-fit: cover; border-radius: 3px; display: block; }
pre { margin-top: 10px; font: 12px/1.6 'JetBrains Mono', Consolas, monospace; background: #211d19; color: #cfc6b9; padding: 10px 14px; border-radius: 6px; white-space: pre-wrap; }
pre b { color: #ff8a72; }
ul { padding-left: 20px; } li { margin: 3px 0; }
p + p { margin-top: 6px; } .note { color: #6d655a; font-size: 13px; }
@media (max-width: 600px) { dl { grid-template-columns: 1fr; gap: 0; } dd { margin-bottom: 6px; } body { padding: 20px 14px; } td, th { font-size: 12px; } }`;

const table = (head: string[], rows: HTMLTableRowElement[]) => el('table', '', el('thead', '', el('tr', '', ...head.map((h) => el('th', '', h)))), el('tbody', '', ...rows));
const row = (cls: string, ...cells: Kid[]) => el('tr', cls, ...cells.map((c) => el('td', '', c)));
function shot(b: Uint8Array) {
  const c = el('canvas'), i = el('img');
  c.width = W; c.height = H;
  drawBmp(c, b);
  i.src = c.toDataURL('image/jpeg', 0.8);
  i.alt = '';
  return i;
}
/** 열쇠가 태어난 곳. 윈도우 암호 함수를 거쳤으면 그쪽 내력을 본다. */
const born = (r: Report): Source | undefined => [...(r.cipher?.from ?? []), ...r.sources].find((s) => ['random', 'clock', 'baked', 'net'].includes(s.kind));
const addr = (n: number) => n.toString(16).padStart(8, '0');
async function sha(b: Uint8Array): Promise<string> {
  if (!globalThis.crypto?.subtle) return '이 브라우저에서는 계산할 수 없음';
  return [...new Uint8Array(await crypto.subtle.digest('SHA-256', b as Uint8Array<ArrayBuffer>))].map((x) => x.toString(16).padStart(2, '0')).join('');
}

function summary(f: Facts, hurt: Facts['items'], gone: string[]): HTMLElement {
  const said: string[] = [], lost = f.items.filter((x) => !x.after);
  if (hurt.length) said.push(`원래 있던 ${count(hurt.map((h) => h.item.path))}의 내용을 망가뜨렸습니다.`);
  const other = f.items.filter((x) => !hurt.includes(x) && x.after && (x.after.length !== x.item.data.length || x.after.some((v, i) => v !== x.item.data[i])));
  if (gone.length) said.push(`${count(gone)}의 내용을 밖으로 보냈습니다.`);
  if (lost.length) said.push(`원래 있던 파일 ${lost.length}개를 지웠습니다.`);
  const odd = f.state.procs.filter((_, i) => explain(f.state.procs, i).bad).length;
  if (odd) said.push(`수상한 명령 ${odd}개를 시켰습니다.`);
  const stop = f.end.kind === 'missing' ? '가짜 윈도우에 없는 기능을 만나 중간에 멈췄으므로, 그 뒤에 하려던 일은 이 보고서에 없습니다.' : '';
  return el('div', 'verdict' + (said.length ? ' bad' : ''), el('b', '', said.length ? '해로운 행동이 있었습니다' : other.length ? '원래 있던 파일의 내용이 바뀌었습니다' : '해로운 행동을 보지 못했습니다'), said.join(' ') || (other.length ? `${count(other.map((x) => x.item.path))}의 내용이 달라졌지만, 해치려던 것인지는 단정하지 못합니다.` : '') || '원래 있던 사진과 문서는 그대로이고, 그 내용이 밖으로 나가지도 않았습니다.', stop && el('p', '', stop));
}

async function build(f: Facts): Promise<string> {
  const rep = (i: number) => f.reports.get(i), t = (n: number) => el('time', '', sec(f.at(n)));
  const hurt = f.items.filter((x) => x.hit && rep(x.hit.i) && verdict(rep(x.hit.i)!).bad).sort((a, b) => a.hit!.n - b.hit!.n), net = drops(f.events, f.reports), gone = leaked(net), all = f.state.procs;
  const kids: Kid[] = [
    el('header', 'top', el('small', '', 'Zero-Hour 분석 보고서'), el('h1', '', f.name),
      el('dl', '', el('dt', '', '파일 크기'), el('dd', '', `${f.exe.length.toLocaleString()}바이트`), el('dt', '', 'SHA-256'), el('dd', 'mono', await sha(f.exe)),
        el('dt', '', '돌려 본 길이'), el('dd', '', `가짜 시계로 ${sec(f.ms)}, 명령 ${f.state.frontier.toLocaleString()}개`), el('dt', '', '만든 때'), el('dd', '', new Date().toLocaleString('ko-KR')))),
    summary(f, hurt, gone),
  ];
  // 같은 함수와 같은 열쇠로 한 일은 한 번만 적는다.
  const seen = new Set<string>();
  const culprits = hurt.flatMap((h) => {
    const r = rep(h.hit!.i)!, id = [r.mix?.func, r.mix?.proc, r.cipher?.key ?? born(r)?.value].join();
    return seen.has(id) || !seen.add(id) ? [] : [{ h, r }];
  });
  if (culprits.length) kids.push(el('h2', '', '누가, 언제, 무엇으로'), ...culprits.slice(0, 5).flatMap(({ h, r }): Kid[] => {
    const k = born(r), m = r.mix, w = f.wrapped(h.hit!), at = (a: number) => (m?.lines ? String(a).padStart(4) : addr(a));
    return [el('dl', '',
      el('dt', '', '처음 망친 파일'), el('dd', '', nice(h.item.path), ' (', t(h.hit!.n), ')'),
      ...(m ? [el('dt', '', '한 프로그램'), el('dd', '', procName(all, m.proc)), ...(m.name ? [el('dt', '', '함수 이름'), el('dd', 'mono', m.name)] : []), ...(m.lines ? [el('dt', '', '스크립트의 줄'), el('dd', '', `${m.eip}째 줄`)] : [el('dt', '', '함수의 자리'), el('dd', 'mono', addr(m.func))]), el('dt', '', '방식'), el('dd', '', r.cipher ? `윈도우 암호 함수 ${r.cipher.api}, ${r.cipher.name}` : `직접 만든 계산. ${op(m.text)}`)] : []),
      ...(k ? [el('dt', '', '열쇠'), el('dd', 'mono', r.cipher?.key || k.value), el('dt', '', '열쇠의 출처'), el('dd', '', `${key(k).title} (${sec(f.at(k.n))}, ${procName(all, k.proc)}${k.api ? ', ' + k.api : ''})`)] : []),
      ...(w ? [el('dt', '', '열쇠를 다시 잠금'), el('dd', '', `${w.name} 공개 열쇠로 잠가 파일 뒤에 붙였어요 (${sec(f.at(w.n))}). 위의 열쇠는 잠그기 전의 것입니다.`)] : [])),
    m && el('pre', '', ...m.around.map(([a, x]) => (a === m.eip ? el('b', '', `▶ ${at(a)}  ${x}\n`) : `  ${at(a)}  ${x}\n`)))];
  }));
  kids.push(el('h2', '', '원래 있던 파일'), table(['파일', '처음과 끝', '결과', '처음 바뀐 때'], f.items.map(({ item, after, hit }) => {
    const r = hit && rep(hit.i), v = r && verdict(r);
    return row(v?.bad || !after ? 'bad' : '', nice(item.path), item.photo && el('div', 'shots', shot(item.data), after && shot(after)), el('b', '', !after ? '지워짐' : v ? v.tag : '그대로'), hit && t(hit.n));
  })));
  if (f.open.length) kids.push(el('h2', '', '압축해 둔 코드'), ...f.open.flatMap(({ e, u }): Kid[] => [
    el('dl', '', el('dt', '', '프로그램'), el('dd', '', e.path ? nice(e.path) : '메모리에 만든 코드'), el('dt', '', '풀린 때'), el('dd', '', t(e.n)),
      ...(u.apart ? [] : [el('dt', '', '크기'), el('dd', '', `파일 ${u.packed.toLocaleString()}바이트, 풀린 뒤 새로 생긴 내용 ${u.fresh.toLocaleString()}바이트`), el('dt', '', '시작 자리'), el('dd', 'mono', `${addr(u.first)} → ${addr(u.real)}`)]),
      ...(u.calls.length ? [el('dt', '', '드러난 함수'), el('dd', 'mono', u.calls.slice(0, 80).join(', ') + (u.calls.length > 80 ? ` 등 ${u.calls.length}개` : ''))] : []),
      ...(u.words.length ? [el('dt', '', '드러난 글'), el('dd', 'mono', [...u.words].sort((a, b) => weight(b) - weight(a)).slice(0, 20).join(' · '))] : [])),
    el('pre', '', ...u.after.map(([a, x], i) => (i ? `  ${addr(a)}  ${x}\n` : el('b', '', `▶ ${addr(a)}  ${x}\n`))))]));
  const ask = asks(f.events).sort((a, b) => +a.common - +b.common);
  if (ask.length) kids.push(el('h2', '', '분석 중인지 확인한 것'), table(['갈래', '때', '확인한 것'], ask.map((a) => row('', a.group, t(a.e.n), el('div', '', a.common ? a.what : el('b', '', a.what), el('div', '', [because(a), a.common && '멀쩡한 프로그램도 흔히 하는 확인'].filter(Boolean).join(' · ')))))));
  if (f.twin) kids.push(el('h2', '', '답을 바꿔 다시 켜 본 결과'), el('p', '', `${TWIN[f.twin.verdict].join('. ')}${f.twin.why.length ? ` 달라지게 한 답: ${FACES.filter(([b]) => f.twin!.why.includes(b)).map(([, q, a, b]) => `${q}(${a} → ${b})`).join(', ')}.` : ''}`));
  if (net.length) kids.push(el('h2', '', '인터넷으로 한 일'), table(['받은 곳', '때', '한 일'], net.flatMap((d) => (d.list.length ? told(d).map(({ e, load }) => row(load?.files.length ? 'bad' : '', `${d.to} (${port(d.to)})`, t(e.n), el('b', '', saying(e, load)))) : [row('', `${d.to} (${port(d.to)})`, '', '잇기만 했어요')])).slice(0, 80)), el('p', 'note', '받은 곳은 모두 가짜 PC 속의 가짜 서버입니다. 진짜 인터넷으로는 아무것도 나가지 않았습니다.'));
  if (all.length > 1) kids.push(el('h2', '', '이어서 켜진 프로그램'), table(['프로그램', '켜진 때', '명령'], tree(all).map(({ i, deep }) => {
    const x = explain(all, i), name = el('b', '', `${'　'.repeat(deep)}${deep ? '└ ' : ''}${procName(all, i)}`);
    return row(x.bad ? 'bad' : '', name, t(all[i].born), el('div', '', el('code', '', all[i].cmd), x.text && el('div', '', x.text)));
  })));
  if (f.state.reg.length) kids.push(el('h2', '', '바뀐 윈도우 설정'), table(['이름', '값'], f.state.reg.slice(0, 40).map((r) => row('', el('code', '', r.path), el('code', '', r.value.slice(0, 200))))));
  const rows = f.rows.filter((r) => r.kind !== '시계'), most = 150;
  kids.push(el('h2', '', '시간 순서'), table(all.length > 1 ? ['때', '프로그램', '한 일'] : ['때', '한 일'], rows.slice(0, most).map((r) => {
    const what = r.kind === '고쳐 쓰기' ? '읽고 그 위에 덮어썼어요' : r.kind === '암호' ? `윈도우의 암호 기능으로 ${r.detail === '풀기' ? '풀었어요' : '잠갔어요'}` : KINDS[r.kind] ?? r.kind;
    const who = r.kind === '확인' ? r.detail.split('|')[0] : r.kind === '난수' ? `난수 ${r.detail}` : /\\/.test(r.path) ? nice(r.path) : r.path || r.detail;
    return row('', el('time', '', sec(r.ms)), ...(all.length > 1 ? [procName(all, r.proc)] : []), `${who} · ${what}${(r.wrote || r.count) > 1 ? ` (${r.wrote || r.count}번)` : ''}`);
  })), rows.length > most && el('p', 'note', `모두 ${rows.length}줄 가운데 앞의 ${most}줄만 실었습니다.`));
  kids.push(el('h2', '', '읽을 때 알아 둘 것'), el('ul', '',
    el('li', '', '진짜 윈도우가 아니라 브라우저 안의 가짜 PC에서 돌린 결과입니다. 가짜 PC를 알아채고 얌전히 구는 프로그램도 있습니다.'),
    f.lacks.length > 0 && el('li', '', `가짜 윈도우에 아직 없는 기능 ${f.lacks.length}가지를 불러서 실패했다고 답했습니다(${f.lacks.slice(0, 12).join(', ')}${f.lacks.length > 12 ? ' 등' : ''}). 진짜 PC에서는 다르게 움직였을 수 있습니다.`),
    el('li', '', '해로운 행동을 못 봤다는 말이 안전하다는 뜻은 아닙니다. 돌려 본 시간 동안 하지 않은 일은 알 수 없습니다.'),
    el('li', '', '쓰거나 보낸 것마다 앞의 4,096바이트까지 어디서 왔는지 거슬러 갔습니다. 파일마다 처음 바뀐 순간을 살폈습니다.'),
    el('li', '', `가짜 시계는 언제나 ${hhmmss(0).slice(0, 5)}에 시작합니다. 위의 시각은 켠 뒤로 흐른 시간입니다.`)));
  const d = document.implementation.createHTMLDocument(`${f.name} 분석 보고서`), meta = d.createElement('meta'), style = d.createElement('style');
  meta.setAttribute('charset', 'utf-8');
  d.head.prepend(meta);
  const view = d.createElement('meta');
  view.name = 'viewport'; view.content = 'width=device-width, initial-scale=1';
  style.textContent = CSS;
  d.head.append(view, style);
  d.documentElement.lang = 'ko';
  d.body.append(...kids.filter((k): k is Node => !!k));
  return '<!doctype html>\n' + d.documentElement.outerHTML;
}

/** html 파일 하나로 내려받는다. */
export async function keep(f: Facts) {
  const a = el('a'), url = URL.createObjectURL(new Blob([await build(f)], { type: 'text/html' }));
  a.href = url;
  a.download = `${f.name.replace(/\.(exe|js)$/i, '')} 분석 보고서.html`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 10_000);
}
/** 보이지 않는 틀에 띄워 인쇄 창을 연다. */
export async function print(f: Facts) {
  document.getElementById('paper')?.remove();
  const i = el('iframe');
  i.id = 'paper';
  i.srcdoc = await build(f);
  i.style.cssText = 'position:fixed;width:0;height:0;border:0;visibility:hidden';
  i.addEventListener('load', () => i.contentWindow!.print());
  document.body.append(i);
}
