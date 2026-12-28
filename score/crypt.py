"""Wine과 견줄 수 없는 암호를 파이썬 cryptography(OpenSSL)와 맞춰 본다.
python score/crypt.py        # 결과는 results/crypt.json. BITS=64를 주면 64비트로 만들어 돌리고 crypt64.json에 적는다"""
import json, os, pathlib, subprocess, sys, tempfile, warnings

warnings.filterwarnings("ignore")
from cryptography.hazmat.decrepit.ciphers import algorithms as old
from cryptography.hazmat.decrepit.ciphers import modes as oldm
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa, utils
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESCCM

HERE = pathlib.Path(__file__).resolve().parent
LONG = os.environ.get("BITS") == "64"
ok, bad = 0, []


def check(name, good):
    global ok
    if good:
        ok += 1
    else:
        bad.append(name)


def num(b, order="big"):
    return int.from_bytes(b, order)


with tempfile.TemporaryDirectory() as t:
    exe = f"{t}/crypt.exe"
    subprocess.run([("x86_64" if LONG else "i686") + "-w64-mingw32-gcc", "-O2", "-w", str(HERE / "crypt.c"), "-o", exe, "-lbcrypt", "-lcrypt32"], check=True)
    out = subprocess.run([str(HERE.parent / "core/target/release/zh"), "run", exe], capture_output=True, text=True).stdout
rows = [r.split() for r in out.splitlines()]
val = {}
for r in rows:
    val.setdefault(r[0], []).append(bytes.fromhex(r[1]) if len(r) > 1 and r[0] not in ("back", "any") else r[1:] and r[1])
msg = val["msg"][0]
key, iv = msg[100:], msg[60:]


def enc(alg, mode):
    e = Cipher(alg, mode).encryptor()
    return e.update(msg[:48]) + e.finalize()


des = lambda k: old.TripleDES(k * 3)  # 같은 열쇠 셋이면 그냥 DES다
want = {
    "3des-ecb": enc(old.TripleDES(key[:24]), modes.ECB()),
    "des-cbc": enc(des(key[:8]), modes.CBC(iv[:8])),
    "des-ecb": enc(des(key[:8]), modes.ECB()),
    "rc2-cbc": enc(old.RC2(key[:16]), modes.CBC(iv[:8])),
    "rc4": enc(old.ARC4(key[:16]), None),
    "aes-cfb8": enc(algorithms.AES(key[:24]), getattr(modes, "CFB8", None) and modes.CFB8(iv[:16]) or oldm.CFB8(iv[:16])),
}
for k, v in want.items():
    check(k, val[k][0] == v)
for i, n in enumerate((0, 17, 34)):
    check(f"ccm {n}", val["ccm"][i] == AESCCM(msg[:16]).encrypt(msg[20:32], msg[:n], msg[40 : 40 + n]))

for i, h in enumerate((hashes.SHA1(), hashes.SHA256(), hashes.SHA512())):
    b = val["rsa"][i]
    bits, ne, nn, np, nq = (num(b[4 * j : 4 * j + 4], "little") for j in range(1, 6))
    at, part = 24, []
    for n in (ne, nn, np, nq, np, nq, np, nn):
        part.append(num(b[at : at + n]))
        at += n
    e, n, p, q, dp, dq, qi, d = part
    k = rsa.RSAPrivateNumbers(p, q, d, dp, dq, qi, rsa.RSAPublicNumbers(e, n)).private_key()  # 열쇠가 앞뒤가 맞는지도 여기서 본다
    check(f"rsa {bits}", n.bit_length() == bits and at == len(b))
    check(f"oaep {bits}", k.decrypt(val["oaep"][i], padding.OAEP(padding.MGF1(h), h, b"label")) == msg[:40])
    check(f"pkcs1 {bits}", k.decrypt(val["pkcs1"][i], padding.PKCS1v15()) == msg[:40])
    for name, pad in (("sign", padding.PKCS1v15()), ("pss", padding.PSS(padding.MGF1(h), 20))):
        k.public_key().verify(val[name][i], msg[: h.digest_size], pad, utils.Prehashed(h))  # 틀리면 예외
        check(f"{name} {bits}", True)

b = val["capi"][0]
nb = num(b[12:16], "little") // 8
at, part = 20, []
for n in (nb, nb // 2, nb // 2, nb // 2, nb // 2, nb // 2, nb):
    part.append(num(b[at : at + n], "little"))
    at += n
n, p, q, dp, dq, qi, d = part
k = rsa.RSAPrivateNumbers(p, q, d, dp, dq, qi, rsa.RSAPublicNumbers(num(b[16:20], "little"), n)).private_key()
check("SIMPLEBLOB", k.decrypt(val["wrapped"][0][::-1], padding.PKCS1v15()) == val["key"][0])
check("SubjectPublicKeyInfo", serialization.load_der_public_key(val["spki"][0]).public_numbers().n == n)
for name in ("back", "any"):
    for i, v in enumerate(val[name]):
        check(f"{name} {i}", v == "1")
print(f"맞음 {ok}, 틀림 {len(bad)} {bad}")
(HERE.parent / f"results/crypt{'64' * LONG}.json").write_text(json.dumps({"same": ok, "bad": bad}, ensure_ascii=False) + "\n")
sys.exit(bool(bad))
