#!/bin/sh
# Builds pcc for x86, and the library for the programs that it compiles.
# usage: build.sh OUTPUT_FOLDER
#
# This is for Linux, or Ubuntu in Windows (WSL). It needs gcc, make, bison, flex and Python. It also
# needs four of Robert Smallshire's repositories, which are looked for in ../../tools:
#   PCC         https://github.com/rob-smallshire/pcc
#   PANOS_PCC   https://github.com/rob-smallshire/panos-pcc-ns32k, whose library this uses
#   PANASM      https://github.com/rob-smallshire/panasm, and
#   PANLINK     https://github.com/rob-smallshire/panlink, to work on 32016 programs in Pantheon
# versions.txt says which version of each. What is checked out there makes no difference.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
pcc=$(cd "${PCC:-$here/../../tools/pcc}" && pwd)
panos_pcc=$(cd "${PANOS_PCC:-$here/../../tools/panos-pcc-ns32k}" && pwd)
mkdir -p "$1"
output=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# copy REPOSITORY NAME FOLDER: the version of it that versions.txt has
copy() {
    version=$(sed -n "s/^$2 //p" "$here/versions.txt" | tr -d '\r')
    mkdir -p "$3"
    # Windows can own the folder, which git in Linux would refuse.
    git -c safe.directory='*' -c core.autocrlf=false -C "$1" archive "$version" >"$work/copy.tar" ||
        { echo "build: $1 hasn't $2 $version. Try python pcc/sync.py"; exit 1; }
    tar xf "$work/copy.tar" -C "$3"
}

# ---- The compiler ----

copy "$pcc" pcc "$work/pcc"
for change in "$here"/patches/*.patch; do
    (cd "$work/pcc" && patch -s -p1) <"$change" || { echo "build: $change doesn't fit"; exit 1; }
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

# ---- The assembler and the linker ----

for program in as link; do
    gcc -std=c99 -O2 -w -o "$output/${program}86" "$here/../toolchain/$program"_*.c \
        "$here/../toolchain/output.c" "$here/../toolchain/store.c"
done

# ---- The headers ----

rm -rf "$output/include" "$output/pcc.lib"
copy "$panos_pcc" panos-pcc-ns32k "$work/panos-pcc"
mv "$work/panos-pcc/lib" "$work/library"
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
"$output/link86" -library -o "$output/pcc.lib" ./*.o
cp LICENSE-maths.txt "$work/panos-pcc/LICENSE" "$output/"
cp "$here/../licences/pcc.txt" "$output/LICENSE-pcc"

# ---- The assembler and the linker again, to run in a box ----

for program in as link; do
    python3 "$here/pcc.py" --tools "$output" -o "$output/${program}86.rif" \
        "$here/../toolchain/$program"_*.c "$here/../toolchain/output.c" "$here/../toolchain/store.c"
done

# ---- Rob's own, for 32016 programs ----

copy "${PANASM:-$here/../../tools/panasm}" panasm "$work/panasm"
copy "${PANLINK:-$here/../../tools/panlink}" panlink "$work/panlink"
for program in panasm panlink; do
    python3 "$here/pcc.py" --tools "$output" -o "$output/$program.rif" "$work/$program"/core/*.c
    cp "$work/$program/LICENSE" "$output/LICENSE-$program"
done
rm -rf "$output/examples"
cp -r "$work/panlink/tests/data" "$output/examples"
echo built
