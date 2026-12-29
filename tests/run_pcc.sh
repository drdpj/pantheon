#!/bin/sh
# Runs all the tests of pcc that need Pantheon, at the same time as each other.
# usage: run_pcc.sh BUILD_FOLDER PCC [MACHINE]
# PCC is what pcc/build.sh made. A machine is pc, which is the usual one, pi32 or pi64: a Pi Zero or 3.
#
# pcc_programs.sh must have been run before, with PCC/programs as its folder. That has the tests that
# need no box.
here=$(dirname "$0")
output=$1
pcc=$2
programs=$pcc/programs
case ${3:-pc} in
pi32) programs=$programs-arm; export PI=raspi0 ;;
pi64) programs=$programs-a64; export PI=raspi3b ;;
esac
[ "${3:-pc}" = pc ] || output=$output/$3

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
run pcc pcc "$programs" &
tests=$!
if [ "${3:-pc}" = pc ]; then
    run toolchain toolchain "$programs" &
    tests="$tests $!"
fi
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
