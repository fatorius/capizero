#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cerrno>
#include <ctime>
#include <cmath>
#include <cctype>
#include <string>
#include <vector>
#include <random>
#include <algorithm>
#include <fstream>
#include <sstream>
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
#include "attacks.h"
#include "bitboard.h"
#include "eval.h"
#include "fen_serializer.h"
#include "estado.h"
#include "trava.h"

extern int pesquisa_rapida(Estado &est, int alpha, int beta);

// ---------------------------------------------------------------------------
// CLI options.

static int   opt_games            = 1;
static int   opt_depth            = 0;        // 0 = use time
static int   opt_time_ms          = 100;
static int   opt_max_plies        = 400;      // hard cap to bail out of stalls
static int   opt_skip_open_plies  = 10;       // don't dump positions until hply >= this
static int   opt_max_pos_per_game = 12;       // sample cap; random subset if exceeded
static int   opt_eval_qs_diff_cp  = 50;       // tactical-filter threshold
static int   opt_resign_plies     = 4;        // |score| > resign_cp for K plies → adjudicate
static int   opt_resign_cp        = 800;
static int   opt_draw_plies       = 8;
static int   opt_draw_cp          = 8;
static int   opt_tt_mb            = 64;
static int   opt_random_open_plies= 4;        // random plies on top of startpos (or book pos)
static const char* opt_out        = "selfplay_raw.txt";
static const char* opt_book       = NULL;
static unsigned int opt_seed      = 0;
static bool  opt_smoke            = false;
static bool  opt_verbose          = false;
static bool  opt_resume           = false;

static void usage(const char* argv0) {
    fprintf(stderr,
        "Usage: %s [options]\n"
        "  --games N                Number of games to play (default 1)\n"
        "  --out FILE               Output file (default selfplay_raw.txt)\n"
        "  --time-per-move MS       Fixed time per move in ms (default 100)\n"
        "  --depth-fixed D          Override: fixed depth instead of time\n"
        "  --opening-plies P        Random plies after book setup (default 4)\n"
        "  --book FILE              Opening book EPD (one position per line)\n"
        "  --skip-opening-plies N   Skip dumping positions until hply >= N (default 10)\n"
        "  --resign-plies K         Adjudicate winner if |score|>resign-cp for K plies (default 4)\n"
        "  --resign-cp CP           Adjudication threshold in cp (default 800)\n"
        "  --draw-plies K           Adjudicate draw if endgame stalls (default 8)\n"
        "  --draw-cp CP             Draw-score threshold in cp (default 8)\n"
        "  --max-plies N            Hard game-length cap (default 400)\n"
        "  --max-positions-per-game M  Sample cap per game (default 12; random subset)\n"
        "  --eval-qs-diff CP        Tactical filter: skip if |eval-qsearch|>CP (default 50)\n"
        "  --tt-mb M                TT size in MB (default 16)\n"
        "  --seed S                 RNG seed (default = time())\n"
        "  --verbose                Print per-game progress\n"
        "  --resume                 Continue from FILE.progresso if it exists (same RNG stream)\n"
        "  --smoke                  Run FEN round-trip smoke test and exit\n",
        argv0);
}

static void parse_args(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        const char* a = argv[i];
        #define ARG_INT(name, var)  else if (!strcmp(a, name) && i+1 < argc) var = atoi(argv[++i])
        #define ARG_STR(name, var)  else if (!strcmp(a, name) && i+1 < argc) var = argv[++i]
        if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(argv[0]); exit(0); }
        ARG_INT("--games",                    opt_games);
        ARG_INT("--depth-fixed",              opt_depth);
        ARG_INT("--time-per-move",            opt_time_ms);
        ARG_STR("--out",                      opt_out);
        ARG_STR("--book",                     opt_book);
        ARG_INT("--opening-plies",            opt_random_open_plies);
        ARG_INT("--skip-opening-plies",       opt_skip_open_plies);
        ARG_INT("--max-plies",                opt_max_plies);
        ARG_INT("--max-positions-per-game",   opt_max_pos_per_game);
        ARG_INT("--eval-qs-diff",             opt_eval_qs_diff_cp);
        ARG_INT("--resign-plies",             opt_resign_plies);
        ARG_INT("--resign-cp",                opt_resign_cp);
        ARG_INT("--draw-plies",               opt_draw_plies);
        ARG_INT("--draw-cp",                  opt_draw_cp);
        ARG_INT("--tt-mb",                    opt_tt_mb);
        else if (!strcmp(a, "--seed") && i+1 < argc) opt_seed = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(a, "--smoke"))   opt_smoke = true;
        else if (!strcmp(a, "--verbose")) opt_verbose = true;
        else if (!strcmp(a, "--resume"))  opt_resume = true;
        else {
            fprintf(stderr, "selfplay: unknown arg %s\n", a);
            usage(argv[0]);
            exit(1);
        }
        #undef ARG_INT
        #undef ARG_STR
    }
    if (opt_seed == 0) opt_seed = (unsigned)time(NULL);
}

static int smoke_test() {
    struct Case {
        const char* placement;
        const char* side;
        const char* castle;
        const char* ep;
        const char* hm;
        const char* fm;
        const char* expected;   // expected serialization output
    };

    Case cases[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR", "w", "KQkq", "-", "0", "1",
         "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"},
        // Mid-game with mixed castling and side-to-move black
        {"r3k2r/pp3ppp/2n1b3/8/8/2N1B3/PP3PPP/R3K2R", "b", "KQkq", "-", "0", "12",
         "r3k2r/pp3ppp/2n1b3/8/8/2N1B3/PP3PPP/R3K2R b KQkq - 0 1"},
        // No castling rights, advanced halfmove counter
        {"8/3kp3/1p3bp1/8/1B1P1PK1/4P3/8/8", "b", "-", "-", "0", "40",
         "8/3kp3/1p3bp1/8/1B1P1PK1/4P3/8/8 b - - 0 1"},
        // Asymmetric castling rights
        {"r3k2r/8/8/8/8/8/8/R3K2R", "w", "Kq", "-", "5", "20",
         "r3k2r/8/8/8/8/8/8/R3K2R w Kq - 5 1"},
    };
    const int N = (int)(sizeof(cases) / sizeof(cases[0]));

    int failed = 0;
    char buf[128];
    for (int i = 0; i < N; i++) {
        Case& c = cases[i];
        // setar_posicao takes non-const char* (legacy C-style); copy to mutable
        // buffers per call.
        char placement[80], side[2], castle[5], ep[3], hm[6], fm[6];
        strncpy(placement, c.placement, 79); placement[79] = '\0';
        strncpy(side,      c.side,      1);  side[1]  = '\0';
        strncpy(castle,    c.castle,    4);  castle[4]= '\0';
        strncpy(ep,        c.ep,        2);  ep[2]    = '\0';
        strncpy(hm,        c.hm,        5);  hm[5]    = '\0';
        strncpy(fm,        c.fm,        5);  fm[5]    = '\0';
        Update::setar_posicao(estado_principal, placement, side, castle, ep, hm, fm);

        Fen::serialize(buf);

        if (strcmp(buf, c.expected) != 0) {
            fprintf(stderr, "smoke FAIL [%d]:\n  expected: %s\n  got:      %s\n",
                    i, c.expected, buf);
            failed++;
        } else {
            fprintf(stderr, "smoke OK   [%d]: %s\n", i, buf);
        }
    }

    // EP-detection test: set up a position, apply a 2-square pawn push, and
    // check the EP field of the serialized output.
    {
        char placement[80] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR";
        char side[2] = "w", castle[5] = "KQkq", ep[3] = "-", hm[6] = "0", fm[6] = "1";
        Update::setar_posicao(estado_principal, placement, side, castle, ep, hm, fm);
        // e2-e4 (sq 12 → sq 28)
        if (!Update::fazer_lance(estado_principal, 12, 28)) {
            fprintf(stderr, "smoke FAIL: e2e4 illegal?\n");
            failed++;
        } else {
            Fen::serialize(buf);
            const char* want = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
            if (strcmp(buf, want) != 0) {
                fprintf(stderr, "smoke FAIL EP after e2e4:\n  expected: %s\n  got:      %s\n", want, buf);
                failed++;
            } else {
                fprintf(stderr, "smoke OK   EP after e2e4: %s\n", buf);
            }
        }
    }

    fprintf(stderr, "smoke: %d failures\n", failed);
    return failed;
}

// ---------------------------------------------------------------------------
// Opening book loader. EPD format: one position per line, first 4-6 whitespace-
// separated tokens parsed as FEN fields (placement, side, castle, ep, [hm, fm]).
// Trailing EPD operations (bm, id, c0, etc.) are ignored.

struct BookEntry {
    char placement[80];
    char side[2];
    char castle[5];
    char ep[3];
    char hm[6];
    char fm[6];
};

static std::vector<BookEntry> book;

// EPD opcodes (bm, id, c0, ...) can land in the hm/fm slots when the book
// omits halfmove/fullmove clocks (the norm for EPD, unlike full FEN) — only
// accept those tokens as clocks if they're actually numeric.
static bool is_plain_uint(const char* s) {
    if (!s || !*s) return false;
    for (const char* p = s; *p; p++) {
        if (!isdigit((unsigned char)*p)) return false;
    }
    return true;
}

static void load_book(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "selfplay: cannot open book %s\n", path);
        exit(1);
    }
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *tok = strtok(line, " \t\r\n");
        if (!tok || *tok == '#') continue;
        BookEntry e;
        strncpy(e.placement, tok, sizeof(e.placement) - 1); e.placement[sizeof(e.placement)-1] = '\0';

        tok = strtok(NULL, " \t\r\n");
        if (!tok) continue;
        strncpy(e.side, tok, sizeof(e.side) - 1); e.side[sizeof(e.side)-1] = '\0';

        tok = strtok(NULL, " \t\r\n");
        if (!tok) continue;
        strncpy(e.castle, tok, sizeof(e.castle) - 1); e.castle[sizeof(e.castle)-1] = '\0';

        tok = strtok(NULL, " \t\r\n");
        if (!tok) continue;
        strncpy(e.ep, tok, sizeof(e.ep) - 1); e.ep[sizeof(e.ep)-1] = '\0';

        tok = strtok(NULL, " \t\r\n");
        if (tok && is_plain_uint(tok)) {
            strncpy(e.hm, tok, sizeof(e.hm) - 1); e.hm[sizeof(e.hm)-1] = '\0';

            tok = strtok(NULL, " \t\r\n");
            strncpy(e.fm, (tok && is_plain_uint(tok)) ? tok : "1", sizeof(e.fm) - 1); e.fm[sizeof(e.fm)-1] = '\0';
        } else {
            // No hm/fm fields (plain EPD) — what follows is opcodes, not FEN data.
            strcpy(e.hm, "0");
            strcpy(e.fm, "1");
        }

        book.push_back(e);
    }
    fclose(f);
    fprintf(stderr, "selfplay: loaded %zu book positions from %s\n", book.size(), path);
}

// ---------------------------------------------------------------------------
// Legal-move enumeration helpers (used for termination + random opening plies).

// Counts legal moves for the current side. Side effects: regenerates
// Gen::lista_de_lances at Game::ply (caller must ensure ply is sane).
static int count_legal_moves() {
    Gen::gerar_lances(estado_principal, estado_principal.lado, estado_principal.xlado);
    int count = 0;
    for (int i = estado_principal.qntt_lances_totais[estado_principal.ply]; i < estado_principal.qntt_lances_totais[estado_principal.ply + 1]; i++) {
        const Gen::lance& m = estado_principal.lista_de_lances[i];
        if (Update::fazer_lance(estado_principal, m.inicio, m.destino, m.promove)) {
            Update::desfaz_lance(estado_principal);
            count++;
        }
    }
    return count;
}

// Picks and applies a random legal move. Returns false if no legal moves.
static bool apply_random_legal_move(std::mt19937& rng) {
    Gen::gerar_lances(estado_principal, estado_principal.lado, estado_principal.xlado);
    std::vector<int> legal_indices;
    for (int i = estado_principal.qntt_lances_totais[estado_principal.ply]; i < estado_principal.qntt_lances_totais[estado_principal.ply + 1]; i++) {
        const Gen::lance& m = estado_principal.lista_de_lances[i];
        if (Update::fazer_lance(estado_principal, m.inicio, m.destino, m.promove)) {
            Update::desfaz_lance(estado_principal);
            legal_indices.push_back(i);
        }
    }
    if (legal_indices.empty()) return false;
    const int pick = legal_indices[rng() % legal_indices.size()];
    const Gen::lance& m = estado_principal.lista_de_lances[pick];
    return Update::fazer_lance(estado_principal, m.inicio, m.destino, m.promove);
}

// ---------------------------------------------------------------------------
// Game-state helpers.

static bool side_to_move_in_check() {
    const int king_sq = Bitboard::bitscan(estado_principal.bit_pieces[estado_principal.lado][R]);
    return Attacks::casa_esta_sendo_atacada(estado_principal, estado_principal.xlado, king_sq);
}

// Insufficient material: both sides have 0 pawns + 0 rooks + 0 queens, and
// at most one minor piece each.
static bool insufficient_material() {
    if (estado_principal.bit_pieces[BRANCAS][P] | estado_principal.bit_pieces[PRETAS][P]) return false;
    if (estado_principal.bit_pieces[BRANCAS][T] | estado_principal.bit_pieces[PRETAS][T]) return false;
    if (estado_principal.bit_pieces[BRANCAS][D] | estado_principal.bit_pieces[PRETAS][D]) return false;
    const int white_minors = Bitboard::popcount(estado_principal.bit_pieces[BRANCAS][C])
                           + Bitboard::popcount(estado_principal.bit_pieces[BRANCAS][B]);
    const int black_minors = Bitboard::popcount(estado_principal.bit_pieces[PRETAS][C])
                           + Bitboard::popcount(estado_principal.bit_pieces[PRETAS][B]);
    return white_minors <= 1 && black_minors <= 1;
}

// Convert an engine score (from side-to-move's perspective) to white's
// perspective. We always log results from white's POV.
static int score_white_pov(int score, int side_to_move) {
    return (side_to_move == BRANCAS) ? score : -score;
}

// ---------------------------------------------------------------------------
// Per-game state reset.

static void reset_for_new_game() {
    Game::novo_jogo(estado_principal);
    Hash::limpar_tt();
    memset(estado_principal.historico_heuristica,  0, sizeof(estado_principal.historico_heuristica));
    memset(estado_principal.contraLance_heuristica,0, sizeof(estado_principal.contraLance_heuristica));
    memset(estado_principal.killers_primarios,     0, sizeof(estado_principal.killers_primarios));
    memset(estado_principal.killers_secundarios,   0, sizeof(estado_principal.killers_secundarios));
}

static void configure_search() {
    if (opt_depth > 0) {
        Interface::profundidade_fixa  = true;
        Interface::profundidade_maxima = opt_depth;
        Interface::tempo_fixo          = false;
        Interface::tempo_maximo        = 1 << 25;
    } else {
        Interface::profundidade_fixa   = false;
        Interface::profundidade_maxima = MAX_PLY - 2;
        Interface::tempo_fixo          = true;
        Interface::tempo_maximo        = opt_time_ms;
    }
}

// ---------------------------------------------------------------------------
// Game termination decision after a move was applied.
//
// Returns true if game is over and sets `result` to {1.0, 0.5, 0.0} from
// white's perspective. Adjudication uses recent-score history.

struct ScoreHistory {
    int recent[16];  // ring buffer of recent root scores (white POV)
    int count;
    void clear()       { count = 0; }
    void push(int cp)  { recent[count % 16] = cp; count++; }
    bool win_streak(int plies, int cp_threshold, int& winner_side) const {
        if (count < plies) return false;
        bool all_white = true, all_black = true;
        for (int k = 0; k < plies; k++) {
            const int s = recent[(count - 1 - k) % 16];
            if (s <  cp_threshold) all_white = false;
            if (s > -cp_threshold) all_black = false;
        }
        if (all_white) { winner_side = BRANCAS; return true; }
        if (all_black) { winner_side = PRETAS;  return true; }
        return false;
    }
    bool draw_streak(int plies, int cp_threshold) const {
        if (count < plies) return false;
        for (int k = 0; k < plies; k++) {
            const int s = recent[(count - 1 - k) % 16];
            if (std::abs(s) > cp_threshold) return false;
        }
        return true;
    }
};

// ---------------------------------------------------------------------------
// Main game loop.

static int play_one_game(FILE* out, std::mt19937& rng) {
    reset_for_new_game();

    // Opening setup
    if (!book.empty()) {
        const BookEntry& e = book[rng() % book.size()];
        char placement[80], side[2], castle[5], ep[3], hm[6], fm[6];
        strncpy(placement, e.placement, 79); placement[79] = '\0';
        strncpy(side,      e.side,      1);  side[1]  = '\0';
        strncpy(castle,    e.castle,    4);  castle[4]= '\0';
        strncpy(ep,        e.ep,        2);  ep[2]    = '\0';
        strncpy(hm,        e.hm,        5);  hm[5]    = '\0';
        strncpy(fm,        e.fm,        5);  fm[5]    = '\0';
        Update::setar_posicao(estado_principal, placement, side, castle, ep, hm, fm);
    }
    for (int p = 0; p < opt_random_open_plies; p++) {
        if (!apply_random_legal_move(rng)) break;
    }

    configure_search();

    std::vector<std::string> per_game_buffer;
    per_game_buffer.reserve(64);

    ScoreHistory sh;
    sh.clear();

    float result = 0.5f;
    bool decided = false;

    while (estado_principal.hply < opt_max_plies) {
        // Search this position.
        Search::pensar(estado_principal, false);

        const int side_at_root = estado_principal.lado;
        int from, to, promo, score_stm;
        if (estado_principal.lance_escolhido.inicio == estado_principal.lance_escolhido.destino) {
            estado_principal.ply = 0;
            const int legal = count_legal_moves();
            if (legal == 0) {
                if (side_to_move_in_check()) {
                    result = (side_at_root == BRANCAS) ? 0.0f : 1.0f;
                } else {
                    result = 0.5f;
                }
                decided = true;
                break;
            }
            // Fallback: first legal move from gerar_lances.
            Gen::gerar_lances(estado_principal, estado_principal.lado, estado_principal.xlado);
            const Gen::lance* picked = NULL;
            for (int i = estado_principal.qntt_lances_totais[estado_principal.ply]; i < estado_principal.qntt_lances_totais[estado_principal.ply + 1]; i++) {
                const Gen::lance& m = estado_principal.lista_de_lances[i];
                if (Update::fazer_lance(estado_principal, m.inicio, m.destino, m.promove)) {
                    Update::desfaz_lance(estado_principal);
                    picked = &estado_principal.lista_de_lances[i];
                    break;
                }
            }
            if (!picked) {
                // Shouldn't reach — legal > 0 above. Bail safely.
                result = 0.5f;
                decided = true;
                break;
            }
            from = picked->inicio; to = picked->destino; promo = picked->promove;
            score_stm = 0;
        } else {
            from      = estado_principal.lance_escolhido.inicio;
            to        = estado_principal.lance_escolhido.destino;
            promo     = estado_principal.lance_escolhido.promove;
            score_stm = estado_principal.score_escolhido;
        }

        // Quiet-position filters BEFORE applying the move.
        bool dump_this = (estado_principal.hply >= opt_skip_open_plies);
        if (dump_this) {
            if (side_to_move_in_check()) dump_this = false;
        }
        if (dump_this) {
            if (estado_principal.tabuleiro[to] != VAZIO) dump_this = false;  // capture
            if (promo != 0)                       dump_this = false;  // promotion
        }
        if (dump_this) {
            // Static eval vs qsearch divergence (tactical positions).
            const int eval_static = Eval::avaliar(estado_principal);
            const int eval_qs     = pesquisa_rapida(estado_principal, ALPHA_INICIAL, BETA_INICIAL);
            if (std::abs(eval_static - eval_qs) > opt_eval_qs_diff_cp) dump_this = false;
        }

        char fen_buf[128];
        if (dump_this) {
            Fen::serialize(fen_buf);
        }

        // Apply the bestmove.
        if (!Update::fazer_lance(estado_principal, from, to, promo)) {
            fprintf(stderr, "selfplay: illegal bestmove (hply=%d from=%d to=%d promo=%d)\n",
                    estado_principal.hply, from, to, promo);
            break;
        }

        // Post-move filter: did the move give check? If so, the pre-move
        // position was tactical (forcing) — skip.
        if (dump_this) {
            const int now_king_sq = Bitboard::bitscan(estado_principal.bit_pieces[estado_principal.lado][R]);
            if (Attacks::casa_esta_sendo_atacada(estado_principal, estado_principal.xlado, now_king_sq)) {
                dump_this = false;
            }
        }
        if (dump_this) {
            per_game_buffer.emplace_back(fen_buf);
        }

        // Record score for adjudication (always white POV).
        sh.push(score_white_pov(score_stm, side_at_root));

        // Termination: rules first.
        if (estado_principal.cinquenta >= 100)    { result = 0.5f; decided = true; break; }
        if (Game::checar_repeticoes(estado_principal)) { result = 0.5f; decided = true; break; }
        if (insufficient_material())   { result = 0.5f; decided = true; break; }

        // Termination: mate/stalemate via legal-move count for the new side.
        estado_principal.ply = 0;
        const int legal = count_legal_moves();
        if (legal == 0) {
            if (side_to_move_in_check()) {
                result = (estado_principal.lado == BRANCAS) ? 0.0f : 1.0f;
            } else {
                result = 0.5f;
            }
            decided = true;
            break;
        }

        // Termination: adjudication.
        int winner_side;
        if (sh.win_streak(opt_resign_plies, opt_resign_cp, winner_side)) {
            result = (winner_side == BRANCAS) ? 1.0f : 0.0f;
            decided = true;
            break;
        }
        if (sh.draw_streak(opt_draw_plies, opt_draw_cp)) {
            result = 0.5f;
            decided = true;
            break;
        }
    }

    if (!decided) {
        // Hit max-plies cap without a decisive result — call it a draw.
        result = 0.5f;
    }

    // Random-subsample if we collected more than max_pos_per_game.
    if ((int)per_game_buffer.size() > opt_max_pos_per_game) {
        std::shuffle(per_game_buffer.begin(), per_game_buffer.end(), rng);
        per_game_buffer.resize(opt_max_pos_per_game);
    }

    for (const auto& fen : per_game_buffer) {
        fprintf(out, "%s [%.1f]\n", fen.c_str(), result);
    }

    return (int)per_game_buffer.size();
}

// ---------------------------------------------------------------------------
// Resume support. After every game the positions are flushed and
// OUT.progresso is rewritten (tmp + rename) with the games played, the
// positions written, the output size in bytes and the RNG state. A resumed run
// truncates OUT to that size (dropping a game or line cut short by the
// interruption) and continues the same RNG stream, so with --depth-fixed it
// produces the same file as an uninterrupted run.

struct Progress {
    int games;
    int positions;
    long long bytes;
    std::string rng;
};

static std::string progress_path() {
    return std::string(opt_out) + ".progresso";
}

static bool load_progress(Progress& p) {
    std::ifstream f(progress_path().c_str());
    if (!f) return false;
    std::string key;
    if (!(f >> key >> p.games) || key != "jogos") return false;
    if (!(f >> key >> p.positions) || key != "posicoes") return false;
    if (!(f >> key >> p.bytes) || key != "bytes") return false;
    if (!(f >> key) || key != "rng") return false;
    std::getline(f, p.rng);
    return !p.rng.empty();
}

static void save_progress(int games, int positions, long long bytes, const std::mt19937& rng) {
    const std::string path = progress_path();
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp.c_str());
        f << "jogos " << games << "\n"
          << "posicoes " << positions << "\n"
          << "bytes " << bytes << "\n"
          << "rng " << rng << "\n";
        if (!f) {
            fprintf(stderr, "selfplay: cannot write %s\n", tmp.c_str());
            return;
        }
    }
    if (rename(tmp.c_str(), path.c_str()) != 0) {
        fprintf(stderr, "selfplay: cannot rename %s: %s\n", tmp.c_str(), strerror(errno));
    }
}

// ---------------------------------------------------------------------------
// Entry point.

int main(int argc, char** argv) {
    parse_args(argc, argv);

    fprintf(stderr, "selfplay: initializing engine...\n");
    Init::init();

    if (opt_smoke) {
        return smoke_test();
    }

    if (!travar_saida("selfplay", opt_out)) {
        return 1;
    }

    Hash::realocar_tt(opt_tt_mb);

    if (opt_book) {
        load_book(opt_book);
    }

    std::mt19937 rng(opt_seed);
    int first_game = 1;
    int total_positions = 0;
    FILE* out = NULL;

    Progress prog;
    if (opt_resume && load_progress(prog)) {
        // Drop whatever was written after the last completed game.
        if (truncate(opt_out, (off_t)prog.bytes) != 0) {
            fprintf(stderr, "selfplay: cannot truncate %s to %lld bytes: %s\n",
                    opt_out, prog.bytes, strerror(errno));
            return 1;
        }
        std::istringstream is(prog.rng);
        is >> rng;
        if (!is) {
            fprintf(stderr, "selfplay: corrupt RNG state in %s\n", progress_path().c_str());
            return 1;
        }
        first_game = prog.games + 1;
        total_positions = prog.positions;
        out = fopen(opt_out, "a");
        fprintf(stderr, "selfplay: resuming %s at game %d/%d (%d positions so far)\n",
                opt_out, first_game, opt_games, total_positions);
    } else {
        out = fopen(opt_out, "w");
        if (out) save_progress(0, 0, 0, rng);
    }
    if (!out) {
        fprintf(stderr, "selfplay: cannot open output %s: %s\n", opt_out, strerror(errno));
        return 1;
    }

    fprintf(stderr, "selfplay: playing %d games (TC: %s) → %s, seed=%u\n",
            opt_games,
            opt_depth > 0 ? "fixed-depth" : "fixed-time",
            opt_out, opt_seed);

    const time_t t0 = time(NULL);
    for (int g = first_game; g <= opt_games; g++) {
        const int n = play_one_game(out, rng);
        total_positions += n;
        fflush(out);
        save_progress(g, total_positions, (long long)ftello(out), rng);
        if (opt_verbose || g % 100 == 0) {
            const int done_now = g - first_game + 1;
            const long elapsed = (long)(time(NULL) - t0);
            const double gps   = elapsed > 0 ? (double)done_now / elapsed : 0.0;
            const long   eta   = gps > 0 ? (long)((opt_games - g) / gps) : 0;
            fprintf(stderr,
                "selfplay: game %d/%d | positions %d | %.1f games/s | elapsed %lds | ETA %lds\n",
                g, opt_games, total_positions, gps, elapsed, eta);
        }
    }

    fclose(out);
    fprintf(stderr, "selfplay: done — %d games, %d positions (%lds this run)\n",
            opt_games, total_positions, (long)(time(NULL) - t0));
    return 0;
}
