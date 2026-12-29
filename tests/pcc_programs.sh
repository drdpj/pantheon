#!/bin/sh
# Tests pcc, and compiles the programs that pcc.py runs in Pantheon.
# usage: pcc_programs.sh TOOLS FOLDER     on Linux or in WSL. TOOLS is what pcc/build.sh made
#
# The programs for a PC go to FOLDER, and those for a Raspberry Pi to FOLDER-arm
# and FOLDER-a64.
#
# Some are from panos-pcc-ns32k, with what they must write. Others of its tests are left out:
#   maths   on a PC, as the x87 rounds the last digit in another way
#   ieee    pcc doesn't work out every infinity rightly while it compiles: docs/pcc.md
#   memory  it is about the 32016 library's own heap
#   dirs    it needs a DFS disc
set -eu
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$2" "$2-arm" "$2-a64"
tools=$(cd "$1" && pwd)
output=$(cd "$2" && pwd)
tests=$tools/tests
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# make NAME EXPECTED FOLDER OPTION...: NAME.c and what it must write
make() {
    source=$1.c
    name=$(basename "$1")
    cp "$2" "$3/$name.expected"
    folder=$3
    shift 3
    python3 "$here/../pcc/pcc.py" --tools "$tools" "$@" -o "$folder/$name.rif" "$source"
}

for name in ansi files floats names; do
    make "$tests/panos/$name" "$tests/panos/$name.expected" "$output"
    make "$tests/panos/$name" "$tests/panos/$name.expected" "$output-arm" --arm
    make "$tests/panos/$name" "$tests/panos/$name.expected" "$output-a64" --arm64
done
make "$here/c/modern" "$here/c/modern.expected" "$output"
make "$here/c/modern" "$here/c/modern.expected" "$output-arm" --arm
make "$here/c/modern" "$here/c/modern.expected" "$output-a64" --arm64
# With infinities, as every program has them here.
make "$tests/panos/maths" "$tests/panos/mathsi.expected" "$output-arm" --arm
make "$tests/panos/maths" "$tests/panos/mathsi.expected" "$output-a64" --arm64

# What toolchain.py assembles in Pantheon.
rm -rf "$output/toolchain"
mkdir "$output/toolchain"
for source in "$here"/../toolchain/as_*.c "$here"/../toolchain/x86_*.c \
    "$here"/../toolchain/link_*.c "$here"/../toolchain/[os]*.c; do
    python3 "$here/../pcc/pcc.py" --tools "$tools" -S \
        -o "$output/toolchain/$(basename "$source" .c).s" "$source"
done
cp "$tools"/*.rif "$tools/pcc.lib" "$tools"/examples/areas* "$output/toolchain/"
python3 "$here/assembler.py" "$tools/as86" "$output"/toolchain/*_*.s

# On the local disc, as there are thousands of small files.
cp -r "$tools" "$work/tools"
python3 "$here/compare.py" "$work/tools" "$work/tools/tests/random-c.py" "${COUNT:-150}"
for machine in arm a64; do
    MACHINE=$machine python3 "$here/compare_arm.py" "$work/tools" "$work/tools/tests/random-c.py" \
        "${COUNT:-150}"
done
