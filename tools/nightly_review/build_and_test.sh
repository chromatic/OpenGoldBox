#!/bin/sh
# Runs inside the nightly review's container: builds the pull request mounted
# at /work/src with the linux preset, then runs its tests (docs/NIGHTLY-REVIEW.md).
#
#   build_and_test.sh full|quick
#
# quick leaves out the playthrough tests, as tools/prepush_tests.py does for a
# change that touches no campaign or rules code or data.
set -eu

suite=$1
# JOBS comes from the host: nproc counts every core, not the container's share.
: "${JOBS:?}"

# godot-cpp comes from the host's copy: the container has no network.
# The first configure records it in the cache, which build.sh's configure keeps.
cmake_godot_cpp="-DFETCHCONTENT_SOURCE_DIR_GODOT_CPP=/work/deps/godot-cpp"

cd /work/src
echo "== configure and build"
cmake --preset linux "$cmake_godot_cpp"
./build.sh linux

echo "== test ($suite)"
label_exclude=""
if [ "$suite" = quick ]; then
    label_exclude="--label-exclude playthrough"
fi
# shellcheck disable=SC2086 # The label option is one or no words.
ctest --test-dir build/linux -j "$JOBS" $label_exclude --output-on-failure
