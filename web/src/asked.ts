// 프로그램이 "지금 분석 중인가"를 확인한 일들을 갈래마다 묶고 쉬운 말로 옮긴다. 본체(core/src/win/probe.rs)가 적은 것에 없는 말은 지어내지 않는다.
import type { Ev, Twin } from './core';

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

/** 바꿔 볼 수 있는 답(core/src/win/face.rs). [비트, 묻는 것, 평소의 답, 바꾼 답] */
export const FACES: [number, string, string, string][] = [
  [1, '마우스가 움직이나', '가만히 있음', '움직임'],
  [2, '마우스나 글쇠를 언제 만졌나', '한동안 안 만짐', '방금 만짐'],
  [4, '최근에 연 문서가 있나', '하나도 없음', '36개'],
  [8, '메모리가 얼마나 되나', '1GB', '16GB'],
  [16, 'CPU가 몇 개인가', '1개', '8개'],
  [32, '디스크가 얼마나 되나', '128GB', '512GB'],
  [64, '켠 지 얼마나 됐나', '한 시간', '사흘'],
  [128, '디버거가 붙어 있나', '없음', '붙어 있음'],
  [256, 'CPU가 가상인가', '진짜라고 답함', '가상이라고 답함'],
  [512, '가상 PC의 파일과 설정이 있나', '없음', '있음'],
  [1024, '분석 도구가 켜져 있나', '없음', '켜져 있음'],
];
export const HUMAN = 127, LAB = 1920;
/** 답을 바꿔 다시 켜 본 판정을 쉬운 말로 */
export const TWIN: Record<Twin['verdict'], [string, string]> = {
  Posed: ['얌전한 척하고 있었어요', '평소에는 조용했는데, 사람이 쓰는 PC처럼 답하자 본모습을 보였어요.'],
  Shy: ['누가 보는 것 같으면 그만둬요', '평소에 하던 일을, 분석하는 PC처럼 답하자 하지 않았어요. 멀쩡한 프로그램도 분석을 막으려고 이러는 일이 있어서, 이것만으로 나쁘다고 하지는 않아요.'],
  Other: ['하는 일이 조금 달라졌어요', '숨겼다고 할 만큼 큰 차이는 아니에요. 멀쩡한 프로그램도 컴퓨터에 따라 조금씩 다르게 움직여요.'],
  Same: ['답을 바꿔도 똑같이 움직였어요', '사람이 쓰는 PC처럼 답해도, 분석하는 PC처럼 답해도 하는 일이 같았어요.'],
};
