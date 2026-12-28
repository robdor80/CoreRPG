#!/usr/bin/env bash
# Desde la raíz del repositorio. Salida en un directorio nuevo del workspace.
set -euo pipefail
export LC_ALL=C TZ=UTC
ulimit -c 0
build=${1:?Directorio CMake Release Core-only}
out=${2:?Directorio de salida}
profile=${3:?viability, reference o control}
bank="$build/tests/corerpg_psychology_benchmark"

run() {
    local population=$1 mode=$2 status=0
    local name="$out/$population"
    cat /sys/fs/cgroup/cpu.stat >"$name.before.cpu"
    stdbuf -oL "$bank" "$population" "$mode" >"$name.csv" 2>"$name.log" || status=$?
    printf '%s\n' "$status" >"$name.exit"
    cat /sys/fs/cgroup/cpu.stat >"$name.after.cpu"
    return "$status"
}
mkdir -p "$out"
case "$profile" in
    viability) run "${4:?Escala 1000 o 10000}" p42-viability ;;
    reference) for n in 2 8 32; do run "$n" i7-reference; done ;;
    control) run 10000 body ;;
    *) exit 64 ;;
esac
