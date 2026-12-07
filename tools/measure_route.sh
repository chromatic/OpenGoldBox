#!/bin/sh
# Counts the user-space instructions of the expedition route, the fixtures run
# the speed work is judged by, and optionally checks that the saves it writes
# match an earlier run byte for byte.
#
#   tools/measure_route.sh [--build-dir DIR] [--compare FIXTURES_DIR]
#                          [--verify-caches]
#
#   --build-dir DIR     a configured, built tree (default: build/linux under
#                       the checkout this script is in)
#   --compare DIR       the fixtures folder printed by an earlier run; every
#                       file must match
#   --verify-caches     sets OPENGOLD_VERIFY_CACHES=1, so the rules rebuild each
#                       cached value on every hit and fail when it differs. It
#                       is slow: do not compare its instruction count.
#
# Instructions are counted, not seconds, because wall and CPU time move with
# whatever else the machine is doing. The run's folder is printed last; pass
# its fixtures folder to --compare the next time.
#
# Everything the run writes goes under OPENGOLD_SCRATCH (default
# /var/tmp/opengold-measure), which must have no git checkout above it: a
# test that looks for "the checkout" would find that one instead of the
# folder it made. /tmp is a small tmpfs, and a folder under ~ is inside a
# checkout when the home folder is one.
#
# The games' files are found from OPENGOLD_GAMES (default ~/opengoldbox-games).
# HOME and the XDG folders move into the run's folder, so the player's own
# settings and saves are never read or written.
set -eu
# A CDPATH makes cd print the folder it enters, which breaks the paths below.
unset CDPATH

checkout=$(cd "$(dirname "$0")/.." && pwd)
build_dir=$checkout/build/linux
compare_dir=
verify=0
while [ $# -gt 0 ]; do
    case $1 in
    --build-dir) build_dir=$(cd "$2" && pwd); shift 2 ;;
    --compare) compare_dir=$(cd "$2" && pwd); shift 2 ;;
    --verify-caches) verify=1; shift ;;
    *) echo "usage: $0 [--build-dir DIR] [--compare FIXTURES_DIR] [--verify-caches]" >&2; exit 2 ;;
    esac
done

expedition=$build_dir/opengold_expedition_tests
game_finder=$build_dir/opengold_census
script=$checkout/tests/expedition_fixtures.cmake
for needed in "$expedition" "$game_finder" "$script"; do
    [ -e "$needed" ] || { echo "Missing $needed: build the tree first." >&2; exit 1; }
done
command -v perf >/dev/null || { echo "perf is not installed." >&2; exit 1; }

games=${OPENGOLD_GAMES:-$HOME/opengoldbox-games}
[ -d "$games" ] || { echo "No games folder at $games (set OPENGOLD_GAMES)." >&2; exit 1; }

scratch=${OPENGOLD_SCRATCH:-/var/tmp/opengold-measure}
mkdir -p "$scratch"
scratch=$(cd "$scratch" && pwd)
folder=$scratch
while [ "$folder" != / ]; do
    if [ -e "$folder/.git" ]; then
        echo "$scratch is inside the git checkout at $folder: set OPENGOLD_SCRATCH elsewhere." >&2
        exit 1
    fi
    folder=$(dirname "$folder")
done

run=$scratch/$(date +%Y%m%d-%H%M%S)-$$
mkdir -p "$run/home" "$run/data" "$run/run" "$run/tmp" "$run/fixtures"
chmod 700 "$run/run"

# The fixtures script runs one program and names its saves; this one runs the
# route under perf, so the script's environment and checks stay the only ones.
cat > "$run/route" <<EOF
#!/bin/sh
exec perf stat -x, -e instructions:u -o "$run/perf.txt" "$expedition"
EOF
chmod +x "$run/route"

export HOME=$run/home XDG_CONFIG_HOME=$run/home XDG_CACHE_HOME=$run/home
export XDG_DATA_HOME=$run/data XDG_RUNTIME_DIR=$run/run TMPDIR=$run/tmp
export OPENGOLD_GOLDBOX_DIR=$games
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS XAUTHORITY
if [ "$verify" = 1 ]; then
    export OPENGOLD_VERIFY_CACHES=1
fi

cmake "-DEXPEDITION=$run/route" "-DFIXTURES=$run/fixtures" "-DGAME_FINDER=$game_finder" \
    -P "$script" > "$run/route.log" 2>&1 || {
    echo "The route failed; see $run/route.log" >&2
    tail -5 "$run/route.log" >&2
    exit 1
}

count=$(sed -n 's/^\([0-9]*\),,instructions:u.*/\1/p' "$run/perf.txt")
[ -n "$count" ] || { echo "perf wrote no instruction count; see $run/perf.txt" >&2; exit 1; }
files=$(find "$run/fixtures" -type f | wc -l)

awk -v n="$count" 'BEGIN { printf "instructions: %.2f G\n", n / 1e9 }'
echo "fixtures:     $files files"
if [ -n "$compare_dir" ]; then
    if diff -rq "$compare_dir" "$run/fixtures" > "$run/compare.txt"; then
        echo "compare:      identical to $compare_dir"
    else
        echo "compare:      DIFFERENT from $compare_dir (see $run/compare.txt)"
        head -5 "$run/compare.txt"
        exit 1
    fi
fi
echo "run folder:   $run"
