#include <stdio.h>

#include "bitboard.h"
#include "gen.h"
#include "eval.h"
#include "game.h"
#include "hash.h"
#include "interface.h"
#include "tests.h"
#include "init.h"

int main(){
    printf("capizero %s por Hugo Souza 2026\n", CAPIZERO_VERSION);
    printf("build %d \n", BUILDNO);
    printf("compilado em %s \n\n", __TIMESTAMP__);
    printf("executando testes unitários \n\n\n");

    Init::init();

    Tests::test1();
    Tests::test2();
    Tests::test3();
    Tests::test4();
    Tests::test5();
    Tests::test6();
    Tests::test7();
    Tests::test8();
    Tests::test9();
    Tests::test10();
    Tests::test11();
    Tests::test12();
    Tests::test13();

    Hash::liberar_memoria();

    return 0;
}