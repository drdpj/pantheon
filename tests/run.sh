#!/bin/sh
# Runs all the tests, at the same time as each other.   usage: run.sh BUILD_FOLDER
# Needs QEMU and Python. PYTHON and QEMU can say where they are.
here=$(dirname "$0")
output=$1

# run TEST KERNEL_FOLDER
run() {
    began=$(date +%s)
    "${PYTHON:-python3}" "$here/$1.py" "$output/$2/pantheon.bin" "$output" >"$output/$1.txt" 2>&1
    result=$?
    echo "== $1, in $(($(date +%s) - began)) seconds"
    cat "$output/$1.txt"
    return $result
}

tests=
for test in boxes pipes discs early windows plain_mouse programs; do
    run $test usual &
    tests="$tests $!"
done
run rogue rogue &
tests="$tests $!"
bad=0
for test in $tests; do
    wait "$test" || bad=1
done
exit $bad
