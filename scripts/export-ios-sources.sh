#!/bin/bash
# Запускається ВСЕРЕДИНІ контейнера: перекладає Мавку на C для aarch64-епл-дарвін
# і складає джерела для Xcode в /work/ios/MavkaCore
set -e
cd /opt/mavka
echo "переклад Мавки в C (macos-aarch64)..."
bash scripts/build_tsil.sh release macos-aarch64 ll ціль true > /tmp/ofiles.txt
SEMI="будування/1.2.0/макос-аарч64/випуск/напівготове/сіанг"
OUT=/work/ios/MavkaCore
rm -rf "$OUT"; mkdir -p "$OUT/src" "$OUT/host"
(cd "$SEMI" && find . -name "*.c" | while read f; do n="${f#./}"; cp "$f" "$OUT/src/${n//\//__}"; done)
cp пристрій_мавки/external/prystriy.c "$OUT/host/"
cp пристрій_мавки/external/cstd/prystriy_cstd.c "$OUT/host/"
cp -r пристрій_мавки/external/include "$OUT/include"
echo "C-файлів згенеровано: $(find "$OUT/src" -name '*.c' | wc -l)"
find "$OUT" -name '*.c' | head -50
