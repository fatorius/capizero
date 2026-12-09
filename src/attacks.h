#ifndef ATTACKS
#define ATTACKS

#include <cstdint>

struct Estado;

namespace Attacks{
    bool casa_esta_sendo_atacada(const Estado &est, const int l, const int casa);
    // Peças do lado a jogar cravadas no próprio rei: a única peça entre o
    // rei e uma torre/dama (coluna, fileira) ou bispo/dama (diagonal) inimiga.
    uint64_t cravadas(const Estado &est);
    int menor_atacante(const Estado &est, const int l, const int xl, const int casa);
    int see(const Estado &est, int from, int to, int captured_piece, int side);
};

#endif