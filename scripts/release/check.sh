#!/bin/zsh
# The tests of a release, on what macos.sh has built: scripts/release/check.sh. They take about a minute, and pack.sh runs only after them.
set -e -o pipefail
cd ${0:a:h}/../..; ROOT=$PWD; B=$ROOT/build-release/yars; T=$(mktemp -d); trap 'rm -rf $T' EXIT
ok() { print "ok: $1"; }
(cd tests && $B/bin/yars_tests) > $T/unit.txt 2>&1 || { tail -20 $T/unit.txt; exit 1; }; ok "unit tests"
(cd $B && YARS_REPO_ROOT=$ROOT YARS_BIN=$B/bin/yars ./bin/yars_json_parse_all) > $T/parse.txt 2>&1 || { tail -20 $T/parse.txt; exit 1; }; ok "all robot files are read"
YARS_BIN=$B/bin/yars python3 tests/integration/test_communication.py > $T/talk.txt 2>&1 || { tail -20 $T/talk.txt; exit 1; }; ok "communication"
# The same movement to the last digit as in the reference: 2,000 steps of two robots
for r in "braitenberg reference_logfile.macos-arm64.csv" "hexapod reference_logfile_hexapod.macos-arm64.csv"; do
  n=${r% *}; (cd $B && ./bin/yars --iterations 2000 --nogui --xml $ROOT/xml/${n}_logging.json) > $T/$n.txt 2>&1
  new=($B/$n-*.csv(om)); diff -q xml/${r#* } $new[1] > /dev/null || { print "DIFFERENT: $n moves in another way than in xml/${r#* }"; diff xml/${r#* } $new[1] | head -6; exit 1; }; ok "$n moves as in the reference"
done
# With its window. This would have shown that no render system was loaded
mkdir $T/pictures; (cd $B && ./bin/yars --iterations 10 --xml $ROOT/xml/braitenberg.json --framesDirectory $T/pictures) > $T/window.txt 2>&1
[[ $(ls $T/pictures | wc -l) -ge 10 ]] || { print "NO PICTURES. Is there a screen?"; grep -i gui $T/window.txt; exit 1; }; ok "window and pictures"
