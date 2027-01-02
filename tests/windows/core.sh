#!/usr/bin/env bash
# The tests of tests/core.cpp that need no Linux, shell, python or source beside them, in the Windows VM. Usage: tests/windows/core.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
away='findsExtras|takesDuxShell|hash|seals|writesStick|skipsTheCheck|saysTheMakerOnce|updatesItself|licenses'
mapfile -t names < <(sed -n '/^private slots:/,$s/^    void \([a-zA-Z]*\)()$/\1/p' tests/core.cpp | grep -vxE "init|$away")
[ ${#names[@]} -gt 10 ] || { echo "no tests" >&2; exit 1; }
tests/windows/vm.sh put out/windows/app/test-core.exe
tests/windows/vm.sh run "Remove-Item HKCU:\\Software\\duxova\\liftoff -Recurse -ErrorAction SilentlyContinue"  # what an earlier run remembered
ids=()
for part in 0 1 2; do
  mine=(); for i in "${!names[@]}"; do [ $((i % 3)) != $part ] || mine+=("${names[i]}"); done
  tests/windows/vm.sh run "C:\\test\\test-core.exe -silent -o C:\\test\\core-$part.txt,txt ${mine[*]}; \$code = \$LASTEXITCODE; Get-Content C:\\test\\core-$part.txt; exit \$code" & ids+=($!)
done
bad=0; for id in "${ids[@]}"; do wait "$id" || bad=1; done
echo "not here: ${away//|/ }"; exit $bad
