#!/bin/sh
# Tests pcc, and compiles the programs that pcc.py runs in Pantheon.
# usage: pcc_programs.sh TOOLS FOLDER     on Linux or in WSL. TOOLS is what pcc/build.sh made
#
# Some are from panos-pcc-ns32k, with what they must write. Others of its tests are left out:
#   maths, ieee   the x87 rounds the last digit in another way, and gives infinity where the 32016
#                 gives the largest number
#   memory        it is about the 32016 library's own heap
#   dirs          it needs a DFS disc
set -eu
here=$(cd "$(dirname "$0")" && pwd)
tests=$(cd "${PANOS_PCC:-$here/../../tools/panos-pcc-ns32k}/tests" && pwd)
mkdir -p "$2"
tools=$(cd "$1" && pwd)
output=$(cd "$2" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for name in ansi files floats names; do
    for file in "$name.c" "$name.expected"; do
        tr -d '\r' <"$tests/panos/$file" >"$work/$file"
    done
    cp "$work/$name.expected" "$output/"
    python3 "$here/../pcc/pcc.py" --tools "$tools" -o "$output/$name.rif" "$work/$name.c"
done
cp "$here/c/modern.expected" "$output/"
python3 "$here/../pcc/pcc.py" --tools "$tools" -o "$output/modern.rif" "$here/c/modern.c"
# What toolchain.py assembles in Pantheon.
rm -rf "$output/toolchain"
mkdir "$output/toolchain"
for source in "$here"/../toolchain/*.c; do
    python3 "$here/../pcc/pcc.py" --tools "$tools" -S \
        -o "$output/toolchain/$(basename "$source" .c).s" "$source"
done
cp "$tools"/*.rif "$tools/pcc.lib" "$tools"/examples/areas* "$output/toolchain/"
python3 "$here/assembler.py" "$tools/as86" "$output"/toolchain/*_*.s
# On the local disc, as there are thousands of small files.
cp -r "$tools" "$work/tools"
python3 "$here/compare.py" "$work/tools" "$tests/random-c.py" "${COUNT:-150}"
