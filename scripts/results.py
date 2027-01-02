#!/usr/bin/env python3
"""results/의 숫자로 docs/RESULTS.md를 만든다. 손으로 고치지 않는다."""
import json, pathlib
from collections import defaultdict
R = pathlib.Path(__file__).resolve().parent.parent
load = lambda f: json.loads((R / "results" / f).read_text())
c, k = load("checks.json"), load("culprit.json")
o = ["# 채점 결과", "", "이 문서는 scripts/results.py가 results/에서 만든다. 다시 재려면 `score/all.sh`.", ""]
def table(head, rows):
    o.extend(["| " + " | ".join(head) + " |", "|" + "---|" * len(head), *("| " + " | ".join(str(x) for x in r) + " |" for r in rows), ""])
o += ["## 1. 가짜 CPU와 실제 CPU", "", "무작위로 만든 명령을 양쪽에서 실행해 레지스터, 플래그, 메모리를 비교했다. 규격에 정해지지 않은 플래그와, 비교용 프로세스가 자기 스택을 두는 높은 주소를 건드리는 명령은 뺐다.", ""]
table(["비교한 명령", "다른 것", "명령 종류"], [[f"{sum(x['같음'] + x['다름'] for x in c['cpu']):,}", sum(x["다름"] for x in c["cpu"]), max(x["명령 종류"] for x in c["cpu"])]])
w = c["win"][0]
o += ["## 2. 가짜 윈도우와 Wine", "", f"같은 exe를 양쪽에서 돌려 출력과 종료 코드를 비교했다. 시험 프로그램 {(w['같음'] + w['다름']) // 3}개(파일, 글자, 시스템, 출력, 스레드, 예외, 창, 셸, COM, GDI+, 다른 프로그램 띄우기, 명령 프롬프트, 암호, 통신, 소리, 80비트 실수, 권한, 통로, ntdll의 낮은 층 등)를 세 가지 최적화로 컴파일했다. 실제 윈도우와 비교한 것은 아니다.", ""]
table(["exe", "같음", "다름"], [[w["같음"] + w["다름"], w["같음"], w["다름"]]])
if w["다름"] == 3: o += ["다른 것은 글자 배치 시험(t_usp)의 두 줄이다. 가짜 PC의 답은 다 맞던 4단계 때와 한 글자도 다르지 않고, 채점하는 컴퓨터에 64비트 Wine을 더 깐 뒤로 Wine 쪽 답이 바뀌었다. 64비트에서 다른 것도 같은 두 줄이다.", ""]
x, n = load("crypt.json"), load("net.json")
o += [f"Wine과 견줄 수 없는 암호(무작위가 섞이거나 Wine에 없는 것)는 OpenSSL과 서로 풀어 보게 했다. {x['same'] + len(x['bad'])}가지 가운데 틀린 것 {len(x['bad'])}가지다.", ""]
o += [f"가짜 인터넷은 여러 방법으로 말을 거는 프로그램 하나로 봤다. 받은 답 {n['줄']}줄 가운데 정답과 다른 것 {n['다름']}줄, 인터넷을 끊었을 때 밖에 닿은 것 {n['끊었을 때 나간 것']}번이다.", ""]
o += ["## 3. 실제 프로그램", "", "인터넷에 공개된 32비트 윈도우 프로그램을 고치지 않고 켜서 Wine과 비교했다. 주소와 지문은 score/apps/fetch.py에 있고 프로그램 자체는 저장소에 없다. \"안 본 것\"은 만드는 동안 결과를 열어 보지 않은 것이다.", ""]
count = lambda f: (lambda v: (len(v), sum(x["ok"] for x in v)))(load(f))
(n0, g0), (n1, g1), (h0, a0), (h1, a1) = map(count, ("apps-before.json", "apps.json", "held-before.json", "held.json"))
o += ["명령줄 프로그램: 출력, 종료 코드, 남긴 파일이 모두 Wine과 같아야 \"돌아감\"으로 셌다.", ""]
table(["", "1단계가 끝났을 때", "지금"], [["보면서 고친 것", f"{n0}개 중 {g0}개", f"{n1}개 중 {g1}개"], ["안 본 것", f"{h0}개 중 {a0}개", f"{h1}개 중 {a1}개"]])
if n0 != n1: o += [f"보면서 고친 것이 {n0}개에서 {n1}개로 준 까닭은 문제 셋(luac -l, dd, bc -l)을 빼고 하나(luac -s)를 넣었기 때문이다. luac -l은 메모리 주소를, dd는 걸린 시간을 출력에 섞어 비교할 수 없다.", ""]
g, first = load("gui.json"), [load("gui-first.json"), load("gui-first2.json")]
shown = lambda v: sum(x["가짜 PC 창"] > 0 for x in v.values())
equal = lambda v: sum(x["완전히 같음"] for x in v.values())
o += ["창이 뜨는 프로그램: 켜고 가짜 PC 시각으로 250초 뒤의 창 구성(종류, 번호, 글, 보임, 켜짐)을 Wine과 비교했다. 1단계에서는 창을 띄우는 기능이 없어 하나도 뜨지 않았다.", ""]
table(["전체", "창이 뜸", "창 구성이 Wine과 완전히 같음"], [[len(g), shown(g), equal(g)]])
o += ["처음 보는 프로그램이 얼마나 되는지는 따로 쟀다. 한 번도 돌려 보지 않은 프로그램을 모아 놓고 처음 한 번 돌린 점수를 적은 다음, 못 뜨는 까닭을 고쳤다. 지금 점수는 보면서 고친 뒤의 것이라 처음 보는 프로그램에 대한 점수가 아니다.", ""]
now = lambda v: {n: g[n] for n in v}
table(["", "전체", "처음 돌렸을 때 창이 뜸", "처음에 완전히 같음", "고친 뒤 창이 뜸", "고친 뒤 완전히 같음"], [[f"{i}번째 묶음", len(v), shown(v), equal(v), shown(now(v)), equal(now(v))] for i, v in enumerate(first, 1)])
bad = lambda v: [f"{n}(Wine {x['Wine 창']}, 가짜 PC {x['가짜 PC 창']}, 같음 {x['같은 창']})" for n, x in v.items() if not x["완전히 같음"]]
o += [f"Wine과 다른 것: {', '.join(bad(g))}.", ""]
o += ["### 처음 보는 프로그램", "", "SourceForge의 공개 저장소에서 무작위 순서로 모은 103개다(score/gui/fetch.py). 묶음마다 열어 보기 전에 한 번 돌린 점수를 먼저 적었다. 가 묶음은 3단계 본체로 처음 재고 열어서 고쳤다. 나 묶음은 그 뒤의 본체로 처음 재고(이름을 보지 않고 합계만) 역시 열어서 고쳤다. 다 묶음은 열어 보지 않은 채 다 고친 본체로 한 번만 쟀다. 이때 둘은 본체가 메모리를 13GB까지 써서 꺼졌고 안 뜬 것으로 셌다. 점수를 적은 뒤에 이 결함만 고쳤고 점수는 다시 재지 않았다. 그래서 처음 보는 프로그램에 대한 점수는 \"처음 보는 채로\" 칸이고, 가장 믿을 만한 것은 다 묶음이다.", ""]
wild = {b: {k: load(f"wild-{b}{e}.json") for k, e in v.items()} for b, v in {"a": {"옛": "-first", "뒤": ""}, "b": {"옛": "-old", "처음": "-first", "뒤": ""}, "c": {"옛": "-old", "처음": ""}}.items()}
wine = lambda v: sum(x["Wine 창"] > 0 for x in v.values())
both = lambda v: f"{shown(v)} / {equal(v)}" if v else "-"
table(["묶음", "전체", "Wine에서 뜸", "3단계 본체로", "4단계 본체로, 처음 보는 채로", "열어서 고친 뒤"],
      [[n, len(w["옛"]), wine(w["옛"]), both(w["옛"]), both(w.get("처음")), both(w.get("뒤"))] for n, w in zip(["가", "나", "다"], wild.values())])
o += ["칸의 앞은 창이 뜬 개수, 뒤는 창 구성(종류, 번호, 글, 보임, 켜짐)이 Wine과 완전히 같은 개수다.", ""]
z = load("gl.json")
o += [f"OpenGL로 그리는 장면 {z['장면']}개를 Wine의 그림과 견줬다. 다른 점이 1% 안쪽인 것이 {z['1% 안쪽']}개다.", ""]
u = load("unpack.json"); q = u["공개"]
o += ["### 압축된 exe", "", f"견본 {len({x['견본'] for x in u['견본']})}가지를 UPX로 {len({x['방식'] for x in u['견본']})}가지 방식으로 압축해 {len(u['견본'])}개를 돌렸다. 풀리는 순간을 찾고 그때의 코드가 압축하기 전과 한 바이트까지 같은 것이 {sum(x['ok'] for x in u['견본'])}개, 범인 찾기의 답이 압축하기 전과 같은 것이 {sum(x['culprit'] for x in u['견본'])}개다.", ""]
o += [f"누명도 봤다. 받아 둔 공개 프로그램 {q['전체']}개 가운데 UPX가 \"내가 압축했다\"고 답한 것은 {q['UPX']}개다. 그중 놓친 것 {len(q['놓침'])}개{'(' + ', '.join(q['놓침']) + ')' if q['놓침'] else ''}, 압축하지 않았는데 풀렸다고 한 것 {len(q['UPX가아닌데풀림'])}개{'(' + ', '.join(q['UPX가아닌데풀림']) + ')' if q['UPX가아닌데풀림'] else ''}다.", ""]
p = c["image"][0]
o += [f"화면에 그리는 그림 파일({', '.join(p['형식'])})은 Pillow로 만들어 점 하나까지 견줬다. {p['같음'] + p['다름']}개 가운데 다른 것 {p['다름']}개, 일부러 망가뜨린 파일 {p['망가진_파일']}개를 주었을 때 죽은 것 {p['죽음']}개다.", ""]
o += ["## 4. 되감기", "", "앞으로만 간 가짜 PC에서 적어 둔 상태 전체의 지문과, 무작위 순서로 되감아 도착한 상태의 지문을 비교했다.", ""]
table(["견본", "저장 간격", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "가장 오래 걸린 것"],
      [[r["견본"], f"{r['간격']:,}", f"{r['명령']:,}", r["시점"], r["같음"], f"{r['되감기 중앙 ms']}ms", f"{r['되감기 최대 ms']}ms"] for r in c["rewind"]])
back = sum(r["오가며 같음"] for r in c["rewind"])
o += [f"화면처럼 조금 가고 뒤를 돌아보기를 최대 3,000번 되풀이한 뒤에도 같은 끝에 닿는지 봤다. 견본 {len(c['rewind'])}가지 가운데 {back}가지가 같았다.", ""]
o += ["화면에 들어가는 WebAssembly 본체로도 따로 확인했다(Node.js, 파일 내용과 화면에 보이는 상태 비교).", ""]
table(["견본", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "범인 찾기 가장 오래 걸린 것"],
      [[r["name"], f"{r['instructions']:,}", r["points"], r["same"], f"{r['rewind_median_ms']}ms", f"{r['investigate_max_ms']}ms" if r["verdicts"] else "파일에 쓰지 않음"] for r in c["wasm"]])
o += ["## 5. 그때 막았다면", "", "실행을 고르게 나눈 순간마다 세상을 갈라 그때부터 원래 있던 파일을 지키게 하고 끝까지 돌렸다. 세 가지를 본다. 막은 뒤로 원래 파일이 하나도 더 바뀌지 않았는가, 갈라져 나온 세상이 같은 입력으로 처음부터 따로 살아 본 것과 1비트까지 같은가, 원래 세상은 그대로인가.", ""]
table(["견본", "막아 본 순간", "더 바뀌지 않음", "따로 산 것과 같음", "원래 세상 그대로", "막지 않으면 망가지는 파일", "지킨 파일(일찍 막을 때 → 늦게 막을 때)"],
      [[r["견본"], r["moments"], r["kept"], r["exact"], r["untouched"], r["lost"], f"{r['saved'][0] + r['lost'] - r['files']} → {r['saved'][-1] + r['lost'] - r['files']}"] for r in c["whatif"]])
L, P, G = k["lockers"], k["threads"], k["harmless"]
o += ["## 6. 범인 찾기", "", f"잠그는 견본을 암호 6종, 열쇠 3종, 컴파일 방식 6종으로 만들어 {len(L)}개를 돌렸다. 정답(함수 자리와 열쇠 자리)은 심볼 표에서 가져왔고, 가짜 PC에는 심볼을 지운 exe를 넣었다.", ""]
g = defaultdict(lambda: [0] * 4)
for x in L:
    for i, f in enumerate(("writes", "verdict", "func", "keyok")): g[x["key"], x["cipher"]][i] += x[f]
table(["열쇠", "암호", "파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[*a, *b] for a, b in g.items()])
table(["합계: 파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[sum(b[i] for b in g.values()) for i in range(4)]])
miss = [" + ".join(a) for a, b in g.items() if b[1] < b[0]]
if miss: o += [f"놓친 것: {', '.join(miss)}. 누명을 씌우지 않으려고 간접 증거만 있을 때는 \"잠갔다\"고 하지 않고 \"내용이 바뀌었다\"까지만 말한다.", ""]
o += [f"파일마다 스레드를 하나씩 띄워 한꺼번에 잠그는 견본도 봤다. 파일 쓰기 {sum(x['writes'] for x in P)}번 가운데 판정이 맞은 것이 {sum(x['verdict'] for x in P)}번, 함수와 열쇠까지 맞은 것이 {sum(min(x['func'], x['keyok']) for x in P)}번이다.", ""]
add = lambda v, *f: [sum(x[i] for x in v) for i in f]
def by(v, name): return {a: [x for x in v if x[name] == a] for a in dict.fromkeys(x[name] for x in v)}
o += [f"열쇠를 만든 프로그램이 다른 프로그램에 건네 잠그게 하는 견본도 봤다. 건네는 길 6가지, 암호 6종, 열쇠 3종으로 {len(k['relay'])}개다. 놓친 것은 모두 프로그램에 박힌 열쇠를 쓰는 RC4이고, 위와 같은 까닭이다." if all(x["key"] == "박힌 값" and "RC4" in x["cipher"] for x in k["relay"] if x["verdict"] < x["writes"]) else "열쇠를 만든 프로그램이 다른 프로그램에 건네 잠그게 하는 견본도 봤다.", ""]
table(["건네는 길", "파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[a, *add(v, "writes", "verdict", "func", "keyok")] for a, v in by(k["relay"], "route").items()])
o += ["윈도우의 암호 함수로 잠그는 견본이다. 옛 함수(CryptoAPI)와 새 함수(CNG)를 모두 썼다.", ""]
table(["방식", "파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[a, *add(v, "writes", "verdict", "func", "keyok")] for a, v in by(k["windows"], "way").items()])
o += ["파일은 그대로 두고 내용만 밖으로 보내는 견본이다. 어느 파일이 나갔는지와 어떻게 바꿔 보냈는지를 맞혀야 한다. 인사말이나 파일 크기만 보낸 것을 \"내용이 나갔다\"고 하면 누명이다.", ""]
table(["보내는 길", "내용을 보냄", "파일 맞음", "판정 맞음", "인사말과 크기만 보냄", "누명"], [[a, *add(v, "sends", "file", "verdict", "talk", "framed")] for a, v in by(k["courier"], "way").items()])
o += [f"열쇠를 가짜 서버에서 받아 잠그는 견본은 파일 쓰기 {add(k['served'], 'writes')[0]}번 가운데 판정이 맞은 것이 {add(k['served'], 'verdict')[0]}번, 함수가 맞은 것이 {add(k['served'], 'func')[0]}번, 열쇠가 맞은 것이 {add(k['served'], 'keyok')[0]}번이다.", ""]
o += ["평범한 프로그램에 누명을 씌우는지도 봤다.", ""]
h = defaultdict(lambda: [0, 0])
for x in G: h[x["kind"]][0] += x["writes"]; h[x["kind"]][1] += x["framed"]
table(["평범한 프로그램", "파일 쓰기", "누명"], [[a, *b] for a, b in h.items()])
o += ["견본과 정답을 모두 이 프로젝트에서 만들었다. 실제 악성코드에서도 이만큼 맞는다는 뜻은 아니다."]
y, first64, late, late0, late1 = load("checks64.json"), load("apps64-first.json"), load("apps64.json"), load("new64.json"), load("new64-now.json")
o += ["## 7. 64비트", "", "64비트로 만든 명령, 시험 프로그램, 공개 프로그램으로 1~6의 채점을 되풀이했다.", ""]
table(["비교한 명령", "다른 것", "명령 종류"], [[f"{sum(x['같음'] + x['다름'] for x in y['cpu']):,}", sum(x["다름"] for x in y["cpu"]), max(x["명령 종류"] for x in y["cpu"])]])
w = y["win"][0]
o += [f"Wine과 견준 시험 프로그램 exe {w['같음'] + w['다름']}개 가운데 출력까지 같은 것이 {w['같음']}개다.", ""]
done = lambda v: f"{sum(x['ok'] for x in v)} / {len(v)}"
o += ["공개된 64비트 명령줄 프로그램(C, C++, Go, Rust, Python, Perl 등)이다. 주소와 지문은 score/apps/sha256-64.json에 있다. 출력, 종료 코드, 남긴 파일이 모두 Wine과 같아야 맞은 것으로 셌다. 나중 묶음은 앞 묶음을 다 고친 뒤에 한 번도 돌려 보지 않은 프로그램으로 모아 처음 돌린 점수를 적은 것이다.", ""]
table(["", "처음 돌렸을 때", "지금"], [["보면서 고친 묶음", f"{first64['같음']} / {first64['전체']}", done(late)], ["나중에 모은 묶음", done(late0), done(late1)]])
o += [f"앞 묶음의 전체 수가 다른 까닭은 Wine에서도 돌지 않는 문제 하나(yasm)를 뺐기 때문이다. 처음 점수에는 채점 쪽 잘못(함께 다니는 파일을 덜 받음)으로 틀린 것도 들어 있다. 지금 다른 것: {', '.join(x['app'].split('/')[1] for x in late + late1 if not x['ok'])}. zpaq와 qconvex는 시간이나 무작위 번호를 찍어 돌릴 때마다 출력이 다르다.", ""]
w64 = {b: {k: load(f"wild64-{b}{e}.json") for k, e in v.items()} for b, v in {"a": {"처음": "-first", "뒤": ""}, "b": {"처음": "-first", "뒤": ""}, "c": {"처음": "-first"}}.items()}
o += ["공개된 64비트 창 프로그램이다(목록은 score/gui/wild64-*.txt). 3의 창 프로그램과 같은 방법으로 켜고 창 구성을 Wine과 비교했다. 묶음마다 처음 돌린 점수를 먼저 적었다. 가 묶음은 처음 재고 열어서 고쳤다. 나 묶음은 그 뒤의 본체로 처음 재고 역시 열어서 고쳤다. 다 묶음은 둘을 다 고친 본체로 한 번만 쟀고 열어 보지 않았다. 그 뒤에 C++ 예외 표 하나를 더 읽게 고쳤지만 다 묶음은 다시 재지 않았다. 처음 보는 프로그램에 대한 점수는 다 묶음이 가장 믿을 만하다.", ""]
table(["묶음", "전체", "Wine에서 뜸", "처음 보는 채로", "열어서 고친 뒤"],
      [[n, len(w["처음"]), wine(w["처음"]), both(w["처음"]), both(w.get("뒤"))] for n, w in zip(["가", "나", "다"], w64.values())])
o += ["칸의 앞은 창이 뜬 개수, 뒤는 창 구성이 Wine과 완전히 같은 개수다. Wine에서 창이 안 뜬 프로그램은 가짜 PC에서 떠도 같다고 세지 않는다.", ""]
o += [f"가와 나 묶음에서 Wine과 다른 것: {', '.join(bad(w64['a']['뒤'] | w64['b']['뒤']))}.", ""]
table(["되감기", "저장 간격", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "가장 오래 걸린 것"],
      [[r["견본"], f"{r['간격']:,}", f"{r['명령']:,}", r["시점"], r["같음"], f"{r['되감기 중앙 ms']}ms", f"{r['되감기 최대 ms']}ms"] for r in y["rewind"]])
table(["화면에 들어가는 본체", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "범인 찾기 가장 오래 걸린 것"],
      [[r["name"], f"{r['instructions']:,}", r["points"], r["same"], f"{r['rewind_median_ms']}ms", f"{r['investigate_max_ms']}ms" if r["verdicts"] else "파일에 쓰지 않음"] for r in y["wasm"]])
f = y["whatif"]; u = load("unpack64.json"); q = u["공개"]
o += [f"그때 막았다면: 견본 {len(f)}가지에서 {sum(r['moments'] for r in f)}번 막아 봤다. 막은 뒤로 원래 파일이 더 바뀌지 않은 것이 {sum(r['kept'] for r in f)}번, 따로 산 세상과 같은 것이 {sum(r['exact'] for r in f)}번, 원래 세상이 그대로인 것이 {sum(r['untouched'] for r in f)}번이다.", ""]
c64, n64 = load("crypt64.json"), load("net64.json")
o += [f"암호 함수를 OpenSSL과 맞춰 본 것은 {c64['same'] + len(c64['bad'])}가지 가운데 {c64['same']}가지가 같고, 가짜 인터넷에 말을 거는 프로그램은 {n64['줄']}줄 가운데 다른 것이 {n64['다름']}줄, 인터넷을 끊었을 때 나간 것이 {n64['끊었을 때 나간 것']}개다.", ""]
o += [f"UPX로 압축한 견본 {len(u['견본'])}개 가운데 풀린 순간의 코드가 원본과 한 바이트까지 같은 것이 {sum(x['ok'] for x in u['견본'])}개, 범인 찾기의 답이 압축 전과 같은 것이 {sum(x['culprit'] for x in u['견본'])}개다. 공개 프로그램 {q['전체']}개 가운데 UPX가 압축했다고 답한 것은 {q['UPX']}개이고, 그 밖에 풀렸다고 한 것은 {len(q['UPX가아닌데풀림'])}개({', '.join(q['UPX가아닌데풀림'])})다. 이것은 누명이 아니었다. 이 프로그램이 꺼내 쓰는 bass.dll의 구역 이름이 petite이고, petite는 UPX와 다른 압축 프로그램이다. 돌면서 메모리에 코드를 만들었다고 한 것은 {len(q['메모리에만든코드'])}개다.", ""]
o += ["범인 찾기는 6과 같은 견본을 64비트로 만들어 쟀다. 처음 점수를 먼저 적고 고쳤다.", ""]
K = {"처음": load("culprit64-first.json"), "지금": load("culprit64.json")}
names = {"lockers": "잠그는 견본", "threads": "스레드 여럿", "relay": "열쇠를 건네는 견본", "windows": "윈도우 암호 함수", "served": "서버에서 받은 열쇠"}
sums = {w: {n: add(v[n], "writes", "verdict", "func", "keyok") for n in names} for w, v in K.items()}
table(["견본", "파일 쓰기", "판정 맞음(처음 → 지금)", "함수 맞음", "열쇠 맞음", "32비트의 지금(판정, 함수, 열쇠)"],
      [[t, sums["지금"][n][0], *(f"{sums['처음'][n][i]} → {sums['지금'][n][i]}" for i in (1, 2, 3)), ", ".join(map(str, add(k[n], "verdict", "func", "keyok"))) + f" / {add(k[n], 'writes')[0]}"] for n, t in names.items()])
odd = {(x["key"], x["cipher"]) for n in ("lockers", "threads", "relay") for x in K["지금"][n] if min(x["verdict"], x["func"], x["keyok"]) < x["writes"]}
o += [f"지금 놓친 것은 모두 {', '.join(' + '.join(a) for a in sorted(odd))}이다. 처음에는 이것을 컴파일 방식에 따라 \"내용이 뒤섞였다\"고도 하고 \"바뀌었다\"고도 했는데, 그렇게 말한 근거가 틀렸다. 컴파일러가 여러 칸을 한꺼번에 계산하려고 만들어 둔 상수를 박힌 열쇠로 잘못 본 것이다. 그것을 고치자 32비트와 똑같이 \"바뀌었다\"까지만 말하게 되어 점수는 내려갔다. 평범한 프로그램에 누명을 씌운 것도 같은 까닭이었다.", ""]
fr = {w: (add(v["harmless"], "writes", "framed"), add(v["courier"], "sends", "file", "verdict", "talk", "framed")) for w, v in K.items()}
o += [f"평범한 프로그램의 파일 쓰기 {fr['지금'][0][0]}번 가운데 누명은 처음에 {fr['처음'][0][1]}번이었고 지금은 {fr['지금'][0][1]}번이다. 내용을 밖으로 보내는 견본은 {fr['지금'][1][0]}번 가운데 파일이 맞은 것이 {fr['지금'][1][1]}번, 판정이 맞은 것이 {fr['지금'][1][2]}번이고, 인사말과 크기만 보낸 {fr['지금'][1][3]}번에 누명은 {fr['지금'][1][4]}번이다.", ""]
d = load("disasm.json")
o += ["### 화면에 보이는 명령 글자", "", "범인 화면에는 파일을 망가뜨린 명령이 글자로 나온다. 받아 둔 프로그램의 명령을 이 글자로 바꾸어 binutils의 objdump와 견줬다. 표기만 다른 것은 한 모양으로 맞췄다. 코드 사이에 섞인 자료도 명령으로 읽으므로 실제로는 실행되지 않는 것이 들어 있다.", ""]
table(["", "프로그램", "견준 명령", "다른 것", "가짜 CPU가 모르는 명령"], [[a, x["프로그램"], f"{x['같음'] + x['다름']:,}", x["다름"], f"{x['모르는 명령']:,}"] for a, x in d.items()])
clr, cr = load("clr.json"), load("clr-rewind.json")
press = [[clr.pop(f"{n}{b}") for n in ("w_input", "w_draw", "w_parts", "w_mdi")] for b in (86, 64)]  # mono가 아니라 손으로 확인한 답과 견준 것
o += ["## 8. .NET", "", f"C#으로 쓴 시험 프로그램 {len(clr)}개를 컴파일해 같은 exe를 mono 6.8과 가짜 PC에서 돌렸다. 출력과 종료 코드가 모두 같은 것이 {sum(x['pass'] for x in clr.values())}개, 줄로는 {sum(x['lines'] for x in clr.values()):,}줄 가운데 {sum(x['same'] for x in clr.values()):,}줄이다. 시험은 고치면서 맞춘 것이라 처음 보는 프로그램의 점수가 아니다. 공개된 프로그램의 점수는 이 절 끝에 따로 있다. 진짜 윈도우의 .NET Framework와 견준 것도 아니다.", ""]
names = dict(vb="비주얼 베이직 함수(.NET 8의 답과 견줌)", basic="기본 문법", collect="모음", crash="받지 않은 예외", deep="깊은 부름과 겹친 예외", file="파일", generic="제네릭", input="인자와 표준 입력", more="드물게 쓰는 기능", number="수와 글자 바꾸기", reflect="리플렉션", side="곁의 dll", text="글자", thread="스레드와 async", unsafe="포인터와 P/Invoke", x64="64비트로 못박은 exe", x86="32비트로 못박은 exe", bigint="큰 수와 복소수", binary="BinaryFormatter", codedom="CodeDom", component="형식 바꾸기와 자료 파일", concurrent="동시 모음과 작업", config="설정 파일", crypto="암호", dynamic="dynamic", draw="그리기의 값", emit="실행 중 코드 만들기", expr="식 나무", linqxml="LINQ to XML", net="통신", regex="정규식", registry="레지스트리와 프로세스", uri="주소", wincontrol="창 부품의 속성", winform="창의 사건 차례", wlist="목록과 나무", wbind="자료 잇기", wlay="탭과 자동 배치", wbar="메뉴와 도구 모음", wmisc="숫자·날짜·서식 글 등", wgrid="표", xml="XML", xmlser="XML 직렬화", xslt="XSLT", zip="압축")
table(["시험", "줄", "같은 줄"], [[names[n[2:]], x["lines"], x["same"]] for n, x in clr.items()])
pic = load("clr-draw.json")
kind = dict(caps="선 끝 모양", icons="아이콘과 여러 줄 글자", lines="선과 점선", smooth="다듬은 도형", rough="다듬지 않은 도형", gradient="색이 바뀌는 칠", hatch="무늬 칠", curves="곡선", move="돌리고 늘리기", clip="오려 그리기", image="그림 늘리기와 자르기", text="글자", outline="글자의 테두리", box="칸 안에 그리기와 단위")
o += [f"같은 프로그램이 240×180점짜리 그림 {len(pic)}장을 그리게 하고, 색이 거의 같은(색마다 차이 8 이하) 점의 비율을 쟀다. 흰 바탕도 함께 센 값이다. 90%가 넘는 것이 {sum(v > 90 for v in pic.values())}장이다. 낮은 넷은 까닭이 있다. 아이콘 그림과 글꼴이 서로 다르고, 무늬는 시작하는 자리가 다르고, 테두리와 칸 장면에는 mono가 아직 만들지 않은 기능이 들어 있다.", ""]
table(["그림", "거의 같은 점"], [[kind[n], f"{v}%"] for n, v in pic.items()])
o += [f"창에 마우스와 글쇠를 넣는 시험은 mono에 똑같이 넣을 길이 없어 손으로 확인한 답과 견줬다. 32비트에서 {sum(x['same'] for x in press[0])}/{sum(x['lines'] for x in press[0])}줄, 64비트에서 {sum(x['same'] for x in press[1])}/{sum(x['lines'] for x in press[1])}줄이 같다.", ""]
table(["되감기", "저장 간격", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "가장 오래 걸린 것"],
      [[r["견본"], f"{r['간격']:,}", f"{r['명령']:,}", r["시점"], r["같음"], f"{r['되감기 중앙 ms']}ms", f"{r['되감기 최대 ms']}ms"] for r in cr["rewind"]])
f = cr["whatif"][0]
o += [f"화면에 들어가는 본체로는 시험 {len(cr['wasm'])}개를 {sum(r['points'] for r in cr['wasm'])}시점으로 되감아 {sum(r['same'] for r in cr['wasm'])}시점이 같았다. 파일 시험을 {f['moments']}개 순간에서 막아 본 것은 {f['exact']}번이 따로 산 세상과 같았다.", ""]
A = {n: load(n + ".json") for n in ("clr-apps-first", "clr-apps", "clr-held-first", "clr-held")}
def prog(rows):
    d = {}
    for r in rows: d.setdefault(r["app"], []).append(r["ok"])
    return f"{sum(all(v) for v in d.values())} / {len(d)}"
o += ["### 공개된 .NET 명령줄 프로그램", "", "NuGet에 공개된 프로그램과 mono에 딸린 도구를 같은 인자로 mono와 가짜 PC에서 돌렸다. 출력, 종료 코드, 남긴 파일이 모두 같아야 돌아간 것이다. 셋 중 하나쯤은 이름으로 떼어 두고, 고치는 동안 무엇이 왜 안 되는지 보지 않고 합계만 봤다.", ""]
table(["묶음", "문제(처음 → 지금)", "모든 문제가 맞은 프로그램(처음 → 지금)"], [[t, f"{sum(r['ok'] for r in A[k + '-first'])} → {sum(r['ok'] for r in A[k])} / {len(A[k])}", f"{prog(A[k + '-first'])} → {prog(A[k])}"] for t, k in (("보면서 고친 것", "clr-apps"), ("보지 않은 것", "clr-held"))])
o += ["한 프로그램을 여러 인자로 돌린 것이 문제 여러 개다. 점수를 처음 잰 뒤에 채점 방법을 하나 바꿨다. 가짜 PC의 시계가 12월 25일에 서 있어, 요일부터 적는 긴 날짜는 양쪽 다 가리고 견준다. 틀린 것 가운데 일부는 우리 답이 맞을 수도 있다. WiX 도구는 제 버전 번호를 찍는데 mono가 그 자리를 비워 두어 다르다고 나온다.", ""]
G = {k: load(f"clr-gui{k}.json") for k in ("-first", "-held-first", "-base", "-held-base", "", "-held")}
up = lambda k: sum(r["떴다"] for r in G[k].values())
tot = lambda k, c: sum(r[c] for r in G[k].values())
o += ["### 공개된 .NET 창 프로그램", "", f"SourceForge에 공개된 꾸러미 가운데 .NET으로 만든 창 프로그램 {len(G[''])+len(G['-held'])}개를 찾아 모두 문제로 삼았다. {len(G[''])}개는 보면서 고쳤고, {len(G['-held'])}개는 떼어 두고 합계만 봤다. 떴다는 것은 창이 보이고, 받지 않은 예외로 끝나거나 오류 알림창이 먼저 나오지 않았다는 뜻이다. 모든 기능이 된다는 뜻은 아니다.", ""]
table(["묶음", "고치기 전에 뜬 것", "지금 뜬 것", "mono에서 창이 나온 것", "화면 구성이 mono와 같은 줄"], [[t, f"{up(k + '-base')} / {len(G[k])}", f"{up(k)} / {len(G[k])}", sum(r["mono 줄"] > 0 for r in G[k].values()), f"{tot(k, '같은 줄')} / {tot(k, 'mono 줄')}"] for t, k in (("보면서 고친 것", ""), ("보지 않은 것", "-held"))])
o += [f"화면 구성은 창 안의 부품마다 종류, 글, 보임, 켜짐을 한 줄로 적은 것이다. mono도 윈도우가 아니라서 여러 프로그램이 뜨지 않는다. 맨 처음 기록(clr-gui-first.json)은 {up('-first')}개와 {up('-held-first')}개인데, 점수를 적게 주는 채점기의 실수가 있었고 재는 도구를 위해 본체도 조금 고친 뒤였다. 그래서 그 기록은 그대로 두고, 아무것도 고치지 않은 본체를 바로잡은 채점기로 다시 재어 표의 '고치기 전'으로 삼았다. 그 본체에서는 화면 구성을 뽑는 도구가 돌지 않아 뜬 것만 견준다.", ""]
cn = load("culprit-net.json")
S, F = cn["sources"], cn["flips"]
n = lambda v, k: sum(x[k] for x in v)
o += ["### .NET 프로그램의 범인 찾기", "", f"사진과 문서를 {len(F)}가지 방법으로 바꿔 쓰거나 보내는 직접 만든 견본(samples/Net.cs)을 mcs 두 방식과 csc로, 32비트와 64비트로 컴파일해 {len(S)}개를 돌렸다. 원본이 있는 결과 {n(S, 'outs')}개 가운데 {n(S, 'found')}개에서 재료가 된 파일을 빠짐없이 찾았고, 쓰기와 보내기 {n(S, 'writes')}번 가운데 엉뚱한 파일을 댄 것은 {n(S, 'wrong')}번이다.", "",
      f"이 가운데 {len({x['way'] for x in S if x['lock']})}가지는 잠그는 것이다. 잠근 쓰기마다 세 가지를 물었다. 견본을 만든 사람이 아는 답과 맞은 수다.", ""]
bad = [x for x in S if x["lock"]]
by = lambda f: [str(n([x for x in bad if f(x)], k)) + " / " + str(n([x for x in bad if f(x)], "mixed")) for k in ("verdict", "name", "key")]
FILE = "다른 파일을 열쇠로"
table(["잠그는 방법", "잠갔다고 함", "범인 함수 이름", "열쇠가 난 곳"], [["난수, 시계, 서버, 박아 둔 값이 열쇠", *by(lambda x: x["way"] != FILE)], ["다른 파일의 내용이 열쇠", *by(lambda x: x["way"] == FILE)]])
o += [f"멀쩡한 견본이 쓰거나 보낸 {n([x for x in S if not x['lock']], 'writes')}번 가운데 잠갔다고 잘못 말한 것은 {n([x for x in S if not x['lock']], 'accused')}번이다. 다른 파일을 열쇠로 쓴 것은 두 파일이 모두 재료라는 데까지만 말하고 잠갔다고 하지 않는다. 두 파일을 합치거나 견주는 멀쩡한 프로그램과 가릴 수 없기 때문이다.", "",
      "짚은 자리가 맞는지는 원본의 한 바이트를 뒤집고 처음부터 다시 돌려 확인했다. 짚은 바이트를 뒤집으면 결과가 달라져야 하고, 짚지 않은 바이트를 뒤집으면 그대로여야 한다.", ""]
def flips(rows): return [f"{n(rows, 'real')} / {n(rows, 'claimed')}", f"{n(rows, 'moved')} / {n(rows, 'other')}"]
lock = {x["way"] for x in S if x["lock"]}
table(["견본", "짚은 바이트를 뒤집자 달라진 쓰기", "짚지 않은 바이트를 뒤집자 달라진 쓰기"], [["잠그는 것", *flips([x for x in F if x["way"] in lock])], ["멀쩡한 것과 보내는 것", *flips([x for x in F if x["way"] not in lock])]])
o += ["멀쩡한 것에서 어긋난 까닭은 둘이다. 뒤집어도 결과가 같은 값으로 뭉개지는 바이트(글자로 읽을 수 없는 값, 표에서 같은 밝기가 되는 점, 반올림)가 있고, 압축, 줄 나누기, 개수 세기는 값이 갈림길만 정하고 내용으로 옮겨지지 않는 바이트가 있다. 뒤의 것은 재료로 치지 않는다(DESIGN.md 4.18절). 견본은 만들면서 고치는 데에도 썼으므로 처음 보는 프로그램에서의 점수는 아니다.", ""]
pb, real = load("probe.json"), load("probe-real.json")
ok = lambda v: f"{sum(r['ok'] for r in v)} / {len(v)}"
o += ["## 9. 분석 중인지 확인한 것 알아채기", "", "확인하는 방법 하나씩을 담은 작은 시험 프로그램(score/probe/)을 C는 32비트와 64비트, 최적화 두 가지로, C#은 32비트와 64비트로 만들어 돌렸다. 그 방법 하나만 정확히 적혀야 맞은 것이다. 보통 일(CPU의 재주 묻기, 짧게 여러 번 잠들기, 걸린 시간 재기)에서는 아무것도 적히지 않아야 한다. 시험은 만들면서 맞춘 것이라 처음 보는 방법의 점수가 아니다.", ""]
table(["갈래", "확인하는 방법", "알아챈 것"], [[g, len({(r["lang"], r["way"]) for r in v}), ok(v)] for g in dict.fromkeys(r["want"][1] for r in pb if r["want"]) for v in [[r for r in pb if r["want"] and r["want"][1] == g]]] + [["보통 일(적히지 않아야 함)", len({(r["lang"], r["way"]) for r in pb if not r["want"]}), ok([r for r in pb if not r["want"]])]])
o += ["공개된 멀쩡한 프로그램에도 돌려, 엉뚱하게 의심하는지 봤다. \"확인\"은 보통 프로그램이 좀처럼 하지 않는 것이고, \"흔한 확인\"은 메모리 크기나 사용자 이름처럼 누구나 묻는 것이라 화면에서 접어 둔다.", ""]
table(["묶음", "프로그램", "확인이 적힌 것", "흔한 확인이 적힌 것"], [[r["set"], r["programs"], len({h[0] for h in r["hits"]}), r["usual"]] for r in real])
o += ["확인이 적힌 것은 " + ", ".join(f"{a}({w})" for r in real for a, _, w in r["hits"]) + "이다. 짐작이 아니라 그 명령이나 함수가 프로그램 안에서 실제로 실행된 순간에 적은 것이다. 다만 숨으려는 것이 아니라 제 할 일(성능 재기, 쉬는 시간 알리기)이다. 그래서 화면은 확인했다는 것만으로 나쁜 프로그램이라고 말하지 않는다. 실제 악성코드로는 재지 않았다.", ""]
tw, tr = load("twice.json"), load("twice-real.json")
lab = [x for x in tw if x["way"] != "견본"]
o += ["## 10. 답을 바꿔 다시 돌려 얌전한 척 알아보기", "", "분석 중인 것 같으면 인사만 하고 끝나는 작은 시험 프로그램(score/probe/pose.c, Pose.cs)을 C는 32비트와 64비트, 최적화 두 가지로, C#은 32비트와 64비트로 만들었다. 평소의 답, 사람이 쓰는 PC의 답, 분석하는 PC의 답으로 한 번씩 돌려 견준다. 숨겼다는 판정, 숨은 까닭, 망가진 파일의 수, 원래 세상이 그대로인 것이 모두 맞아야 맞은 것이다.", ""]
KIND = {"Posed": "사람의 흔적이 없어서 숨음", "Shy": "분석 도구를 보고 숨음"}
table(["결과를 가른 답", "종류", "알아본 것"], [[" + ".join(w), KIND[v], ok([x for x in lab if (x["want"], tuple(x["why"])) == (v, w)])] for v, w in dict.fromkeys((x["want"], tuple(x["why"])) for x in lab if x["want"] != "Same")] + [["숨기지 않음", "늘 같아야 함", ok([x for x in lab if x["want"] == "Same"])]])
o += [f"첫 화면의 견본 {len(tw) - len(lab)}개도 {ok([x for x in tw if x['way'] == '견본'])} 맞았다. 숨는 것은 오늘의 운세 하나다. 나머지는 망가뜨리든 아니든 답과 상관없이 같은 일을 해야 한다. 창 견본은 단추를 누르지 않은 채로 견줬다.", "", "공개된 멀쩡한 프로그램에도 돌려, 엉뚱하게 의심하는지 봤다.", ""]
N = lambda r, k: r["count"].get(k, 0)
table(["묶음", "프로그램", "세 번 모두 같음", "숨겼다고 함", "조금 달라짐", "너무 오래 걸려 건너뜀"], [[r["set"], r["programs"], N(r, "Same"), N(r, "Posed") + N(r, "Shy"), N(r, "Other"), N(r, "건너뜀")] for r in tr])
o += ["숨겼다고 한 것은 " + ", ".join(f"{h[0]}({h[2]})" for r in tr for h in r["hits"] if h[1] in ("Posed", "Shy")) + "이다. AutoIt으로 만든 프로그램으로, 디버거가 있다고 답하면 평소에 하던 일을 정말로 하지 않는다. 잘못 본 것은 아니지만 나쁜 프로그램도 아니다. 그래서 화면도 이것만으로 나쁘다고 하지 않는다.", "",
      "시험 프로그램도 견본도 직접 만든 것이라, 진짜 악성코드에서 얼마나 통하는지는 모른다. 바꾸지 않는 답(날짜, 회사 이름, 서버의 허락)을 보고 숨는 것은 못 찾는다.", ""]
jf, js, jp = load("js-first.json"), load("js.json"), load("js-pc.json")
both = lambda v: f"{v['seen'][0] + v['held'][0]:,} / {v['seen'][1] + v['held'][1]:,}"
half = lambda v: f"{v[0]:,} / {v[1]:,}"
o += ["## 11. 자바스크립트 파일(.js)의 말", "", "공개된 언어 시험으로 쟀다(받는 법은 RUN.md). 파일 이름의 해시로 반을 갈라, 고치는 동안에는 앞 반만 이름과 까닭을 봤다. 나머지 반은 합계만 쟀다. 엄격 모드를 쓰는 시험 " + f"{js['skip']['strict']}개와 2015년 뒤의 기능이 있어야 하는 시험 {js['skip']['features']}개는 뺐다. JScript에는 둘 다 없다.", ""]
table(["시험", "처음 점수", "지금", "그중 보지 않은 반"], [[t, both(jf[k]), both(js[k]), half(js[k]["held"])] for k, t in (("5.1", "test262(ECMAScript 5.1)의 말 부분"), ("lib", "test262의 기본 기능 가운데 5.1판부터 있던 것"), ("old", "모질라의 옛 시험 ecma, ecma_2, ecma_3"))])
o += ["모질라의 옛 시험에서 틀린 것은 본 반에서는 대부분 모질라 브라우저에만 있는 것(__proto__, 오류 글의 문구)이나 2015년 뒤에 규칙이 바뀐 것을 묻는 시험이었다. 보지 않은 반의 까닭은 모른다. 이 시험들은 5.1판의 말을 재는 것이지, 옛 JScript만의 버릇이나 윈도우 기능을 재는 것은 아니다.", "",
      f"위 점수는 같은 소스를 리눅스에서 컴파일해 잰 것이다. 가짜 PC 안에서도 같은지 보려고 고르게 뽑은 {jp['all']}개를 가짜 PC에서 다시 돌려 출력과 끝난 값을 견줬다. {jp['same']}개가 글자까지 같았고, {jp['timeout']}개는 25초 안에 끝나지 않아 견주지 못했다.", ""]
cj, jh = load("culprit-js.json"), load("js-host.json")
S, F = cj["sources"], cj["flips"]
bad, good = [x for x in S if x["lock"]], [x for x in S if not x["lock"]]
if o[-1]: o.append("")
o += ["### 스크립트가 쓰는 윈도우 기능과 범인 찾기", "", f"파일, 폴더, 사전, 레지스트리, 프로그램 실행 같은 윈도우 기능은 시험 스크립트(score/js/host.js)의 {jh['all']}줄로 확인한다. {jh['same']}줄이 답과 같다. 답은 알려진 설명을 보고 손으로 확인한 것이고, Wine의 cscript가 할 수 있는 것은 Wine과도 견줬다. 진짜 윈도우와 견준 것은 아니다.", "",
      f"사진과 문서를 {len(S)}가지 방법으로 다루는 직접 만든 스크립트(samples/js/ways.js)를 돌렸다. 잠그는 것이 {len(bad)}가지, 멀쩡한 것이 {len(good)}가지다. 잠근 쓰기마다 네 가지를 물었다.", ""]
table(["잠갔다고 함", "범인 함수 이름", "섞은 줄", "열쇠가 난 곳", "멀쩡한 쓰기에 누명"], [[*[f"{n(bad, k)} / {n(bad, 'mixed')}" for k in ("verdict", "name", "line", "key")], f"{n(good, 'accused')} / {n(good, 'writes')}"]])
o += [f"원본이 있는 결과 {n(S, 'outs')}개 가운데 {n(S, 'found')}개에서 원본 파일을 빠짐없이 짚었고, 엉뚱한 파일을 짚은 쓰기는 {n(S, 'wrong')}번이다. 원본의 한 바이트를 뒤집고 다시 돌려 보니, 짚은 바이트를 뒤집었을 때 달라진 쓰기가 {n(F, 'real')} / {n(F, 'claimed')}, 짚지 않은 바이트를 뒤집었을 때 달라진 쓰기가 {n(F, 'moved')} / {n(F, 'other')}다. 짚었는데 그대로인 것은 줄마다 번호를 붙이는 스크립트에서 나왔다. 난수로 채운 사진을 한국어 글로 읽다 보니, 글자가 될 수 없는 바이트는 무엇이든 같은 물음표로 뭉개지기 때문이다.",
      "방법도 정답도 직접 만든 것이라, 글자를 알아보기 어렵게 꼬아 둔 진짜 악성 스크립트에서 얼마나 통하는지는 모른다.", ""]
vf, vb = load("vba-first.json")["libreoffice"], load("vba.json")
vl, vw, vo, vx = vb["libreoffice"], vb["own"], vb["office"], vb["files"]
o += ["## 12. 엑셀 매크로(VBA)", "", f"매크로 꺼내기: 아파치 POI의 시험 파일 가운데 매크로가 든 {vx['files']}개에서 꺼낸 모듈 {vx['modules']}개를 olevba가 꺼낸 것과 견줬다. {vx['same']}개의 글이 같다. 같은 꾸러미의 엑셀 파일 {vb['opened'][1]}개를 가짜 PC에서 열어 보니 {vb['opened'][0]}개가 죽지 않고 엑셀 창을 띄웠다. 대부분은 저절로 도는 매크로가 없는 파일이라, 열다가 탈이 나지 않는다는 뜻일 뿐이다.", "",
      "매크로 말: 리브레오피스의 VBA 시험으로 쟀다. 파일 이름의 해시로 반을 갈라, 고치는 동안에는 앞 반만 이름과 까닭을 봤다.", ""]
table(["시험", "처음 점수", "지금"], [["본 반", half(vf["seen"]), half(vl["seen"])], ["보지 않은 반", half(vf["held"]), half(vl["held"])]])
o += ["처음에는 리브레오피스 스스로도 돌리지 않는 시험까지 넣었고 지금은 뺐다. 그래서 전체 개수가 다르다. 본 반에서 남은 것은 리브레오피스에만 있는 기능을 쓰거나, VBA에서는 오류인 것을 된다고 보는 시험과, 윈도우 함수가 있어야 해서 리눅스에서는 돌 수 없는 시험이다. 보지 않은 반의 까닭은 모른다.", "",
      f"직접 만든 시험은 함수 {vw['functions']}개, 값 {vw['values']}개다. 리눅스에서 {vw['linux']}개, 가짜 PC 안에서 {vw['pc']}개가 적어 둔 답과 같다. 이 답을 믿을 수 있는지 보려고 {vo['lines']}줄을 리브레오피스에도 시켰다. {vo['same']}줄이 글자까지 같고, {vo['differ']}줄이 다르고, {vo['no_answer']}줄은 리브레오피스가 답을 못 냈다. 다른 줄은 날짜를 적는 모양이나 반올림처럼 리브레오피스가 VBA와 다른 것인지 마이크로소프트의 설명으로 하나씩 봤고, 그러면서 우리 쪽 잘못을 고쳤다. 진짜 엑셀과 견준 것은 아니다.", "",
      f"매크로가 쓰는 윈도우 기능(파일 읽고 쓰기, 지우기, 프로그램 실행, 레지스트리, 물건 만들기, Declare로 부르는 윈도우 함수)은 시험 매크로(score/vba/host.bas)의 {vb['host'][1]}가지 가운데 {vb['host'][0]}가지가 답과 같다. 통신은 가짜 인터넷으로 보내는 것만 확인했다.", ""]
cf, cb, cw = load("cells-first.json"), load("cells.json"), load("cells-window.json")
o += ["## 13. 엑셀 칸과 계산식", "", f"아파치 POI의 시험 파일 {cb['seen']['files'] + cb['held']['files']}개를 이름의 해시로 반으로 갈라, 고치는 동안에는 앞 반만 이름과 까닭을 봤다. 계산식의 답은 진짜 엑셀이 파일에 저장해 둔 값이고, 칸의 값과 식은 openpyxl과 xlrd가 읽은 것이다.", ""]
frac = lambda d, a, b: f"{d[a]:,} / {d[b]:,}"
table(["", "본 반: 처음", "본 반: 지금", "보지 않은 반: 처음", "보지 않은 반: 지금"], [[w, *(frac(d[h], a, b) for h in ("seen", "held") for d in (cf, cb))] for w, a, b in (("다시 셈한 답이 같은 식", "right", "formulas"), ("읽은 값이 같은 칸", "same", "cells"), ("모든 칸이 같은 파일", "whole", "opened"))])
o += [f"견준 것은 파이썬 도구가 연 파일뿐이다. 못 연 나머지는 세지 않았다. 답이 다른 식은 본 반에 {cb['seen']['wrong']}개, 보지 않은 반에 {cb['held']['wrong']}개, 모르는 함수나 기능이 든 식은 {cb['seen']['unknown']}개와 {cb['held']['unknown']}개다. 지금 시각이나 난수를 쓰는 식은 뺐다. 처음 점수와 지금의 전체 개수가 다른 것은 처음에는 본 반의 파일 둘이 다시 셈하다 죽어 세지 못했기 때문이다.", "",
      f"여섯 개마다 하나씩 골라 가짜 PC에서 엑셀 창까지 띄워 봤다. 본 반은 {cw['seen']['files']}개 가운데 {cw['seen']['window']}개, 보지 않은 반은 {cw['held']['files']}개 가운데 {cw['held']['window']}개가 가짜 시계로 1분 안에 떴다.", ""]
o.pop()
(R / "docs/RESULTS.md").write_text("\n".join(o) + "\n")
