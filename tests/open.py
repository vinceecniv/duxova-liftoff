"""Open encrypted answers with other software than made them. Usage: open.py FILE CODE"""
import base64, hashlib, json, sys
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
data = open(sys.argv[1], "rb").read().removeprefix(b"DUXOVA-ANSWERS\n").rstrip(b"\0")
sealed = {k: base64.b64decode(v) for k, v in json.loads(data)["sealed"].items() if k != "how"}
key = hashlib.scrypt(sys.argv[2].encode(), salt=sealed["salt"], n=1 << 17, r=8, p=1, maxmem=1 << 28, dklen=32)
sys.stdout.buffer.write(AESGCM(key).decrypt(sealed["nonce"], sealed["data"], b"duxova-answers-1"))
