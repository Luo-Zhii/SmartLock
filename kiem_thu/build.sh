#!/bin/sh
# build.sh <sketch.ino> <file-chạy> ["chuỗi-cũ=>chuỗi-mới;;..."]
# Chèn prototype trước hàm đầu tiên (như Arduino IDE) vào BẢN SAO của sketch rồi biên dịch cùng bộ giả.
H=$(cd "$(dirname "$0")" && pwd)
COPY="$2.cpp"
python3 -I - "$1" "$COPY" "$3" <<'P'
import re,sys
src=open(sys.argv[1],encoding='utf8').read()
if sys.argv[3]:
    for pair in sys.argv[3].split(';;'):
        a,b=pair.split('=>'); assert a in src, a; src=src.replace(a,b)
pat=re.compile(r'^((?:bool|void|String|unsigned long|int)\s+[A-Za-z_]\w*\([^)]*\))\s*\{',re.M)
protos=[m.group(1).strip()+';' for m in pat.finditer(src)]
first=pat.search(src).start()
open(sys.argv[2],'w').write(src[:first]+'\n'.join(protos)+'\n\n'+src[first:])
P
g++ -std=c++17 -O1 -Wall -Wno-unused-result -I "$H/mock" -I "$(cd "$(dirname "$1")" && pwd)" -DSKETCH="\"$COPY\"" -o "$2" "$H/harness.cpp" -lcrypto 2>&1 | grep -E 'error'
exit 0
