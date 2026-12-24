#!/usr/bin/env bash
# The comparisons of tests/ on the ten organs, two at a time; fails if one is beyond its bound.
#   tests/parity.sh DIR_OF_THE_ORGANS [STEP]     STEP: semitones between the notes compared (default 12)
cd "$(dirname "$0")/.." || exit 1
organs=$1
step=${2:-12}
out=build/parity/out
mkdir -p "$out"
one() {
  nn=$1
  organ=$(ls "$organs/$nn"*.organ.json)
  bank=$(ls "banks/$nn"-*.json)
  log=$out/$nn.log
  {
    build/parity/compare_pipes "$organ" "$bank" "$step" -60 &&
    build/parity/compare_wind "$bank" &&
    "build/parity/compare_church_$nn" "$organ" -60 &&
    build/parity/compare_organ "$organ" "$bank" "${nn#0}" -40 2 "$out/$nn.f32" &&
    "${NODE:-node}" tests/web_parity.mjs "$nn" "$out/$nn.f32" -60
  } > "$log" 2>&1
  status=$?
  if [ $status = 0 ]; then echo "== $nn: pass"; else echo "== $nn: FAIL"; fi
  tail -n 5 "$log"
  return $status
}
failed=0
for pair in "01 02" "03 04" "05 06" "07 08" "09 10"; do
  one "${pair% *}" & a=$!
  one "${pair#* }" & b=$!
  wait $a || failed=1
  wait $b || failed=1
done
exit $failed
