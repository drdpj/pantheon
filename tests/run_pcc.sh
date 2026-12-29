#!/bin/sh
# Runs all the tests of pcc that need Pantheon, at the same time as each other.
# usage: run_pcc.sh BUILD_FOLDER PCC      PCC is what pcc/build.sh made
#
# pcc_programs.sh must have been run before, with PCC/programs as its folder. That has the tests that
# need no box. This is only for a PC, as pcc makes nothing for a Raspberry Pi yet.
here=$(dirname "$0")
output=$1
pcc=$2

# run NAME TEST ARGUMENTS...
run() {
    name=$1
    test=$2
    shift 2
    began=$(date +%s)
    "${PYTHON:-python3}" "$here/$test.py" "$output/usual/pantheon.bin" "$output" "$@" \
        >"$output/$name.txt" 2>&1
    result=$?
    echo "== $name, in $(($(date +%s) - began)) seconds"
    cat "$output/$name.txt"
    return $result
}

bad=0
run pcc pcc "$pcc/programs" &
tests=$!
run toolchain toolchain "$pcc/programs" &
tests="$tests $!"
run compiler compiler "$pcc" &
tests="$tests $!"
for part in 0 1 2 3; do
    run "self$part" self "$pcc" $part &
    tests="$tests $!"
done
for test in $tests; do
    wait "$test" || bad=1
done
exit $bad
