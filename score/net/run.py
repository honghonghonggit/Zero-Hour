"""가짜 인터넷 점검. 여러 방법으로 바깥에 말을 거는 프로그램 하나를 가짜 PC에서 돌려, 받은 답이 정답(fake.txt)과 같은지 본다.
BITS=64를 주면 같은 프로그램을 64비트로 만들어 돌린다. 정답은 같다.
인터넷이 이어진 가짜 PC에서는 답이 오고, 끊긴 가짜 PC에서는 어디에도 닿지 않아야 한다."""
import json, os, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).parent
root = here.parent.parent
LONG = os.environ.get("BITS") == "64"
zh = root / "core/target/release/zh"
with tempfile.TemporaryDirectory() as t:
    exe = f"{t}/fake.exe"
    subprocess.run([("x86_64" if LONG else "i686") + "-w64-mingw32-gcc", "-O1", "-w", here / "fake.c", "-o", exe, "-lws2_32", "-lwininet", "-lurlmon", "-liphlpapi"], check=True)
    env = {k: v for k, v in os.environ.items() if k != "ZH_NET"}
    on = subprocess.run([zh, "run", exe], capture_output=True, text=True, env=env | {"ZH_NET": "1"}).stdout
    off = subprocess.run([zh, "events", exe], capture_output=True, text=True, env=env).stdout
if "--write" in sys.argv:
    (here / "fake.txt").write_text(on)
want = (here / "fake.txt").read_text().splitlines()
bad = [(a, b) for a, b in zip(want, on.splitlines()) if a != b]
leak = [w for w in ("연결 ", "보냄 ") if any(l.strip().startswith(w) and "127.0.0.1" not in l for l in off.splitlines())]
r = {"줄": len(want), "다름": len(bad) + abs(len(want) - len(on.splitlines())), "끊었을 때 나간 것": len(leak)}
for a, b in bad[:10]:
    print("정답:", a, "\n결과:", b)
print(json.dumps(r, ensure_ascii=False))
(root / f"results/net{'64' * LONG}.json").write_text(json.dumps(r, ensure_ascii=False) + "\n")
sys.exit(bool(bad or leak))
