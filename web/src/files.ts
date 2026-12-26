// 가짜 PC에 넣어 둘 사진과 문서. 사진은 압축 없는 BMP라서 바이트가 바뀌면 그 자리의 색이 그대로 바뀐다.

export const HOME = 'C:\\Zero-Hour\\';
export const W = 300, H = 200, HEAD = 54;

const NAMES: Record<string, string> = { sea: '바다', mountain: '산', cat: '고양이', cake: '생일', city: '야경', flower: '꽃밭', camp: '캠핑', snow: '눈사람' };
const URLS = import.meta.glob<string>('./photos/*.png', { eager: true, query: '?url', import: 'default' });

const DOCS: [string, string][] = [
  ['일기.txt', '12월 24일\r\n\r\n오늘은 첫눈이 왔다. 마당에 눈사람을 만들었는데 코로 쓴 당근을 고양이가 물고 갔다. 내일은 다 같이 바다를 보러 간다.\r\n'],
  ['레시피.txt', '할머니 된장찌개\r\n\r\n1. 멸치 육수를 10분 끓인다\r\n2. 된장 두 숟갈을 푼다\r\n3. 감자, 애호박, 두부 순서로 넣는다\r\n4. 고추는 맨 마지막에\r\n'],
  ['할 일.txt', '이번 주에 할 일\r\n\r\n- 가족사진 인화하기\r\n- 도서관 책 돌려주기\r\n- 사진 백업하기 (자꾸 미룸)\r\n'],
];

export type Item = { path: string; label: string; photo: boolean; data: Uint8Array };

function bmp(img: ImageData): Uint8Array {
  const b = new Uint8Array(HEAD + W * H * 3), v = new DataView(b.buffer);
  b[0] = 0x42; b[1] = 0x4d;
  v.setUint32(2, b.length, true); v.setUint32(10, HEAD, true); v.setUint32(14, 40, true);
  v.setInt32(18, W, true); v.setInt32(22, H, true); v.setUint16(26, 1, true); v.setUint16(28, 24, true);
  v.setUint32(34, W * H * 3, true);
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const s = (y * W + x) * 4, d = HEAD + ((H - 1 - y) * W + x) * 3;
      b[d] = img.data[s + 2]; b[d + 1] = img.data[s + 1]; b[d + 2] = img.data[s];
    }
  return b;
}

/** 머리말이 깨져도 원래 크기를 아는 채로 그린다. 그래야 망가진 바이트가 눈에 보인다. */
export function drawBmp(c: HTMLCanvasElement, b: Uint8Array) {
  const g = c.getContext('2d')!, img = g.createImageData(W, H);
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const s = HEAD + ((H - 1 - y) * W + x) * 3, d = (y * W + x) * 4;
      if (s + 2 >= b.length) continue;
      img.data[d] = b[s + 2]; img.data[d + 1] = b[s + 1]; img.data[d + 2] = b[s]; img.data[d + 3] = 255;
    }
  g.putImageData(img, 0, 0);
}

export async function belongings(): Promise<Item[]> {
  const photos = await Promise.all(Object.entries(NAMES).map(async ([key, label]) => {
    const img = new Image();
    img.src = URLS[`./photos/${key}.png`];
    await img.decode();
    const c = document.createElement('canvas');
    c.width = W; c.height = H;
    const g = c.getContext('2d', { willReadFrequently: true })!;
    g.drawImage(img, 0, 0, W, H);
    return { path: `${HOME}Photos\\${key}.bmp`, label, photo: true, data: bmp(g.getImageData(0, 0, W, H)) };
  }));
  const enc = new TextEncoder();
  return [...photos, ...DOCS.map(([n, t]) => ({ path: `${HOME}Documents\\${n}`, label: n, photo: false, data: enc.encode(t) }))];
}

/** 견본은 이 글이 있는 PC에서만 움직인다(samples/guard.h). */
export const MARK: [string, Uint8Array] = [`${HOME}FAKE-PC.txt`, new TextEncoder().encode('This is the Zero-Hour fake PC. Nothing here is real.')];

export const base = (p: string) => p.slice(p.lastIndexOf('\\') + 1);
export function nice(p: string): string {
  if (p.endsWith('\\*')) return nice(p.slice(0, -2)) + ' 폴더';
  const b = base(p), k = b.split('.')[0];
  const name = NAMES[k] ? NAMES[k] + ' 사진' : b.replace(/\.locked$/, '');
  // 이름이 같은 복사본을 원본과 헷갈리지 않게 한다.
  return p.startsWith(HOME) && !/^(Photos|Documents|Desktop)\\|^[^\\]*$/.test(p.slice(HOME.length)) ? `${name} (${base(p.slice(0, p.lastIndexOf('\\')))})` : name;
}
