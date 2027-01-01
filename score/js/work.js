// 물건을 많이 만들고 버려 쓸어 내기를 여러 번 시키고, 꼬인 스크립트가 흔히 하는 글자 풀기와 정규식, 예외, eval을 섞는다
function Node_(v) { this.v = v; this.next = null; }
var sum = 0, keep = [];
for (var i = 0; i < 30000; i++) { var n = new Node_(i); n.next = { a: [i, i + 1], s: 'x' + i }; if (i % 100 == 0) keep.push(n); sum += n.next.a[1]; }
WScript.Echo('물건', sum, keep.length, keep[7].next.s);
function unlock(s, k) { var r = '', p = s.split(','); for (var i = 0; i < p.length; i++) r += String.fromCharCode(p[i] ^ k.charCodeAt(i % k.length)); return r; }
function lock(s, k) { var r = []; for (var i = 0; i < s.length; i++) r.push(s.charCodeAt(i) ^ k.charCodeAt(i % k.length)); return r.join(','); }
var code = lock('var z = 0; for (var q = 0; q < 50; q++) z += q; WScript.Echo("풀어서 실행", z);', 'key');
eval(unlock(code, 'key'));
var t = ''; for (i = 0; i < 2000; i++) t += i + ' ';
WScript.Echo('정규식', t.match(/\b1\d*9\b/g).length, t.replace(/(\d)(\d)\b/g, '$2$1').length);
function deep(n) { return n ? deep(n - 1) + 1 : 0; }
WScript.Echo('깊이', deep(800)); try { (function f() { f(); })(); } catch (e) { WScript.Echo(e.message, e.number & 65535); }
WScript.Echo([5, 3, 9, 1].sort(function (a, b) { return b - a; }), Math.sqrt(2), 1 / 3, (1e21).toString(), (0.1).toFixed(20), Math.sin(1));
