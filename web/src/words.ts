// 조사 결과를 처음 보는 사람도 읽을 수 있는 말로 바꾼다. 결과에 없는 말은 지어내지 않는다.
import type { Report, Source } from './core';
import { nice } from './files';

/** 받침에 맞는 조사. 한글로 끝나지 않으면 받침이 없는 것으로 본다. */
export function josa(w: string, yes: string, no: string): string {
  const c = w.charCodeAt(w.length - 1) - 0xac00;
  return w + (c >= 0 && c < 11172 && c % 28 ? yes : no);
}

export function verdict(r: Report): { tag: string; bad: boolean; title: string; text: string } {
  const f = nice(r.path);
  switch (r.verdict) {
    case 'Locked':
      if (r.cipher) return { tag: '잠금', bad: true, title: `${josa(f, '을', '를')} 잠근 순간을 찾았어요`, text: `윈도우에 들어 있는 암호 기능(${r.cipher.name})으로 잠근 다음 원본 위에 덮어썼어요.` };
      return { tag: '잠금', bad: true, title: `${josa(f, '을', '를')} 잠근 순간을 찾았어요`, text: '프로그램이 열쇠를 만들어 원래 내용과 섞은 다음, 그 결과를 원본 위에 덮어썼어요.' };
    case 'Scrambled':
      return { tag: '뒤섞음', bad: true, title: `${josa(f, '을', '를')} 뒤섞은 순간을 찾았어요`, text: '프로그램 안에 미리 박아 둔 값과 원래 내용을 섞어서 덮어썼어요.' };
    case 'Changed':
      return { tag: '바뀜', bad: false, title: `${f}의 내용이 바뀌었어요`, text: '원래 내용에서 계산한 값이 쓰였어요. 열쇠로 섞은 흔적은 찾지 못해서, 잠갔다고 단정하지 않아요.' };
    case 'Copied':
      return { tag: '그대로 옮김', bad: false, title: '망치지 않았어요', text: '읽은 내용을 한 글자도 바꾸지 않고 그대로 옮겨 적었어요.' };
    default:
      return { tag: '새 내용', bad: false, title: '새로 써넣은 내용이에요', text: '다른 파일에서 온 내용이 아니라 프로그램이 스스로 만든 내용이에요.' };
  }
}

export function key(s: Source): { title: string; text: string } {
  if (s.kind === 'random')
    return { title: '난수로 만든 열쇠', text: '윈도우에 아무도 짐작 못 할 값을 달라고 해서 열쇠로 썼어요. 보통은 사라지는 값인데, 되감아서 그 순간의 값을 꺼냈어요.' };
  if (s.api === 'Math.random')
    return { title: 'Math.random으로 만든 열쇠', text: '스크립트에서 아무 수나 뽑을 때 쓰는 기능이에요. 가짜 PC에서는 시계를 보고 첫 값을 정해서, 켠 시각을 알면 똑같이 만들 수 있는 약한 열쇠예요.' };
  if (s.kind === 'clock')
    return { title: '시계로 만든 열쇠', text: '켜진 뒤 흐른 시간을 읽어 열쇠를 만들었어요. 시각을 알면 똑같이 만들 수 있는 약한 열쇠예요.' };
  if (s.kind === 'net')
    return { title: '서버에서 받은 열쇠', text: `${s.path}에서 받아 온 값으로 잠갔어요. 가짜 인터넷이라 답은 가짜 서버가 했어요.` };
  if (s.words.length)
    return { title: '코드에 적어 둔 글자로 만든 열쇠', text: `프로그램 파일 안에 ${s.words.slice(0, 3).map((w) => `‘${w.slice(0, 60)}’`).join(', ')}라는 글자가 그대로 적혀 있었어요. 이것을 알면 누구나 열쇠를 똑같이 만들 수 있어요.` };
  if (s.api === 'script') return { title: '스크립트에 적어 둔 값', text: '스크립트 안에 처음부터 적혀 있던 값이에요. 메모장으로 열어 보면 누구나 알 수 있어요.' };
  return { title: '미리 박아 둔 값', text: '프로그램 파일 안에 처음부터 들어 있던 값이에요. 어느 PC에서 켜도 똑같아요.' };
}

const OPS: [RegExp, string][] = [
  [/^xor/, '두 값을 겹쳐 뒤섞는 명령'],
  [/^(add|adc|lea)/, '두 값을 더해 섞는 명령'],
  [/^(sub|sbb)/, '한 값에서 다른 값을 빼 섞는 명령'],
  [/^i?mul/, '두 값을 곱해 섞는 명령'],
];
/** 윈도우의 암호 함수를 부르는 자리. .NET은 클래스 라이브러리가 대신 부른다 */
export const ask = (api: string, net: boolean) => (net ? `.NET에 들어 있는 암호 기능(속에서 윈도우의 ${api}를 불러요)에 맡긴 곳이에요` : `윈도우의 ${api} 함수에 잠가 달라고 부탁하는 명령이에요`);
export const op = (t: string) => OPS.find(([r]) => r.test(t))?.[1] ?? '두 값이 처음 만나는 명령';

export const KINDS: Record<string, string> = {
  '확인': '분석 중인지 확인했어요',
  '읽기': '읽었어요', '쓰기': '썼어요', '만들기': '새로 만들었어요', '비우기': '비웠어요', '이름 바꾸기': '이름을 바꿨어요', '베끼기': '복사했어요', '지우기': '지웠어요',
  '뒤지기': '폴더를 뒤졌어요', '난수': '아무도 모를 값을 만들었어요', '시계': '시계를 봤어요', '레지스트리': '윈도우 설정을 건드렸어요', '알림창': '알림창을 띄웠어요', '창': '창을 띄웠어요',
  '배경화면': '배경화면을 바꿨어요', '없는 기능': '아직 없는 기능을 불렀어요', '예외': '오류가 나서 프로그램에 알렸어요',
  '연결': '연결했어요', '보냄': '보냈어요', '받음': '받았어요', '문 열기': '걸려 올 연결을 기다렸어요', '주소 찾기': '어디인지 물어봤어요', '주소 열기': '브라우저로 열려 했어요',
  '켜기': '켰어요', '권한': '달라고 하며 다음 프로그램을 켰어요', '꺼짐': '꺼졌어요', '끄기': '강제로 껐어요', '끼어들기': '다른 프로그램의 속을 건드렸어요', '풀림': '압축을 풀고 진짜 코드를 꺼냈어요', '통로 열기': '다른 프로그램과 이야기할 통로를 열었어요', '통로 잇기': '다른 프로그램이 연 통로에 들어갔어요', '못함': '가짜 윈도우가 못 하는 일이라 실패라고 답했어요',
  '열쇠': '열쇠 한 쌍을 만들었어요', '실행 시도': '다른 프로그램을 켜려 했어요', '휴지통 비우기': '휴지통을 비우려 했어요',
};

/** 알림창 모양 번호마다 나오는 단추: [눌렀을 때의 답, 글자] */
const OK: [number, string] = [1, '확인'], CANCEL: [number, string] = [2, '취소'], RETRY: [number, string] = [4, '다시 시도'], YES: [number, string] = [6, '예'], NO: [number, string] = [7, '아니요'];
export const BUTTONS: [number, string][][] = [[OK], [OK, CANCEL], [[3, '중단'], RETRY, [5, '무시']], [YES, NO, CANCEL], [YES, NO], [RETRY, CANCEL], [CANCEL, [10, '다시 시도'], [11, '계속']]];

/** 사람이 먼저 보고 싶어 할 글: 경로, 주소, 한글, 띄어쓰기가 있는 말 */
export const weight = (t: string) => (/\\\\|:\/\/|\.(exe|txt|bmp|dll|locked)\b/i.test(t) ? 4 : 0) + (/[가-힣]/.test(t) ? 5 : 0) + (/^[A-Za-z ,.'-]+$/.test(t) && / /.test(t) ? 1 : 0) - (/runtime|gcc|mingw|pseudo|_|%/i.test(t) ? 3 : 0);
