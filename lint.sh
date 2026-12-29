#!/bin/sh
# Lays out the C and Python, and checks them against ../decompile/STYLE.md, as that folder's
# lint.sh does.   usage: lint.sh [--check]     --check changes nothing
# The toolchain is an ordinary program, so it is checked with the headers that ../build/pcc has.
# Needs clang-format, clang-tidy, ruff and gcc.
set -e
cd "$(dirname "$0")"

longest_file=320
sources=$(ls kernel/*.c kernel/pc/*.c box/*.c monitor/*.c paint/*.c windows/*.c tests/rogue/*.c)
for_pi=$(ls kernel/pi/*.c)
toolchain=$(ls toolchain/*.c)
written="$sources $for_pi $toolchain $(ls toolchain/*.h) $(ls shared/*.h kernel/*.h kernel/*/*.h box/*.h windows/*.h tests/rogue/*.h)"

case $1 in
--check)
    clang-format --dry-run --Werror $written
    ruff format --quiet --check .
    ;;
*)
    clang-format -i $written
    ruff format --quiet .
    ;;
esac
ruff check --quiet .

wc -l $written | awk -v longest=$longest_file \
    '$2 != "total" && $1 > longest { print $2 " has " $1 " lines"; bad = 1 } END { exit bad }'

headers=$(gcc -print-file-name=include)
flags="-std=c11 -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes
    --target=i686-elf -march=i686 -ffreestanding -nostdinc -isystem $headers"
export flags
# A header by itself must make sense too.
echo $sources windows/window.h | xargs -P 9 -n 1 sh -c '
    timeout 60 clang-tidy --quiet "$0" -- -xc $flags 2>/dev/null ||
        { echo "lint: $0 failed, or took more than a minute"; exit 1; }'
# The Pi's files are looked at as each kind of code, and so is what differs between processors.
strict="-std=c11 -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes
    -ffreestanding -nostdinc -isystem $headers"
export strict
for source in $for_pi kernel/space.c box/hardware.c box/interrupts.c; do
    echo "$source --target=aarch64-none-elf -mgeneral-regs-only"
    echo "$source --target=arm-none-eabi -mcpu=arm1176jzf-s"
done | xargs -P 9 -n 3 sh -c '
    timeout 60 clang-tidy --quiet "$0" -- $strict "$@" 2>/dev/null ||
        { echo "lint: $0 failed for $1, or took more than a minute"; exit 1; }'
flags="-std=c99 -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes
    --target=i686-elf -nostdinc -isystem $headers -isystem ../build/pcc/include"
echo $toolchain | xargs -P 9 -n 1 sh -c '
    timeout 60 clang-tidy --quiet "$0" -- -xc $flags 2>/dev/null ||
        { echo "lint: $0 failed, or took more than a minute"; exit 1; }'
echo "lint: no problems"
