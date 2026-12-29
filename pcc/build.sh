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

# sources_of PROGRAM: the assemblers share what reads the source
sources_of() {
    case $1 in
        as86) echo "$here"/../toolchain/as_*.c "$here"/../toolchain/x86_*.c ;;
        asarm) echo "$here"/../toolchain/as_*.c "$here"/../toolchain/arm_*.c \
            "$here"/../toolchain/v6_*.c ;;
        asa64) echo -DARM_64 "$here"/../toolchain/as_*.c "$here"/../toolchain/arm_*.c \
            "$here"/../toolchain/a64_*.c ;;
        link86) echo "$here"/../toolchain/link_*.c ;;
    esac
    echo "$here/../toolchain/output.c" "$here/../toolchain/store.c"
}

# shellcheck disable=SC2046 # these names have no spaces
for program in as86 asarm asa64 link86; do
    gcc -std=c99 -O2 -w -o "$output/$program" $(sources_of $program)
done

# ---- The headers ----

rm -rf "$output/include" "$output"/*.lib
copy "$panos_pcc" panos-pcc-ns32k "$work/panos-pcc"
mv "$work/panos-pcc/lib" "$work/library"
# The tests are of the same version. They look for the library beside them.
rm -rf "$output/tests" "$output/lib"
cp -r "$work/panos-pcc/tests" "$output/tests"
mkdir "$output/lib"
cp "$work/library/longlong.c" "$work/library/longflt.c" "$output/lib/"
cp -r "$work/library/include" "$output/include"
cp "$here"/include/*.h "$output/include/"
# On the 32016 a procedure of Panos takes its arguments off the stack. For native programs it leaves
# them there, as any other does.
sed -i 's/__attribute__((stdcall))//' "$output/include/panos.h"

# ---- The library ----

# These are for Acorn's own library underneath, and here it is ours. heap.c has what cheap.c has.
rm "$work/library/C_INIT.c" "$work/library/C_MORECORE.c" "$work/library/cheap.c"
cp "$here"/library/*.c "$work/library/"
cd "$work/library"

# make_library MACHINE LIBRARY OPTION...
make_library() {
    objects=$work/library-$1
    machine=$1
    library=$2
    shift 2
    mkdir "$objects"
    ls -- *.c "$here/library/$machine"/*.S | xargs -P 8 -I '{}' sh -c '
        python3 "$0" --library -c "$1" -o "$2/$(basename "$1").o" "$3" "$4" ${5:+"$5"} ||
            { echo "build: $1"; exit 255; }' \
        "$here/pcc.py" '{}' "$objects" --tools "$output" "$@" || exit 1
    "$output/link86" -library -o "$output/$library" "$objects"/*.o
}

make_library x86 pcc.lib
make_library arm pcc-arm.lib --arm
make_library a64 pcc-a64.lib --arm64
cp LICENSE-maths.txt "$work/panos-pcc/LICENSE" "$output/"
cp "$here/../licences/pcc.txt" "$output/LICENSE-pcc"

# ---- The compiler itself, to run in a box ----

# Robert Smallshire has made pcc run on Panos, for the 32016. His config.h, pccmain.c and pccnames.h
# are for that: among other things they change names such as stdio.h to those that Panos has.
#
# For each program this makes a directory with all that it needs, which a box can compile as it is:
# tests/self.py does that. The first line of each source is an #include of what pcc's own Makefiles
# would define.
own=$output/self
panos=$work/library/panos
rm -rf "$own"
mkdir -p "$own/cpp" "$own/ccom"

# collect PROGRAM DIRECTORY FILES...: copies them, unless an earlier directory had the same
collect() {
    to=$own/$1
    from=$2
    shift 2
    for file; do
        [ -e "$to/$file" ] || case $file in
            *.c) { echo '#include "first.h"'; cat "$from/$file"; } >"$to/$file" ;;
            *) cp "$from/$file" "$to/" ;;
        esac
    done
}

# headers DIRECTORY: their names
headers() {
    (cd "$1" && ls -- *.h)
}

# Its tables depend on the size of the numbers of the computer that it runs on.
mkdir "$work/tables"
(cd "$work/tables" && "$work/objects/cc/ccom/mkext" -32 >/dev/null 2>&1)
sed 's/ns32k-acorn-panos/i386-pantheon/' "$panos/config.h" >"$work/tables/config.h"
printf '#define ELFABI 1\n#define STABS 1\n' >>"$work/tables/config.h"
cp "$panos/pccnames.h" "$work/tables/"
cat >"$work/tables/first.h" <<'END'
#define GCC_COMPAT
#define os_linux
#define mach_i386
#define TARGOSVER 0
/* pccmain.c has the real one */
#undef main
#define main pcc_main
#include "pccnames.h"
END

collect cpp "$work/tables" config.h pccnames.h first.h
collect cpp "$work/pcc/cc/cpp" cpp.c cpc.c token.c tempfile.c
collect cpp "$work/objects/cc/cpp" bltin.c
collect cpp "$work/pcc/common" compat.c
collect ccom "$work/tables" external.c
collect ccom "$work/pcc/cc/ccom" builtins.c complex.c dwarf.c gcc_compat.c init.c inline.c main.c \
    optim.c params.c pftn.c stabs.c symtabs.c trees.c
collect ccom "$work/pcc/mip" common.c match.c optim2.c reader.c regs.c
collect ccom "$work/pcc/arch/i386" code.c local.c local2.c order.c table.c
collect ccom "$work/pcc/common" compat.c softfloat.c unicode.c
collect ccom "$work/objects/cc/ccom" cgram.c scan.c
for program in cpp ccom; do
    for place in tables "objects/cc/$program" "pcc/cc/$program" pcc/os/linux pcc/mip \
        pcc/arch/i386 pcc/common; do
        # shellcheck disable=SC2046 # these names have no spaces
        [ -z "$(headers "$work/$place" 2>/dev/null)" ] ||
            collect "$program" "$work/$place" $(headers "$work/$place")
    done
    cp "$panos/pccmain.c" "$own/$program/"
done

# compile_own BOX SUFFIX ASSEMBLER OPTION...: everything that a box needs, for one machine
compile_own() {
    box=$output/$1
    suffix=$2
    assembler=$3
    shift 3
    mkdir -p "$box"
    for program in cpp ccom; do
        (
            cd "$own/$program"
            ls -- *.c | xargs -P 8 -I '{}' \
                python3 "$here/pcc.py" --tools "$output" "$@" -I . -c -o "{}.$suffix" '{}' \
                2>"$work/$program.log" ||
                { echo "build: $program, for a box"; cat "$work/$program.log"; exit 1; }
            # pcc.py knows an object by its name.
            mkdir -p "$work/$suffix-$program"
            for object in *."$suffix"; do
                cp "$object" "$work/$suffix-$program/$(basename "$object" ".$suffix").o"
            done
            python3 "$here/pcc.py" --tools "$output" "$@" -o "$box/$program.rif" \
                "$work/$suffix-$program"/*.o
        ) || exit 1
    done
    python3 "$here/pcc.py" --tools "$output" "$@" -o "$box/pcc.rif" "$here/box/pcc.c"
    for program in $assembler link86; do
        # shellcheck disable=SC2046 # these names have no spaces
        python3 "$here/pcc.py" --tools "$output" "$@" -o "$box/$program.rif" $(sources_of $program)
    done
}

compile_own box o as86
compile_own box-arm arm.o asarm --arm
compile_own box-a64 a64.o asa64 --arm64
cp "$output/box/as86.rif" "$output/box/link86.rif" "$output/"

# ---- Rob's own, for 32016 programs ----

copy "${PANASM:-$here/../../tools/panasm}" panasm "$work/panasm"
copy "${PANLINK:-$here/../../tools/panlink}" panlink "$work/panlink"
for program in panasm panlink; do
    python3 "$here/pcc.py" --tools "$output" -o "$output/$program.rif" "$work/$program"/core/*.c
    cp "$work/$program/LICENSE" "$output/LICENSE-$program"
done
# All that a box needs is in one directory. As "pcc" on one of the discs, it gives every box the
# command.
cp "$output/pcc.lib" "$output/box/"
cp "$output/pcc-arm.lib" "$output/box-arm/pcc.lib"
cp "$output/pcc-a64.lib" "$output/box-a64/pcc.lib"
for box in box box-arm box-a64; do
    cp "$output"/LICENSE* "$output/$box/"
    rm -rf "$output/$box/include"
    cp -r "$output/include" "$output/$box/include"
done
rm -rf "$output/examples"
cp -r "$work/panlink/tests/data" "$output/examples"
echo built
