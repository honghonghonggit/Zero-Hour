// 화면 조각을 만드는 작은 도우미. 글자는 언제나 글자로만 넣는다(프로그램이 만든 이름에 태그가 섞여 있어도 안전하게).
export type Kid = Node | string | null | false | undefined | 0 | '';
export function el<K extends keyof HTMLElementTagNameMap>(tag: K, cls = '', ...kids: Kid[]): HTMLElementTagNameMap[K] {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  for (const k of kids) if (k) e.append(k);
  return e;
}
export function button(text: string, cls: string, go: () => void) {
  const b = el('button', cls, text);
  b.addEventListener('click', go);
  return b;
}
