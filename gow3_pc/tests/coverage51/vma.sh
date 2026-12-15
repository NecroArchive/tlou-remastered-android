#!/bin/bash
set -euo pipefail
src=$(realpath ../../src)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp "$src/runtime_memory.c" "$tmp/"
for i in 0 1;do
  if [[ $i == 1 ]];then patch -s -d "$tmp" -p3 < "${PATCH:-vma.patch}";fi
  ${CC:-gcc} -O3 -ffunction-sections -fdata-sections -I"$tmp" -I"$src" -c vma.c -o "$tmp/$i.o"
  ${OBJCOPY:-objcopy} --redefine-sym run=run$i --redefine-sym validate=validate$i "$tmp/$i.o"
  ${OBJCOPY:-objcopy} --keep-global-symbol=run$i --keep-global-symbol=validate$i "$tmp/$i.o"
done
${CC:-gcc} -O3 -Wl,--gc-sections -pthread ${LDFLAGS:-} "$tmp/"*.o vma_main.c -o "$tmp/check"
${EMU:-} "$tmp/check" > vma.csv
python3 vma_report.py
