#!/bin/bash
set -eu
cd "$(dirname "$0")"
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
# Same 32-bit type adaptation as run.sh.
for f in DvdPair.cpp DvdPair.h HitachiBlobs.h; do
    sed -e 's/long long/LONGLONG_KEEP/g' -e 's/\blong\b/int/g' -e 's/LONGLONG_KEEP/long long/g' \
        -e '/_size_check\[/d' "../../$f" > "$OUT/$f"
done
cp backup.cpp fakedrive.cpp "$OUT/"
cd "$OUT"
python3 - <<'PY'
import hashlib, pathlib, re
image = bytearray((i * 17 + i // 1024) % 256 for i in range(0x40000))
image[0x5000:0x6000] = bytes([0x74])*4096
pathlib.Path('synthetic.bin').write_bytes(image)
digest = hashlib.sha1(image[0x6000:0x3E7FC]).digest()
p = pathlib.Path('HitachiBlobs.h')
s, count = re.subn(r'\{ "0046", \{[^}]*\}', '{ "0046", { '+','.join(map(str,digest))+' }',p.read_text())
assert count == 1
p.write_text(s)
PY
g++ -std=c++11 -O1 -o backup backup.cpp
./backup .
