#!/bin/bash
# Mede o Pulse nesta máquina: abertura até o primeiro quadro, memória e CPU em cada seção.
#   tests/bench.sh [caminho do pulse]      (abre e fecha a janela 5 vezes; cerca de 1 minuto)
export LC_ALL=C.UTF-8
bin=${1:-pulse}
out=$(mktemp); trap 'rm -f "$out"' EXIT
hz=$(getconf CLK_TCK)
ticks() { sed 's/.*) //' "/proc/$1/stat" | awk '{print $12 + $13}'; }
printf '%-12s %12s %10s %14s\n' Seção Abertura PSS "CPU (1 núcleo)"
for page in overview processes performance storage system; do
    start=$(awk '{print int($1 * 1000)}' /proc/uptime)
    PULSE_BENCH=$page "$bin" 2>"$out" & pid=$!
    sleep 5
    before=$(ticks $pid); sleep 6; after=$(ticks $pid)
    frame=$(awk '/^FRAME/{print $2}' "$out")
    pss=$(awk '/^Pss:/{printf "%.1f", $2 / 1024}' "/proc/$pid/smaps_rollup")
    printf '%-12s %9d ms %6s MiB %12s%%\n' $page $((frame - start)) "$pss" \
        "$(awk -v t=$((after - before)) -v h="$hz" 'BEGIN{printf "%.2f", 100 * t / h / 6}')"
    kill $pid; wait $pid 2>/dev/null
done
