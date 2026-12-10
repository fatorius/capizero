#include "fen_serializer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "consts.h"
#include "bitboard.h"
#include "game.h"
#include "estado.h"

void Fen::serialize(char* out) {
    int pos = 0;

    // 1. Piece placement: ranks 7 (rank 8 in algebraic) → 0, files 0 → 7.
    //    Square index = rank * 8 + file (matches the convention in
    //    Update::setar_posicao). Empty runs compress to a single digit.
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            const int sq = rank * 8 + file;
            const int piece = estado_principal.tabuleiro[sq];
            if (piece == VAZIO) {
                empty++;
                continue;
            }
            if (empty > 0) {
                out[pos++] = '0' + empty;
                empty = 0;
            }
            char c = Consts::piece_char[piece];
            // Consts::piece_char is uppercase by default. Lowercase for black.
            if (estado_principal.bit_lados[PRETAS] & Bitboard::mask[sq]) {
                c = c + ('a' - 'A');
            }
            out[pos++] = c;
        }
        if (empty > 0) {
            out[pos++] = '0' + empty;
        }
        if (rank > 0) {
            out[pos++] = '/';
        }
    }

    out[pos++] = ' ';

    // 2. Side to move.
    out[pos++] = (estado_principal.lado == BRANCAS) ? 'w' : 'b';

    out[pos++] = ' ';

    // 3. Castling rights, in canonical KQkq order.
    if (estado_principal.roque == 0) {
        out[pos++] = '-';
    } else {
        if (estado_principal.roque & BRANCAS_ROQUE_MENOR) out[pos++] = 'K';
        if (estado_principal.roque & BRANCAS_ROQUE_MAIOR) out[pos++] = 'Q';
        if (estado_principal.roque & PRETAS_ROQUE_MENOR)  out[pos++] = 'k';
        if (estado_principal.roque & PRETAS_ROQUE_MAIOR)  out[pos++] = 'q';
    }

    out[pos++] = ' ';

    // 4. En passant target. 
    bool ep_emitted = false;
    if (estado_principal.hply > 1) {
        const Game::jogo& last = estado_principal.lista_do_jogo[estado_principal.hply - 1];
        const int piece_at_dest = estado_principal.tabuleiro[last.destino];
        if (piece_at_dest == P && std::abs(last.destino - last.inicio) == 16) {
            const int ep_sq = (last.inicio + last.destino) / 2;
            const int ep_file = ep_sq & 7;
            const int ep_rank = ep_sq >> 3;
            out[pos++] = 'a' + ep_file;
            out[pos++] = '1' + ep_rank;
            ep_emitted = true;
        }
    }
    if (!ep_emitted) {
        out[pos++] = '-';
    }

    out[pos++] = ' ';

    // 5. Halfmove clock.
    pos += std::sprintf(out + pos, "%d", estado_principal.cinquenta);

    out[pos++] = ' ';

    // 6. Fullmove number. 
    pos += std::sprintf(out + pos, "%d", (estado_principal.hply + 1) / 2);

    out[pos] = '\0';
}

// Checks the FEN fields before Update::setar_posicao, which trusts its input:
// a placement without kings crashes the search, a short one leaves half the
// board empty, and a non-numeric halfmove clock makes std::stoi throw.
// Requires 8 ranks of 8 squares, exactly one king per side, no pawn on the
// first or last rank, side w/b, castling "-" or a subset of KQkq, en passant
// "-" or a 3rd/6th-rank square, and a numeric halfmove clock.
bool Fen::posicao_valida(const char* placement, const char* side, const char* castle,
                         const char* ep, const char* hm) {
    int fileira = 7, casas = 0, reis_brancos = 0, reis_pretos = 0;
    for (const char* c = placement; *c; c++) {
        if (*c == '/') {
            if (casas != 8 || fileira == 0) return false;
            fileira--;
            casas = 0;
        } else if (*c >= '1' && *c <= '8') {
            casas += *c - '0';
            if (casas > 8) return false;
        } else {
            if (!std::strchr("PNBRQKpnbrqk", *c)) return false;
            if ((*c == 'P' || *c == 'p') && (fileira == 0 || fileira == 7)) return false;
            if (*c == 'K') reis_brancos++;
            if (*c == 'k') reis_pretos++;
            if (++casas > 8) return false;
        }
    }
    if (fileira != 0 || casas != 8) return false;
    if (reis_brancos != 1 || reis_pretos != 1) return false;

    if (std::strcmp(side, "w") != 0 && std::strcmp(side, "b") != 0) return false;

    if (std::strcmp(castle, "-") != 0) {
        if (!*castle || std::strlen(castle) > 4) return false;
        for (const char* c = castle; *c; c++) {
            if (!std::strchr("KQkq", *c)) return false;
        }
    }

    if (std::strcmp(ep, "-") != 0) {
        if (std::strlen(ep) != 2 || ep[0] < 'a' || ep[0] > 'h' ||
            (ep[1] != '3' && ep[1] != '6')) return false;
    }

    if (!*hm || std::strlen(hm) > 4) return false;
    for (const char* c = hm; *c; c++) {
        if (*c < '0' || *c > '9') return false;
    }
    return true;
}
