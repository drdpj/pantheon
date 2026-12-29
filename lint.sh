#!/bin/sh
# Lays out the C and Python, and checks them against ../decompile/STYLE.md, as that folder's
# lint.sh does.   usage: lint.sh [--check]     --check changes nothing
# The toolchain is an ordinary program, so it is checked with the headers that ../build/pcc has.
# Needs clang-format, clang-tidy, ruff and gcc.
set -e
cd "$(dirname "$0")"

longest_file=320
sources=$(ls kernel/*.c box/*.c monitor/*.c paint/*.c windows/*.c tests/rogue/*.c)
toolchain=$(ls toolchain/*.c)
written="$sources $toolchain $(ls toolchain/*.h) $(ls shared/*.h kernel/*.h box/*.h windows/*.h tests/rogue/*.h)"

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
flags="-std=c99 -Wall -Wextra -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes
    --target=i686-elf -nostdinc -isystem $headers -isystem ../build/pcc/include"
echo $toolchain | xargs -P 9 -n 1 sh -c '
    timeout 60 clang-tidy --quiet "$0" -- -xc $flags 2>/dev/null ||
        { echo "lint: $0 failed, or took more than a minute"; exit 1; }'
echo "lint: no problems"
