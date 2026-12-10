/*
 * capizero PV-resolver (Phase B of the self-play data pipeline).
 *
 * For each input line (FEN + WDL result), runs a high-depth search and walks
 * the resulting PV through the TT to its leaf, then emits that leaf with the
 * ORIGINAL game's WDL. Per Ethereal's "Refined Dataset Generation": the leaf
 * is a quiet, deep-search-resolved position whose static eval correlates with
 * the search score; pairing it with the source game's WDL gives a stronger
 * gradient signal for Texel tuning than the unresolved source position.
 *
 * Build with `make resolve`. Run as:
 *   ./capi_resolve --in raw.txt --out resolved.txt [--depth 12] [--tt-mb 16]
 *
 * Input/output format is tuner-compatible: `<FEN> [<result>]` per line.
 */

#include <cstdio>
#include <cstdlib>
#include <climits>
#include <cstring>
#include <cerrno>
#include <ctime>
#include <unistd.h>

#include "consts.h"
#include "init.h"
#include "values.h"
#include "game.h"
#include "update.h"
#include "search.h"
#include "hash.h"
#include "interface.h"
#include "gen.h"
#include "bitboard.h"
#include "attacks.h"
#include "fen_serializer.h"
#include "estado.h"
#include "trava.h"

// ---------------------------------------------------------------------------
// CLI.

static const char* opt_in       = NULL;
static const char* opt_out      = "selfplay_resolved.txt";
static int         opt_depth    = 12;
static int         opt_tt_mb    = 16;
static int         opt_max_pv   = 20;

// Captures applied after the PV walk to reach a quiet leaf (see aquietar).
static const int MAX_CAPTURAS_FOLHA = 16;
static long folhas_com_capturas = 0, capturas_aplicadas = 0, folhas_em_xeque = 0, folhas_sem_fim = 0;
static bool        opt_verbose  = false;
static bool        opt_resume   = false;

static void usage(const char* argv0) {
    fprintf(stderr,
        "Usage: %s --in INPUT [options]\n"
        "  --in FILE       Input file (FEN + result per line) [required]\n"
        "  --out FILE      Output file (default selfplay_resolved.txt)\n"
        "  --depth D       Search depth for PV resolution (default 12)\n"
        "  --max-pv P      Max PV plies to walk (default 20)\n"
        "  --tt-mb M       TT size in MB (default 16)\n"
        "  --verbose       Per-position progress logging\n"
        "  --resume        Keep the complete lines already in OUT and skip that\n"
        "                  many input positions (one output line per position)\n",
        argv0);
}

static void parse_args(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        if      (!strcmp(a, "--in")     && i+1 < argc) opt_in    = argv[++i];
        else if (!strcmp(a, "--out")    && i+1 < argc) opt_out   = argv[++i];
        else if (!strcmp(a, "--depth")  && i+1 < argc) opt_depth = atoi(argv[++i]);
        else if (!strcmp(a, "--tt-mb")  && i+1 < argc) opt_tt_mb = atoi(argv[++i]);
        else if (!strcmp(a, "--max-pv") && i+1 < argc) opt_max_pv= atoi(argv[++i]);
        else if (!strcmp(a, "--verbose")) opt_verbose = true;
        else if (!strcmp(a, "--resume"))  opt_resume = true;
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(argv[0]); exit(0); }
        else { fprintf(stderr, "resolve: unknown arg %s\n", a); usage(argv[0]); exit(1); }
    }
    if (!opt_in) { fprintf(stderr, "resolve: --in is required\n"); usage(argv[0]); exit(1); }
}

// ---------------------------------------------------------------------------
// Line parser. Mirrors src/tuner.cpp:parse_line — tokenizes on whitespace plus
// '|', '[', ']' so plain "FEN 1.0", "FEN | 1.0", and "FEN [1.0]" all work.

static bool result_to_float(const char* s, float& out) {
    if (!strcmp(s, "1.0") || !strcmp(s, "1") || !strcmp(s, "1-0"))         { out = 1.0f; return true; }
    if (!strcmp(s, "0.5") || !strcmp(s, "1/2-1/2") || !strcmp(s, "0.5-0.5")){ out = 0.5f; return true; }
    if (!strcmp(s, "0.0") || !strcmp(s, "0") || !strcmp(s, "0-1"))         { out = 0.0f; return true; }
    return false;
}

struct ParsedLine {
    char placement[80];
    char side[2];
    char castle[5];
    char ep[3];
    char hm[6];
    char fm[6];
    float result;
};

static bool parse_line(char* line, ParsedLine& out) {
    const char* seps = " \t\r\n|[]";
    char* tokens[10] = {0};
    int n = 0;
    char* tok = strtok(line, seps);
    while (tok && n < 10) {
        tokens[n++] = tok;
        tok = strtok(NULL, seps);
    }
    if (n < 5) return false;
    if (!result_to_float(tokens[n - 1], out.result)) return false;
    // Validate the tokens themselves: the copies below truncate to the field
    // sizes and could turn a malformed field into a valid one.
    if (!Fen::posicao_valida(tokens[0], tokens[1], tokens[2], tokens[3],
                             n >= 7 ? tokens[4] : "0")) return false;

    strncpy(out.placement, tokens[0], sizeof(out.placement) - 1); out.placement[sizeof(out.placement)-1] = '\0';
    strncpy(out.side,      tokens[1], sizeof(out.side)      - 1); out.side[sizeof(out.side)-1]           = '\0';
    strncpy(out.castle,    tokens[2], sizeof(out.castle)    - 1); out.castle[sizeof(out.castle)-1]       = '\0';
    strncpy(out.ep,        tokens[3], sizeof(out.ep)        - 1); out.ep[sizeof(out.ep)-1]               = '\0';
    if (n >= 7) {
        strncpy(out.hm, tokens[4], sizeof(out.hm) - 1); out.hm[sizeof(out.hm)-1] = '\0';
        strncpy(out.fm, tokens[5], sizeof(out.fm) - 1); out.fm[sizeof(out.fm)-1] = '\0';
    } else {
        strcpy(out.hm, "0");
        strcpy(out.fm, "1");
    }
    return true;
}

// ---------------------------------------------------------------------------

static bool em_xeque(const Estado &est) {
    return Attacks::casa_esta_sendo_atacada(est, est.xlado,
                                            Bitboard::bitscan(est.bit_pieces[est.lado][R]));
}

// The PV walk follows TT entries, and qsearch stores nothing the walk accepts,
// so the walk stops at the main-search horizon, often right after a capture
// whose recapture only qsearch sees. Such a leaf is mid-exchange: one side is
// a piece up for one ply, and the game result says nothing about that piece.
// (sp_v2: 12.6% of the leaves were 3+ pawns of material away from their root,
// and the tune learned a queen worth ~4.5 pawns.) Finish the exchange the way
// qsearch does: while the side to move has a capture with positive SEE, play
// the best one. Returns false if the leaf is in check (qsearch cannot resolve
// it, so the position is dropped) or the exchange does not end.
static bool aquietar(Estado &est) {
    bool capturou = false;
    for (int k = 0; k < MAX_CAPTURAS_FOLHA; k++) {
        if (em_xeque(est)) {
            folhas_em_xeque++;
            return false;
        }

        // No other search frame is active here, so the list can start at 0.
        est.qntt_lances_totais[est.ply] = 0;
        Gen::gerar_capturas(est, est.lado, est.xlado);
        const int ini = est.qntt_lances_totais[est.ply];
        const int fim = est.qntt_lances_totais[est.ply + 1];

        // Best positive SEE first; an illegal capture (pinned piece) falls
        // through to the next one.
        bool jogou = false;
        while (!jogou) {
            int melhor = -1, melhor_see = 0;
            for (int i = ini; i < fim; i++) {
                const Gen::lance &m = est.lista_de_lances[i];
                if (m.score == INT_MIN) continue;
                const int sv = Attacks::see(est, m.inicio, m.destino, est.tabuleiro[m.destino], est.lado);
                if (sv > melhor_see) { melhor_see = sv; melhor = i; }
            }
            if (melhor < 0) break;
            const Gen::lance m = est.lista_de_lances[melhor];
            est.lista_de_lances[melhor].score = INT_MIN;
            jogou = Update::fazer_lance(est, m.inicio, m.destino, m.promove);
        }
        if (!jogou) {
            if (capturou) folhas_com_capturas++;
            return true;
        }
        capturou = true;
        capturas_aplicadas++;
    }
    folhas_sem_fim++;
    return false;
}

static void resolve_one(const ParsedLine& p, FILE* out) {
    char placement[80], side[2], castle[5], ep[3], hm[6], fm[6];
    memcpy(placement, p.placement, sizeof(placement));
    memcpy(side,      p.side,      sizeof(side));
    memcpy(castle,    p.castle,    sizeof(castle));
    memcpy(ep,        p.ep,        sizeof(ep));
    memcpy(hm,        p.hm,        sizeof(hm));
    memcpy(fm,        p.fm,        sizeof(fm));

    Update::setar_posicao(estado_principal, placement, side, castle, ep, hm, fm);

    // Fresh TT per position keeps PV walks unambiguous (no stale entries from
    // earlier resolves polluting the bucket). limpar_tt is a single memset of
    // the small (16MB default) TT — cheap.
    Hash::limpar_tt();
    // Killers survive pensar(); reset them too, so each position resolves the
    // same way regardless of what came before (chunking or --resume).
    memset(estado_principal.killers_primarios,   0, sizeof(estado_principal.killers_primarios));
    memset(estado_principal.killers_secundarios, 0, sizeof(estado_principal.killers_secundarios));

    Interface::profundidade_fixa  = true;
    Interface::profundidade_maxima = opt_depth;
    Interface::tempo_fixo          = false;
    Interface::tempo_maximo        = 1 << 25;

    Search::pensar(estado_principal, false);

    // Walk the PV from the TT. Each step: lookup current side's TT, take the
    // recorded best move, apply, advance to the new side. Stop conservatively
    // on any anomaly — under-walking is harmless (we just emit a shallower
    // leaf), over-walking on a corrupted TT entry could write garbage.
    int walked = 0;
    while (walked < opt_max_pv) {
        int from, to, promo;
        if (walked == 0) {
            from  = estado_principal.lance_escolhido.inicio;
            to    = estado_principal.lance_escolhido.destino;
            promo = estado_principal.lance_escolhido.promove;
        } else {
            if (!Hash::hash_lookup(estado_principal, estado_principal.lado)) break;
            if (estado_principal.hash_depth < 1) break;
            // Only PV nodes store EXACT. A fail-low node stores an UPPER bound
            // with an arbitrary move (no move beat alpha), and a cut node a
            // LOWER bound with a refutation, not a best line: following those
            // leaves the PV and walks into lines that drop material.
            if (estado_principal.hash_bound != TT_BOUND_EXACT) break;
            from  = estado_principal.hash_inicio;
            to    = estado_principal.hash_destino;
            promo = estado_principal.hash_promove;
        }
        if (from == to) break;  // no move, null-move sentinel or empty entry
        if (!Gen::lance_pseudo_legal(estado_principal, from, to, promo)) break;
        if (!Update::fazer_lance(estado_principal, from, to, promo)) break;
        walked++;
    }

    const bool quieta = aquietar(estado_principal);

    char fen[128];
    Fen::serialize(fen);
    // A dropped leaf still writes one line (a comment, which the tuners skip),
    // so --resume keeps counting one output line per input position.
    fprintf(out, "%s%s [%.1f]\n", quieta ? "" : "# nao quieta: ", fen, p.result);
}

// ---------------------------------------------------------------------------
// Entry point.

int main(int argc, char** argv) {
    parse_args(argc, argv);

    fprintf(stderr, "resolve: initializing engine...\n");
    Init::init();
    Hash::realocar_tt(opt_tt_mb);

    if (!travar_saida("resolve", opt_out)) {
        return 1;
    }

    FILE* in_f  = fopen(opt_in,  "r");
    if (!in_f) {
        fprintf(stderr, "resolve: cannot open %s: %s\n", opt_in, strerror(errno));
        return 1;
    }
    // Resume: every parsed input line produces exactly one output line, in
    // order. Count the complete lines already written, cut a partial last
    // line, and skip that many parsed input lines.
    int ja_feitas = 0;
    if (opt_resume) {
        FILE* prev = fopen(opt_out, "r");
        if (prev) {
            long long bytes = 0, ultimo_fim = 0;
            int c;
            while ((c = fgetc(prev)) != EOF) {
                bytes++;
                if (c == '\n') { ja_feitas++; ultimo_fim = bytes; }
            }
            fclose(prev);
            if (ultimo_fim != bytes && truncate(opt_out, (off_t)ultimo_fim) != 0) {
                fprintf(stderr, "resolve: cannot truncate %s: %s\n", opt_out, strerror(errno));
                return 1;
            }
            fprintf(stderr, "resolve: resuming %s after %d positions\n", opt_out, ja_feitas);
        }
    }

    FILE* out_f = fopen(opt_out, opt_resume ? "a" : "w");
    if (!out_f) {
        fprintf(stderr, "resolve: cannot open %s: %s\n", opt_out, strerror(errno));
        return 1;
    }

    fprintf(stderr, "resolve: %s → %s, depth %d, max-pv %d\n",
            opt_in, opt_out, opt_depth, opt_max_pv);

    const time_t t0 = time(NULL);
    int processed = 0, skipped = 0, numero_linha = 0;
    char line[512];
    while (fgets(line, sizeof(line), in_f)) {
        numero_linha++;
        char* p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == '\n' || *p == '#') continue;

        ParsedLine pl;
        if (!parse_line(line, pl)) {
            if (++skipped <= 20) {
                fprintf(stderr, "resolve: %s line %d skipped (malformed or invalid position)\n",
                        opt_in, numero_linha);
            }
            continue;
        }

        processed++;
        if (processed <= ja_feitas) continue;

        resolve_one(pl, out_f);
        fflush(out_f);

        if (opt_verbose && processed % 1000 == 0) {
            fprintf(stderr, "resolve: %d processed, %d skipped, %lds elapsed\n",
                    processed, skipped, (long)(time(NULL) - t0));
        }
    }

    fclose(in_f);
    fclose(out_f);
    fprintf(stderr, "resolve: done — %d processed, %d skipped in %lds\n",
            processed, skipped, (long)(time(NULL) - t0));
    fprintf(stderr, "resolve: leaves finished with captures %ld (%ld captures), "
                    "dropped: in check %ld, exchange too long %ld\n",
            folhas_com_capturas, capturas_aplicadas, folhas_em_xeque, folhas_sem_fim);
    return 0;
}
