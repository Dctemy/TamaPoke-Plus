#!/usr/bin/env bash
# Host tests for the TamaPoke Plus game logic (battle engine, moves, party/box, gyms, loot, sound queue, profile,
# walking, minigames, motion sensing, music).
# No board needed, only g++. The tests are written against fixed data, so they build from a scratch copy of the
# sources WITHOUT the generated bdex.h / movedb.h (fallback ladders), and test_moves gets a tiny movedb.h fixture.
# Usage: bash test/plus/run.sh
set -u
cd "$(dirname "$0")"
HERE=$PWD
OUT="${TMPDIR:-/tmp}/tpk_plus_tests"; rm -rf "$OUT"; mkdir -p "$OUT/src"
for f in ../../*.cpp ../../*.h; do
  case "$(basename "$f")" in bdex.h|movedb.h) ;; *) cp "$f" "$OUT/src/";; esac
done
CXX="${CXX:-g++} -std=c++17 -O1 -Wall -I$HERE/stubs -I$OUT/src"
S="$OUT/src"
CORE="$S/battle_core.cpp $S/battle_data.cpp $S/battle_sfx.cpp $S/battle_loot.cpp $S/gym_data.cpp $S/party_store.cpp"
# the tests include "../../x.h" (repo layout): mirror it in the scratch dir
for t in test_*.cpp; do sed 's#"\.\./\.\./#"'"$S"'/#' "$t" > "$OUT/$t"; done
fail=0
run() {  # run <name> <extra include> <sources...>
  local n=$1 inc=$2; shift 2
  if $CXX $inc "$@" "$OUT/test_$n.cpp" -o "$OUT/t_$n" 2>"$OUT/$n.log"; then
    "$OUT/t_$n" >"$OUT/$n.out" 2>&1; local rc=$?
    tail -1 "$OUT/$n.out"; [ $rc = 0 ] || { echo "FAILED: test_$n"; grep -i fail "$OUT/$n.out" | head; fail=1; }
  else echo "DID NOT COMPILE: test_$n"; head -5 "$OUT/$n.log"; fail=1; fi
}
run battle  "" $CORE
run gyms    "" $CORE
run loot    "" $CORE
run sfx     "" $CORE
run moves   "-I$HERE/fixture" $CORE
run party   "" $S/party_store.cpp
run profile "" $S/party_store.cpp $S/profile.cpp
run walk    "" $CORE $S/walk.cpp
run minigames "" $S/minigames.cpp
run motion  ""
run music   ""
run intro   "-DBATTLE_PREVIEW -I$HERE/preview" $S/intro.cpp
[ $fail = 0 ] && echo "ALL PLUS TESTS PASSED" || echo "SOME PLUS TESTS FAILED"
exit $fail
