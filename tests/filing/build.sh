#!/bin/sh
# Builds the tests of the filing system, which are an ordinary program.   usage: build.sh OUTPUT_FOLDER [FLAGS]
set -e
here=$(dirname "$0")
output=$1
shift
mkdir -p "$output"
port=$here/../../../decompile
${CC:-gcc} -std=c11 -O2 -g -Wall -Wextra -Wshadow -Wconversion -Werror -Wno-format-truncation "$@" -o "$output/filing_test" \
    "$here"/*.c "$here"/../../filing/*.c "$port/disc/bytes.c"
