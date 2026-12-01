#!/usr/bin/env bash
# Perfil de desempenho da engine: flamegraph + contadores de hardware.
#
#   tools/perfil/perfil.sh [profundidade]        (padrão 11; roda de qualquer pasta)
#
# Gera em perfil_saida/<data-hora>/ (ou em $PERFIL_SAIDA):
#   flamegraph.svg   abrir no navegador (clicável, com busca)
#   resumo.txt       tempo próprio/inclusivo por função e por linha
#   colapsado.txt    pilhas colapsadas (entrada do flamegraph.pl)
#   contadores.txt   ciclos, IPC, desvios, branch-misses, cache/TLB misses
#
# O workload é o `bench` (51 FENs, profundidade fixa, single-thread). O perfil
# considera só a subárvore de Search::pensar: o Init e o Hash::limpar_tt() de
# cada FEN ficam de fora (não existem numa partida).
#
# macOS: flamegraph pelo Time Profiler do xctrace (Xcode); os frames inlinados
#        pelo LTO são expandidos via atos + dSYM. Contadores via kperf, que
#        precisa de root: o script usa sudo se não pedir senha; senão imprime o
#        comando e mostra só ciclos/instruções (de /usr/bin/time -l).
# Linux: flamegraph via perf record/perf script; contadores via
#        perf_event_open (capi_contadores) e também `perf stat` no processo todo.
#        Precisa de kernel.perf_event_paranoid <= 2 (ou root).
#
# Para números absolutos confiáveis rode com a máquina ociosa: no Apple Silicon
# o processo pode cair num núcleo E quando os P estão ocupados.
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PROF="${1:-11}"
SAIDA="${PERFIL_SAIDA:-$RAIZ/perfil_saida/$(date +%Y%m%d-%H%M%S)}"
FG="$RAIZ/tools/perfil/FlameGraph"
COLAPSAR="$RAIZ/tools/perfil/colapsar.py"

mkdir -p "$SAIDA"
echo "saída: $SAIDA"

if [ ! -f "$FG/flamegraph.pl" ]; then
    echo "== baixando FlameGraph (brendangregg/FlameGraph) em $FG"
    git clone --depth 1 -q https://github.com/brendangregg/FlameGraph.git "$FG"
fi

echo "== compilando capi_perfil e capi_contadores"
make -C "$RAIZ" -s contadores >/dev/null
make -C "$RAIZ" -s perfil >/dev/null   # por último: o clean do outro alvo apagaria o objeto do LTO
BIN="$RAIZ/capi_perfil"

titulo="capizero bench $PROF ($(uname -m), $(date +%Y-%m-%d))"

case "$(uname)" in
Darwin)
    # ---- contadores
    echo "== contadores (kperf)"
    if [ "$(id -u)" = 0 ] || sudo -n true 2>/dev/null; then
        SUDO=""; [ "$(id -u)" = 0 ] || SUDO="sudo -n"
        { $SUDO "$RAIZ/capi_contadores" "$PROF" desvios
          $SUDO "$RAIZ/capi_contadores" "$PROF" memoria; } | tee "$SAIDA/contadores.txt"
    else
        {
            echo "kperf precisa de root. Para branch-misses e cache-misses rode:"
            echo "  sudo $RAIZ/capi_contadores $PROF desvios"
            echo "  sudo $RAIZ/capi_contadores $PROF memoria"
            echo
            echo "Sem root, só ciclos e instruções do processo inteiro (inclui Init e limpar_tt):"
            /usr/bin/time -l "$BIN" bench "$PROF" 2>&1 >/dev/null \
                | awk '/instructions retired/{i=$1} /cycles elapsed/{c=$1}
                       END{printf "  instrucoes %d\n  ciclos     %d\n  IPC        %.2f\n", i, c, i/c}'
        } | tee "$SAIDA/contadores.txt"
    fi

    # ---- flamegraph
    echo "== gravando Time Profiler (xctrace)"
    # O xctrace trava ao lançar um binário com .dSYM ao lado; grava com uma
    # cópia (mesmo UUID) e simboliza depois com o original + dSYM.
    mkdir -p "$SAIDA/alvo"
    cp "$BIN" "$SAIDA/alvo/capi_perfil"
    xctrace record --quiet --template 'Time Profiler' --time-limit 30m \
        --output "$SAIDA/perfil.trace" --target-stdout "$SAIDA/bench.txt" \
        --launch -- "$SAIDA/alvo/capi_perfil" bench "$PROF"
    grep -E "^(Nodes|NPS)" "$SAIDA/bench.txt" || true
    xctrace export --input "$SAIDA/perfil.trace" \
        --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' \
        > "$SAIDA/time-profile.xml"
    python3 "$COLAPSAR" "$SAIDA/time-profile.xml" "$BIN" \
        --raiz Search::pensar --resumo "$SAIDA/resumo.txt" > "$SAIDA/colapsado.txt"
    ;;

Linux)
    # ---- contadores
    echo "== contadores (perf_event_open, só Search::pensar)"
    { "$RAIZ/capi_contadores" "$PROF" desvios
      "$RAIZ/capi_contadores" "$PROF" memoria; } | tee "$SAIDA/contadores.txt"
    if command -v perf >/dev/null; then
        echo "== perf stat (processo inteiro, inclui Init e limpar_tt)" | tee -a "$SAIDA/contadores.txt"
        perf stat -e cycles,instructions,branches,branch-misses,cache-references,cache-misses,L1-dcache-loads,L1-dcache-load-misses,dTLB-load-misses \
            "$BIN" bench "$PROF" 2>&1 >/dev/null | tee -a "$SAIDA/contadores.txt"

        # ---- flamegraph
        echo "== perf record"
        # dwarf: as pilhas incluem os frames inlinados pelo LTO (perf script
        # os resolve com a informação de debug do -g).
        perf record -q -F 999 --call-graph dwarf -o "$SAIDA/perf.data" \
            "$BIN" bench "$PROF" > "$SAIDA/bench.txt"
        grep -E "^(Nodes|NPS)" "$SAIDA/bench.txt" || true
        perf script -i "$SAIDA/perf.data" 2>/dev/null \
            | "$FG/stackcollapse-perf.pl" > "$SAIDA/pilhas.txt"
        python3 "$COLAPSAR" --colapsado "$SAIDA/pilhas.txt" "$BIN" \
            --raiz Search::pensar --resumo "$SAIDA/resumo.txt" > "$SAIDA/colapsado.txt"
    else
        echo "perf não encontrado (linux-tools / linux-perf): sem flamegraph" >&2
        exit 1
    fi
    ;;

*)
    echo "sistema não suportado: $(uname)" >&2
    exit 1
    ;;
esac

"$FG/flamegraph.pl" --title "$titulo" --countname amostras \
    < "$SAIDA/colapsado.txt" > "$SAIDA/flamegraph.svg"

echo
cat "$SAIDA/resumo.txt"
echo
echo "flamegraph: $SAIDA/flamegraph.svg"
