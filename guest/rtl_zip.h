// 윈도우에 들어 있는 압축(LZNT1)과 검사값. 숨긴 코드를 여기로 푸는 악성코드가 많다.
// 풀기는 진짜 x86 명령으로 해야 범인 찾기가 압축된 바이트에서 풀린 바이트까지 따라갈 수 있다.
#pragma once
enum { LZNT1 = 2, BAD_ZIP = 0xC0000242 };

/** 4096바이트로 풀리는 조각 하나를 푼다. 쓴 길이, 잘못되면 -1 */
static int unzip_piece(u8 *o, u32 cap, const u8 *s, u32 n) {
  u32 w = 0; const u8 *end = s + n;
  while (s < end) {
    u32 flags = *s++;
    for (int i = 0; i < 8 && s < end; i++, flags >>= 1) {
      if (!(flags & 1)) { if (w >= cap) return w; o[w++] = *s++; continue; }
      if (s + 2 > end) return -1;
      // 두 바이트를 "얼마나 뒤로"와 "몇 바이트"로 나누는 자리는 지금까지 푼 길이에 따라 옮겨 간다
      u32 v = s[0] | s[1] << 8, bits = 4; s += 2;
      while (1u << bits < w && bits < 12) bits++;
      u32 back = (v >> 16 - bits) + 1, len = (v & (1u << 16 - bits) - 1) + 3;
      if (back > w) return -1;
      for (; len-- && w < cap; w++) o[w] = o[w - back];
    }
  }
  return w;
}
static u32 unzip(u8 *o, u32 cap, const u8 *s, u32 n, u32 *got, u32 skip) {
  u8 part[4096]; const u8 *end = s + n; u32 w = 0;
  if (n < 2) return BAD_ZIP;
  while (s + 2 <= end && w < cap) {
    u32 h = *(u16 *)s, len = (h & 0xfff) + 1; s += 2;
    if (!h) break;
    if (s + len > end) return BAD_ZIP;
    if (skip >= 4096) { skip -= 4096; s += len; continue; }
    int k = len; const u8 *from = s;
    if (skip) { if (h & 0x8000) { if ((k = unzip_piece(part, 4096, s, len)) < 0) return BAD_ZIP; from = part; } k -= skip; if (k < 0) k = 0; if (k > cap - w) k = cap - w; memcpy(o + w, from + skip, k); skip = 0; }
    else if (h & 0x8000) { if ((k = unzip_piece(o + w, cap - w < 4096 ? cap - w : 4096, s, len)) < 0) return BAD_ZIP; }
    else { if (k > cap - w) k = cap - w; memcpy(o + w, s, k); }
    s += len; w += k;
    if (s + 2 <= end && *(u16 *)s && w & 4095 && w < cap) { u32 z = 4096 - (w & 4095); if (z > cap - w) z = cap - w; memset(o + w, 0, z); w += z; } // 덜 찬 조각 뒤에 더 있으면 0으로 메운다
  }
  if (got) *got = w;
  return 0;
}
static u32 zip_kind(u32 how) { return (how & 255) == LZNT1 ? 0 : (how & 255) < 2 ? BAD_PARAM : 0xC000025F; }
u32 API RtlDecompressBuffer(u32 how, u8 *o, u32 cap, const u8 *s, u32 n, u32 *got) { u32 e = zip_kind(how &= 0xffff); return e ? e : unzip(o, cap, s, n, got, 0); }
u32 API RtlDecompressBufferEx(u32 how, u8 *o, u32 cap, const u8 *s, u32 n, u32 *got, void *room) { return RtlDecompressBuffer(how, o, cap, s, n, got); }
u32 API RtlDecompressFragment(u32 how, u8 *o, u32 cap, const u8 *s, u32 n, u32 at, u32 *got, void *room) { u32 e = zip_kind(how &= 0xffff); return e ? e : unzip(o, cap, s, n, got, at); }
u32 API RtlGetCompressionWorkSpaceSize(u32 how, u32 *a, u32 *b) { u32 e = zip_kind(how &= 0xffff); if (e) return e; *a = 0x8010; *b = 0x1000; return 0; }

/** 같은 세 바이트가 앞에 나온 자리를 표(room)로 찾아 줄인다 */
static u32 zip_piece(u8 *o, u32 cap, const u8 *s, u32 n, u16 *room) {
  u32 w = 0, i = 0; memset(room, 0, 0x2000);
  while (i < n) {
    if (w >= cap) return 0;
    u8 *flag = o + w++; *flag = 0;
    for (int k = 0; k < 8 && i < n; k++) {
      u32 best = 0, back = 0, bits = 4; while (1u << bits < i && bits < 12) bits++;
      if (i + 3 <= n) {
        u32 h = (s[i] * 31 + s[i + 1] * 1021 + s[i + 2] * 271) & 4095, at = room[h]; room[h] = i + 1;
        if (at) { at--; u32 most = (1u << 16 - bits) + 2; while (i + best < n && best < most && s[at + best] == s[i + best]) best++; back = i - at; }
      }
      if (best >= 3) { if (w + 2 > cap) return 0; u32 v = back - 1 << 16 - bits | best - 3; o[w++] = v; o[w++] = v >> 8; *flag |= 1 << k; i += best; }
      else { if (w >= cap) return 0; o[w++] = s[i++]; }
    }
  }
  return w;
}
u32 API RtlCompressBuffer(u32 how, const u8 *s, u32 n, u8 *o, u32 cap, u32 piece, u32 *got, void *room) {
  u32 e = zip_kind(how &= 0xffff), w = 0; if (e) return e;
  for (u32 at = 0; at < n; at += 4096) {
    u32 k = n - at < 4096 ? n - at : 4096, z;
    if (w + 2 > cap) return TOO_SMALL;
    z = zip_piece(o + w + 2, cap - w - 2 < k ? cap - w - 2 : k - 1, s + at, k, room);
    if (z) *(u16 *)(o + w) = 0xb000 | z - 1;
    else { if (w + 2 + k > cap) return TOO_SMALL; *(u16 *)(o + w) = 0x3000 | k - 1; memcpy(o + w + 2, s + at, k); z = k; } // 줄지 않으면 그대로 담는다
    w += 2 + z;
  }
  if (w + 2 <= cap) o[w] = o[w + 1] = 0;
  *got = w;
  return 0;
}
u32 API RtlComputeCrc32(u32 v, const u8 *s, u32 n) { v = ~v; while (n--) { v ^= *s++; for (int i = 0; i < 8; i++) v = v >> 1 ^ (v & 1 ? 0xEDB88320 : 0); } return ~v; }
