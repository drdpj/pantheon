#!/bin/sh
# Builds pcc for x86, and the library for the programs that it compiles.
# usage: build.sh OUTPUT_FOLDER
#
# This is for Linux, or Ubuntu in Windows (WSL). It needs gcc, make, bison, flex and Python. It also
# needs two of Robert Smallshire's repositories, which are looked for in ../../tools:
#   PCC         https://github.com/rob-smallshire/pcc
#   PANOS_PCC   https://github.com/rob-smallshire/panos-pcc-ns32k, whose library this uses
set -eu
here=$(cd "$(dirname "$0")" && pwd)
pcc=$(cd "${PCC:-$here/../../tools/pcc}" && pwd)
panos_pcc=$(cd "${PANOS_PCC:-$here/../../tools/panos-pcc-ns32k}" && pwd)
mkdir -p "$1"
output=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# A copy, as git on Windows can have given the files other line ends.
copy() {
    mkdir -p "$2"
    (cd "$1" && tar cf - --exclude=.git .) | (cd "$2" && tar xf -)
    find "$2" -type f ! -name '*.o' -exec sed -i 's/\r$//' {} +
}

# ---- The compiler ----

copy "$pcc" "$work/pcc"
for change in "$here"/patches/*.patch; do
    (cd "$work/pcc" && patch -s -p1) <"$change"
done
mkdir "$work/objects"
(
    cd "$work/objects"
    CFLAGS="-O2 -w -std=gnu99" sh ../pcc/configure --target=i386-pc-linux-gnu >configure.log 2>&1 ||
        { tail -20 configure.log; exit 1; }
    make -j8 >make.log 2>&1 || { grep -E 'error|ndefined' make.log; exit 1; }
)
cp "$work/objects/cc/cpp/i386-pc-linux-gnu-cpp" "$output/cpp"
cp "$work/objects/cc/ccom/i386-pc-linux-gnu-ccom" "$output/ccom"

# ---- The headers ----

rm -rf "$output/include" "$output/libc.a"
copy "$panos_pcc/lib" "$work/library"
cp -r "$work/library/include" "$output/include"
cp "$here"/include/*.h "$output/include/"
# On the 32016 a procedure of Panos takes its arguments off the stack. For native programs it leaves
# them there, as any other does.
sed -i 's/__attribute__((stdcall))//' "$output/include/panos.h"

# ---- The library ----

# These are for Acorn's own library underneath, and here it is ours. heap.c has what cheap.c has.
rm "$work/library/C_INIT.c" "$work/library/C_MORECORE.c" "$work/library/cheap.c"
cp "$here"/library/*.c "$here"/library/*.S "$work/library/"
cd "$work/library"
for source in *.c *.S; do
    python3 "$here/pcc.py" --tools "$output" --library -c "$source" -o "$source.o" ||
        { echo "build: $source"; exit 1; }
done
ar rcs "$output/libc.a" ./*.o
cp LICENSE-maths.txt "$panos_pcc/LICENSE" "$output/"
echo built
