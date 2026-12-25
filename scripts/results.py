#!/usr/bin/env python3
"""results/의 숫자로 docs/RESULTS.md를 만든다. 손으로 고치지 않는다."""
import json, pathlib
from collections import defaultdict
R = pathlib.Path(__file__).resolve().parent.parent
c, k = (json.loads((R / "results" / f).read_text()) for f in ("checks.json", "culprit.json"))
o = ["# 채점 결과", "", "이 문서는 scripts/results.py가 results/에서 만든다. 다시 재려면 `score/all.sh`.", ""]
def table(head, rows):
    o.extend(["| " + " | ".join(head) + " |", "|" + "---|" * len(head), *("| " + " | ".join(str(x) for x in r) + " |" for r in rows), ""])
o += ["## 1. 가짜 CPU와 실제 CPU", "", "무작위로 만든 명령을 양쪽에서 실행해 레지스터, 플래그, 메모리를 비교했다. 규격에 정해지지 않은 플래그와, 비교용 프로세스가 자기 스택을 두는 높은 주소를 건드리는 명령은 뺐다.", ""]
table(["비교한 명령", "다른 것", "명령 종류"], [[f"{sum(x['같음'] + x['다름'] for x in c['cpu']):,}", sum(x["다름"] for x in c["cpu"]), max(x["명령 종류"] for x in c["cpu"])]])
w = c["win"][0]
o += ["## 2. 가짜 윈도우와 Wine", "", "같은 exe를 양쪽에서 돌려 출력과 종료 코드를 비교했다. 시험 프로그램 4개를 세 가지 최적화로 컴파일했다. 실제 윈도우와 비교한 것은 아니다.", ""]
table(["exe", "같음", "다름"], [[w["같음"] + w["다름"], w["같음"], w["다름"]]])
o += ["## 3. 되감기", "", "앞으로만 간 가짜 PC에서 적어 둔 상태 전체의 지문과, 무작위 순서로 되감아 도착한 상태의 지문을 비교했다.", ""]
table(["견본", "저장 간격", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "가장 오래 걸린 것"],
      [[r["견본"], f"{r['간격']:,}", f"{r['명령']:,}", r["시점"], r["같음"], f"{r['되감기 중앙 ms']}ms", f"{r['되감기 최대 ms']}ms"] for r in c["rewind"]])
o += ["화면에 들어가는 WebAssembly 본체로도 따로 확인했다(Node.js, 파일 내용과 화면에 보이는 상태 비교).", ""]
table(["견본", "실행한 명령", "되감은 시점", "완전히 같음", "되감기 중앙값", "범인 찾기 가장 오래 걸린 것"],
      [[r["name"], f"{r['instructions']:,}", r["points"], r["same"], f"{r['rewind_median_ms']}ms", f"{r['investigate_max_ms']}ms"] for r in c["wasm"]])
L, G = k["lockers"], k["harmless"]
o += ["## 4. 범인 찾기", "", f"잠그는 견본을 암호 6종, 열쇠 3종, 컴파일 방식 6종으로 만들어 {len(L)}개를 돌렸다. 정답(함수 자리와 열쇠 자리)은 심볼 표에서 가져왔고, 가짜 PC에는 심볼을 지운 exe를 넣었다.", ""]
g = defaultdict(lambda: [0] * 4)
for x in L:
    for i, f in enumerate(("writes", "verdict", "func", "keyok")): g[x["key"], x["cipher"]][i] += x[f]
table(["열쇠", "암호", "파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[*a, *b] for a, b in g.items()])
table(["합계: 파일 쓰기", "판정 맞음", "함수 맞음", "열쇠 맞음"], [[sum(b[i] for b in g.values()) for i in range(4)]])
miss = [" + ".join(a) for a, b in g.items() if b[1] < b[0]]
if miss: o += [f"놓친 것: {', '.join(miss)}. 누명을 씌우지 않으려고 간접 증거만 있을 때는 \"잠갔다\"고 하지 않고 \"내용이 바뀌었다\"까지만 말한다.", ""]
o += ["평범한 프로그램에 누명을 씌우는지도 봤다.", ""]
h = defaultdict(lambda: [0, 0])
for x in G: h[x["kind"]][0] += x["writes"]; h[x["kind"]][1] += x["framed"]
table(["평범한 프로그램", "파일 쓰기", "누명"], [[a, *b] for a, b in h.items()])
o += ["견본과 정답을 모두 이 프로젝트에서 만들었다. 실제 악성코드에서도 이만큼 맞는다는 뜻은 아니다."]
(R / "docs/RESULTS.md").write_text("\n".join(o) + "\n")
