#!/bin/sh
# Runs every tests/*_test.mjs headless and fails if any test fails.
cd "$(dirname "$0")/.." || exit 1
rc=0
for t in tests/*_test.mjs; do
  ./oni --headless --size 64x64 "$t" || rc=1
done
exit $rc
