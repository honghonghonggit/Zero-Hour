// 이어서 켜진 프로그램들을 사람 말로 옮긴다.
import type { Proc } from './core';
import { base } from './files';

/** 화면에 쓸 이름. 같은 프로그램이 여러 번 켜졌으면 번호를 붙인다. */
export function procName(all: Proc[], i: number): string {
  const p = all[i], b = base(p.path).replace(/\.exe$/i, '');
  const same = all.filter((q) => q.path === p.path);
  return same.length > 1 ? `${b} ${same.indexOf(p) + 1}번째` : b;
}

const SAYS: [RegExp, string, boolean?][] = [
  [/vssadmin\b.*\bdelete\b.*shadows/i, '윈도우가 몰래 챙겨 둔 복구용 사본을 지우라는 명령이에요. 잠근 파일을 되돌리지 못하게 하려는 랜섬웨어가 자주 써요.', true],
  [/wmic\b.*shadowcopy.*delete/i, '복구용 사본을 지우라는 명령이에요.', true],
  [/wbadmin\b.*\bdelete\b/i, '윈도우 백업을 지우라는 명령이에요.', true],
  [/bcdedit\b.*recoveryenabled.*\bno\b/i, '윈도우가 고장 났을 때 스스로 고치는 기능을 끄라는 명령이에요.', true],
  [/schtasks\b.*\/create/i, '정해진 때에 다시 켜지도록 예약하는 명령이에요.', true],
  [/taskkill\b/i, '다른 프로그램을 강제로 끄는 명령이에요.', true],
  [/\breg(\.exe)?\s+add\b/i, '윈도우 설정을 바꾸는 명령이에요.'],
  [/\bping\b.*-n/i, '시간을 끌 때 쓰는 명령이에요.'],
  [/\b[cw]script(\.exe)?\b/i, '윈도우에 든 실행기로 스크립트를 켰어요.'],
  [/\bnotepad(\.exe)?\b/i, '메모장으로 글을 열었어요.'],
  [/\bcmd(\.exe)?\b.*\/[ck]/i, '명령 프롬프트에 명령을 맡겼어요.'],
];
/** 켜진 까닭과, 의심스러운 일인가 */
export function explain(all: Proc[], i: number): { text: string; bad: boolean } {
  const p = all[i];
  if (p.up < 0) return { text: '내가 켠 프로그램이에요.', bad: false };
  // 명령 프롬프트가 맡은 명령은 뒤이어 켜지는 프로그램 쪽에서 설명한다.
  const shell = /\\cmd\.exe$/i.test(p.path), hit = SAYS.find(([r, , bad]) => r.test(p.cmd) && !(shell && bad));
  if (hit) return { text: hit[1], bad: !!hit[2] };
  if (all[p.up].path === p.path) return { text: '자기 자신을 한 번 더 켜서 일을 나눠 맡겼어요.', bad: false };
  return { text: '', bad: false };
}
/** 켠 순서를 지키며 켠 쪽 밑에 붙인 나무. 깊이와 번호 */
export function tree(all: Proc[]): { i: number; deep: number }[] {
  const out: { i: number; deep: number }[] = [];
  const walk = (up: number, deep: number) => all.forEach((p, i) => { if (p.up === up && i !== up) { out.push({ i, deep }); walk(i, deep + 1); } });
  walk(-1, 0);
  return out;
}
