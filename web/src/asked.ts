// 프로그램이 "지금 분석 중인가"를 확인한 일들을 갈래마다 묶고 쉬운 말로 옮긴다. 본체(core/src/win/probe.rs)가 적은 것에 없는 말은 지어내지 않는다.
import type { Ev } from './core';

export type Ask = { e: Ev; group: string; what: string; proof: string; answer: string; common: boolean };
export function asks(ev: Ev[]): Ask[] {
  return ev.filter((e) => e.kind === '확인' || e.kind === '흔한 확인').map((e) => {
    // 근거에는 프로그램이 지은 이름이 들 수 있으므로 답은 맨 뒤에서, 무엇은 맨 앞에서 떼어 낸다
    const a = e.detail.split('|');
    return { e, group: e.path, what: a[0], proof: a.slice(1, -1).join('|'), answer: a[a.length - 1], common: e.kind === '흔한 확인' };
  });
}
export const GROUPS: [string, string][] = [
  ['디버거', '누가 한 명령씩 들여다보고 있는지'],
  ['가상 PC', '진짜 컴퓨터가 아니라 분석용으로 꾸민 것인지'],
  ['시간', '기다리는 시간을 누가 빨리 감았는지'],
  ['사용 흔적', '사람이 쓰던 컴퓨터인지'],
];
/** 화면과 보고서에 쓰는 한 줄 설명 */
export const because = (a: Ask) => [a.proof, a.answer].filter(Boolean).join(' · ');
