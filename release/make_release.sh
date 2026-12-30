#!/bin/sh
# Publishes the last commit as a release, if its files pass their test.
# usage: make_release.sh BUILD_FOLDER VERSION     such as v0.1
# BUILD_FOLDER is what build.py made of this commit, after pcc/build.sh. Run lint.sh, tests/run.sh
# and tests/run_pcc.sh first, for every machine. Needs gh, and what the tests need.
# Write what is new in release/NEW.md first: it goes in the notes.
set -e
cd "$(dirname "$0")/.."
output=$1
version=$2

case $version in
v[0-9]*) ;;
*)
    echo "usage: make_release.sh BUILD_FOLDER VERSION, such as v0.1"
    exit 1
    ;;
esac
if [ -n "$(git status --porcelain)" ]; then
    echo "Something isn't committed."
    exit 1
fi
git fetch -q origin
if [ "$(git rev-parse HEAD)" != "$(git rev-parse origin/main)" ]; then
    echo "The last commit isn't on GitHub."
    exit 1
fi
python=${PYTHON:-python3}
new=$(cat release/NEW.md)
"$python" build.py "$output"
"$python" release/package.py "$output"
"$python" tests/release.py "$output"
cd "$output/release"
sha256sum ./*.zip >SHA256SUMS.txt
gh release create "$version" ./*.zip SHA256SUMS.txt -R drdpj/pantheon --target main \
    --title "Pantheon $version" --notes "An experiment, which has only been run in QEMU.

- \`pantheon-pc.zip\` is for QEMU on any computer.
- \`pantheon-raspberry-pi.zip\` is for the memory card of a Raspberry Pi 1, Zero, 2 or 3. **Nobody has tried it on a real Pi yet.**

$new

Both have the C99 compiler. Start with the [quick start guide](https://github.com/drdpj/pantheon/blob/$version/release/QUICKSTART.md), or the [User Guide](https://github.com/drdpj/pantheon/blob/$version/docs/pantheon-guide.pdf).

Panos, its programs and the disc \`panos.dat\` are Acorn's work, and not covered by the MIT licence here."
