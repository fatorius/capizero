#ifndef FEN_SERIALIZER
#define FEN_SERIALIZER

namespace Fen {
    void serialize(char* out);
    bool posicao_valida(const char* placement, const char* side, const char* castle,
                        const char* ep, const char* hm);
}

#endif
