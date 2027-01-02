# Zero-Hour 작업 규칙

작업 전에 docs/DESIGN.md를 먼저 읽는다. 결정이 바뀌면 해당 절을 고친다.

- 한국어로 답한다. 요청한 범위만 하고 수정은 최소로 한다.
- main에서 바로 작업한다. 커밋에 Claude를 공동 작성자로 남기지 않는다. 실명을 넣지 않는다.
- "최초"라고 쓰지 않는다. 앞선 것들은 DESIGN.md 2절에 있다.
- 진짜 악성코드를 받거나 올리지 않는다. 견본은 samples/guard.h의 확인을 통과해야만 움직이고, 퍼지거나 숨는 기능을 넣지 않는다.
- 없는 기능은 아는 척하지 않고 이름을 밝히며 멈춘다. 확실하지 않으면 "잠갔다"고 말하지 않는다.
- 본체(core/)에서 실제 시계, 난수, 순서가 정해지지 않은 표의 순회를 결과에 쓰지 않는다. 되감기가 틀어진다.
- 수치는 score/all.sh가 results/에 적고 scripts/results.py가 docs/RESULTS.md를 만든다. 손으로 고치지 않는다.
- core/나 samples/를 고치면 scripts/build.sh로 web/public을 다시 만들고 함께 커밋한다.
- .NET 공개 프로그램의 보지 않는 묶음(results/clr-held*.json, clr-gui-held*.json)은 이름별 결과를 열어 보지 않는다. clr-apps-first.json, clr-held-first.json, clr-gui*-first.json, clr-gui*-base.json은 다시 적지 않는다. cells-first.json도 다시 적지 않고, score/cells.py의 보지 않은 반은 합계만 본다.
- bcl/Shapes.cs는 진짜 표에서 뽑은 겉모양이다. 같은 형식을 손으로 쓰면 그 줄을 지운다.
- bcl/를 고치면 python3 bcl/build.py로 core/assets/bcl.dll을 다시 만들고 score/clr.sh를 돌린다. .NET의 값은 모두 가짜 PC 메모리에 둔다. 실행기 안에 따로 기억하는 것은 저장점에 함께 적는다. 아니면 되감기가 틀어진다.
- guest/를 고치면 guest/build.sh를 먼저 돌린다. 만들어진 DLL(core/assets)도 함께 커밋한다.
- 받은 프로그램은 저장소에 넣지 않는다. score/apps/fetch.py에 주소와 지문만 적는다.
- 안 본 문제(--held)는 고치는 동안 돌리지 않는다. 열어 본 것은 본 문제로 옮긴다.
- 밖으로 보내는 견본은 `.example` 주소만 쓴다. 가짜 인터넷(core/src/win/net.rs)에서 진짜 통신을 부르지 않는다.
- 화면에 나오는 말은 처음 보는 사람도 알 수 있게 쓴다. 문구는 web/src/words.ts.
