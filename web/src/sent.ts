// 가짜 인터넷으로 나간 것들을 받는 곳마다 묶고, 무엇이 실려 있었는지 말로 옮긴다.
import type { Ev, Report } from './core';
import { nice } from './files';

/** 조사할 보내기의 수. 잘게 나눠 끝없이 보내는 프로그램에 붙들리지 않게 한다. */
const MOST = 60;
export const sends = (ev: Ev[]) => ev.filter((e) => e.kind === '보냄' && e.len > 0).slice(0, MOST);

const PORTS: Record<string, string> = { 80: '웹(http)', 443: '웹(https)', 8080: '웹', 21: '파일 올리기(ftp)', 20001: '파일 올리기(ftp)', 25: '메일', 587: '메일', 2525: '메일', 53: '이름 찾기(dns)', 445: '파일 공유', 3389: '원격 조종', 22: '원격 접속(ssh)' };
export function port(to: string): string {
  const p = to.split(':')[1];
  return !p ? '핑' : PORTS[p] ? `${PORTS[p]}, ${p}번 문` : `${p}번 문`;
}

const FACTS: [RegExp, string][] = [
  [/^(GetComputerName|gethostname|GetHostName)/, '컴퓨터 이름'], [/^GetUserName/, '사용자 이름'], [/^GetVolumeInformation/, '디스크 번호'], [/^(GetVersion|RtlGetVersion)/, '윈도우 버전'],
  [/^(GetAdaptersInfo|GetAdaptersAddresses)/, '랜카드 정보'], [/^GetClipboardData/, '복사해 둔 글'], [/^(GetAsyncKeyState|GetKeyboardState)/, '눌린 글쇠'], [/^(CreateToolhelp32Snapshot|Process32)/, '켜진 프로그램 목록'],
];
export type Load = { files: string[]; facts: string[]; how: string };
/** 보낸 것 하나에 실린 것 */
export function load(r: Report): Load {
  const keys = new Set(r.cipher?.from.map((s) => s.n));
  const files = [...new Set(r.sources.filter((s) => s.kind === 'file' && !keys.has(s.n)).map((s) => s.path))];
  const facts = [...new Set(r.sources.flatMap((s) => FACTS.filter(([f]) => s.kind === 'other' && f.test(s.api)).map(([, t]) => t)))];
  const how = !files.length ? '' : r.verdict === 'Copied' ? '그대로 보냈어요' : r.verdict === 'Locked' ? '열쇠로 잠가서 보냈어요' : r.verdict === 'Scrambled' ? '박아 둔 값과 섞어서 보냈어요' : r.verdict === 'Unknown' ? '담아서 보냈어요' : '못 알아보게 바꿔서 보냈어요';
  return { files, facts, how };
}
export type Drop = { to: string; list: { e: Ev; r: Report | undefined; load: Load | null }[]; bytes: number; files: string[] };
/** 받는 곳(이름과 문)마다 묶는다. */
export function drops(ev: Ev[], reports: Map<number, Report>): Drop[] {
  const all = new Map<string, Drop>();
  for (const e of ev) {
    if (e.kind !== '보냄' && e.kind !== '연결') continue;
    const d = all.get(e.path) ?? { to: e.path, list: [], bytes: 0, files: [] };
    all.set(e.path, d);
    if (e.kind === '연결') continue;
    const r = reports.get(e.i), l = r ? load(r) : null;
    d.list.push({ e, r, load: l });
    d.bytes += e.len;
    d.files = [...new Set([...d.files, ...(l?.files ?? [])])];
  }
  return [...all.values()].sort((a, b) => b.files.length - a.files.length);
}
/** 화면에 늘어놓을 것. 파일을 싣기 바로 앞의 인사말(웹의 머리말)은 그 파일을 보낸 줄에 묻는다. */
export const told = (d: Drop) => d.list.filter((x, i, l) => x.load?.files.length || x.load?.facts.length || !(l[i + 1]?.load?.files.length && l[i + 1].e.ms - x.e.ms < 100));
/** 내용이 밖으로 나간 파일들 */
export const leaked = (d: Drop[]) => [...new Set(d.flatMap((x) => x.files))];
/** 사진 8장과 문서 3개 */
export function count(paths: string[]): string {
  const p = paths.filter((f) => /\\Photos\\/.test(f)).length, d = paths.filter((f) => /\\Documents\\/.test(f)).length, x = paths.length - p - d;
  return [p && `사진 ${p}장`, d && `문서 ${d}개`, x && `파일 ${x}개`].filter(Boolean).join(', ').replace(/장, /, '장과 ').replace(/개, /, '개와 ');
}
/** 보낸 것 한 줄 설명 */
export function saying(e: Ev, l: Load | null): string {
  if (!l) return `${e.len.toLocaleString()}바이트를 보냈어요`;
  if (l.files.length) return `${l.files.map(nice).join(', ')}의 내용을 ${l.how}`;
  if (l.facts.length) return `${l.facts.join(', ')}이 든 글을 보냈어요`;
  return /^(GET|POST|PUT|HEAD) /.test(e.detail) ? '웹 서버에 말을 걸었어요' : e.detail.includes('핑') ? '살아 있는지 확인했어요' : '파일 내용이 없는 말을 보냈어요';
}
