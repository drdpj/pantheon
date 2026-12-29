#!/bin/sh
# Runs all the tests, at the same time as each other.   usage: run.sh BUILD_FOLDER [MACHINE...]
# A machine is pc, pi64 or pi32, as in build.py, and pc is the usual one. pi32 is run as a Pi Zero.
# Needs QEMU and Python, and llvm-nm for a Pi. PYTHON, QEMU and QEMU_PI can say where they are.
here=$(dirname "$0")
output=$1
shift

# run TEST FOLDER KERNEL_FOLDER
run() {
    began=$(date +%s)
    "${PYTHON:-python3}" "$here/$1.py" "$2/$3/pantheon.bin" "$2" >"$2/$1.txt" 2>&1
    result=$?
    echo "== $1, in $(($(date +%s) - began)) seconds"
    cat "$2/$1.txt"
    return $result
}

bad=0
for machine in ${*:-pc}; do
    echo "== $machine"
    case $machine in
    pc) folder=$output; unset PI ;;
    pi64) folder=$output/pi64; export PI=raspi3b ;;
    pi32) folder=$output/pi32; export PI=raspi0 ;;
    esac
    tests=
    for test in desk filing boxes pipes discs early windows plain_mouse programs start; do
        run $test "$folder" usual &
        tests="$tests $!"
    done
    run rogue "$folder" rogue &
    tests="$tests $!"
    for test in $tests; do
        wait "$test" || bad=1
    done
    # These would be too much at the same time as the others: they are four machines.
    run open_files "$folder" usual &
    tests=$!
    # The guide's examples have the discs that a PC has.
    if [ "$machine" = pc ]; then
        run guide "$folder" usual &
        tests="$tests $!"
    fi
    for test in $tests; do
        wait "$test" || bad=1
    done
done
exit $bad
