// capi_contadores: contadores de hardware (ciclos, instruções, desvios,
// branch-misses, loads/stores, misses de cache e TLB) medidos só em volta de
// Search::pensar nas FENs do bench. É o equivalente a `perf stat` sobre o
// `./capizero bench`, mas sem contar o Init nem o Hash::limpar_tt() de cada
// FEN (zerar 128 MB por posição domina os misses de cache e TLB de um
// `perf stat` sobre o processo inteiro).
//
//   macOS: API kperf/kperfdata (a mesma do Instruments). Precisa de root:
//          sudo ./capi_contadores [profundidade] [grupo...]
//   Linux: perf_event_open (sem root se kernel.perf_event_paranoid <= 2).
//
// Os eventos são medidos em grupos (o PMU tem poucos contadores); cada grupo
// repete o bench inteiro, que é determinístico (os nós são conferidos).
//
// Uso: capi_contadores [profundidade=11] [grupo ...]
//      grupos: desvios memoria (padrão: os dois)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <vector>
#include <string>

#include "init.h"
#include "interface.h"
#include "update.h"
#include "search.h"
#include "hash.h"
#include "estado.h"
#include "bench_fens.h"

typedef uint64_t u64;

struct Evento {
    const char *nome;      // nome exibido
    const char *apple;     // evento kpep (Apple Silicon), NULL = não existe
    int linux_tipo;        // PERF_TYPE_* (-1 = não existe)
    u64 linux_config;
};

struct Grupo {
    const char *nome;
    std::vector<Evento> eventos;
};

// -------------------------------------------------------------------------
// Back-ends

#if defined(__APPLE__)
#include <dlfcn.h>

// API privada (kperf.framework / kperfdata.framework), mesma interface usada
// pelo Instruments e por ferramentas como o kpc_demo de ibireme.
#define KPC_CLASS_FIXED_MASK        (1u << 0)
#define KPC_CLASS_CONFIGURABLE_MASK (1u << 1)
#define KPC_MAX_COUNTERS 32

typedef struct kpep_db kpep_db;
typedef struct kpep_config kpep_config;
typedef struct kpep_event kpep_event;

static int (*kpc_force_all_ctrs_set)(int);
static int (*kpc_force_all_ctrs_get)(int *);
static int (*kpc_set_counting)(uint32_t);
static int (*kpc_set_thread_counting)(uint32_t);
static int (*kpc_set_config)(uint32_t, u64 *);
static int (*kpc_get_thread_counters)(uint32_t, uint32_t, u64 *);
static int (*kpep_db_create)(const char *, kpep_db **);
static void (*kpep_db_free)(kpep_db *);
static int (*kpep_db_event)(kpep_db *, const char *, kpep_event **);
static int (*kpep_config_create)(kpep_db *, kpep_config **);
static void (*kpep_config_free)(kpep_config *);
static int (*kpep_config_force_counters)(kpep_config *);
static int (*kpep_config_add_event)(kpep_config *, kpep_event **, uint32_t, uint32_t *);
static int (*kpep_config_kpc_classes)(kpep_config *, uint32_t *);
static int (*kpep_config_kpc_count)(kpep_config *, size_t *);
static int (*kpep_config_kpc_map)(kpep_config *, size_t *, size_t);
static int (*kpep_config_kpc)(kpep_config *, u64 *, size_t);

#define CARREGAR(lib, f) do { \
        *(void **)(&f) = dlsym(lib, #f); \
        if (!f) { fprintf(stderr, "símbolo ausente: %s\n", #f); return false; } \
    } while (0)

static bool carregar_kperf(){
    void *kperf = dlopen("/System/Library/PrivateFrameworks/kperf.framework/kperf", RTLD_LAZY);
    void *kpd = dlopen("/System/Library/PrivateFrameworks/kperfdata.framework/kperfdata", RTLD_LAZY);
    if (!kperf || !kpd){
        fprintf(stderr, "não foi possível abrir kperf/kperfdata\n");
        return false;
    }
    CARREGAR(kperf, kpc_force_all_ctrs_set);
    CARREGAR(kperf, kpc_force_all_ctrs_get);
    CARREGAR(kperf, kpc_set_counting);
    CARREGAR(kperf, kpc_set_thread_counting);
    CARREGAR(kperf, kpc_set_config);
    CARREGAR(kperf, kpc_get_thread_counters);
    CARREGAR(kpd, kpep_db_create);
    CARREGAR(kpd, kpep_db_free);
    CARREGAR(kpd, kpep_db_event);
    CARREGAR(kpd, kpep_config_create);
    CARREGAR(kpd, kpep_config_free);
    CARREGAR(kpd, kpep_config_force_counters);
    CARREGAR(kpd, kpep_config_add_event);
    CARREGAR(kpd, kpep_config_kpc_classes);
    CARREGAR(kpd, kpep_config_kpc_count);
    CARREGAR(kpd, kpep_config_kpc_map);
    CARREGAR(kpd, kpep_config_kpc);
    return true;
}

struct Medidor {
    std::vector<Evento> ativos;
    size_t mapa[KPC_MAX_COUNTERS];
    uint32_t classes;
    u64 inicio[KPC_MAX_COUNTERS];

    // Configura os eventos; os que o processador não tem são descartados.
    bool configurar(const std::vector<Evento> &eventos){
        static bool carregado = carregar_kperf();
        if (!carregado) return false;

        int forcado = 0;
        if (kpc_force_all_ctrs_get(&forcado) != 0){
            fprintf(stderr, "kperf recusou o acesso: rode com sudo\n");
            return false;
        }
        kpep_db *db = NULL;
        if (kpep_db_create(NULL, &db) != 0){
            fprintf(stderr, "kpep_db_create falhou (processador sem base kpep?)\n");
            return false;
        }
        kpep_config *cfg = NULL;
        if (kpep_config_create(db, &cfg) != 0 || kpep_config_force_counters(cfg) != 0){
            fprintf(stderr, "kpep_config_create falhou\n");
            return false;
        }
        ativos.clear();
        for (size_t i = 0; i < eventos.size(); i++){
            kpep_event *ev = NULL;
            if (!eventos[i].apple || kpep_db_event(db, eventos[i].apple, &ev) != 0){
                fprintf(stderr, "aviso: evento %s indisponível neste processador\n", eventos[i].nome);
                continue;
            }
            uint32_t erro = 0;
            if (kpep_config_add_event(cfg, &ev, 0, &erro) != 0){
                fprintf(stderr, "aviso: evento %s não coube no PMU junto com os outros\n", eventos[i].nome);
                continue;
            }
            ativos.push_back(eventos[i]);
        }
        u64 regs[KPC_MAX_COUNTERS] = {0};
        size_t n_regs = 0;
        memset(mapa, 0, sizeof(mapa));
        if (kpep_config_kpc_classes(cfg, &classes) != 0
            || kpep_config_kpc_count(cfg, &n_regs) != 0
            || kpep_config_kpc_map(cfg, mapa, sizeof(mapa)) != 0
            || kpep_config_kpc(cfg, regs, sizeof(regs)) != 0){
            fprintf(stderr, "kpep_config_kpc* falhou\n");
            return false;
        }
        kpep_config_free(cfg);
        kpep_db_free(db);

        if (kpc_force_all_ctrs_set(1) != 0){
            fprintf(stderr, "kpc_force_all_ctrs_set falhou: rode com sudo\n");
            return false;
        }
        if ((classes & KPC_CLASS_CONFIGURABLE_MASK) && n_regs){
            if (kpc_set_config(classes, regs) != 0){
                fprintf(stderr, "kpc_set_config falhou\n");
                return false;
            }
        }
        if (kpc_set_counting(classes) != 0 || kpc_set_thread_counting(classes) != 0){
            fprintf(stderr, "kpc_set_counting falhou\n");
            return false;
        }
        return true;
    }

    void ler(u64 *saida){
        u64 brutos[KPC_MAX_COUNTERS] = {0};
        kpc_get_thread_counters(0, KPC_MAX_COUNTERS, brutos);
        for (size_t i = 0; i < ativos.size(); i++) saida[i] = brutos[mapa[i]];
    }

    void comecar(){ ler(inicio); }

    void parar(u64 *acumulado){
        u64 fim[KPC_MAX_COUNTERS];
        ler(fim);
        for (size_t i = 0; i < ativos.size(); i++) acumulado[i] += fim[i] - inicio[i];
    }

    void encerrar(){
        kpc_set_counting(0);
        kpc_set_thread_counting(0);
        kpc_force_all_ctrs_set(0);
    }
};

#elif defined(__linux__)
#include <errno.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <linux/perf_event.h>

struct Medidor {
    std::vector<Evento> ativos;
    std::vector<int> fds;
    int lider;

    bool configurar(const std::vector<Evento> &eventos){
        ativos.clear();
        fds.clear();
        lider = -1;
        for (size_t i = 0; i < eventos.size(); i++){
            if (eventos[i].linux_tipo < 0) continue;
            struct perf_event_attr attr;
            memset(&attr, 0, sizeof(attr));
            attr.size = sizeof(attr);
            attr.type = (uint32_t) eventos[i].linux_tipo;
            attr.config = eventos[i].linux_config;
            attr.disabled = (lider == -1) ? 1 : 0;
            attr.exclude_kernel = 1;
            attr.exclude_hv = 1;
            int fd = (int) syscall(__NR_perf_event_open, &attr, 0, -1, lider, 0);
            if (fd < 0){
                fprintf(stderr, "aviso: evento %s indisponível (perf_event_open: %s)\n",
                        eventos[i].nome, strerror(errno));
                continue;
            }
            if (lider == -1) lider = fd;
            fds.push_back(fd);
            ativos.push_back(eventos[i]);
        }
        if (lider == -1){
            fprintf(stderr, "nenhum contador disponível (veja /proc/sys/kernel/perf_event_paranoid)\n");
            return false;
        }
        return true;
    }

    void comecar(){
        ioctl(lider, PERF_EVENT_IOC_RESET, PERF_IOC_FLAG_GROUP);
        ioctl(lider, PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP);
    }

    void parar(u64 *acumulado){
        ioctl(lider, PERF_EVENT_IOC_DISABLE, PERF_IOC_FLAG_GROUP);
        for (size_t i = 0; i < fds.size(); i++){
            u64 v = 0;
            if (read(fds[i], &v, sizeof(v)) == (ssize_t) sizeof(v)) acumulado[i] += v;
        }
    }

    void encerrar(){
        for (size_t i = 0; i < fds.size(); i++) close(fds[i]);
    }
};

#define HW(x) PERF_TYPE_HARDWARE, PERF_COUNT_HW_##x
#define CACHE(c, op, res) PERF_TYPE_HW_CACHE, \
    (PERF_COUNT_HW_CACHE_##c | (PERF_COUNT_HW_CACHE_OP_##op << 8) | (PERF_COUNT_HW_CACHE_RESULT_##res << 16))
#else
#error "capi_contadores: só macOS (kperf) e Linux (perf_event_open)"
#endif

#if defined(__APPLE__)
#define HW(x) -1, 0
#define CACHE(c, op, res) -1, 0
#endif

// -------------------------------------------------------------------------
// Grupos. Ciclos e instruções entram em todos (contadores fixos), para
// conferir que as repetições do bench são comparáveis.

static Evento ev(const char *nome, const char *apple, int linux_tipo, u64 linux_config){
    Evento e = {nome, apple, linux_tipo, linux_config};
    return e;
}

static std::vector<Grupo> grupos(){
    std::vector<Grupo> g;

    Grupo d;
    d.nome = "desvios";
    d.eventos.push_back(ev("ciclos",               "FIXED_CYCLES",                HW(CPU_CYCLES)));
    d.eventos.push_back(ev("instrucoes",           "FIXED_INSTRUCTIONS",          HW(INSTRUCTIONS)));
    d.eventos.push_back(ev("desvios",              "INST_BRANCH",                 HW(BRANCH_INSTRUCTIONS)));
    d.eventos.push_back(ev("branch-misses",        "BRANCH_MISPRED_NONSPEC",      HW(BRANCH_MISSES)));
    d.eventos.push_back(ev("branch-misses-cond",   "BRANCH_COND_MISPRED_NONSPEC", -1, 0));
    d.eventos.push_back(ev("L1I-misses",           "L1I_CACHE_MISS_DEMAND",       CACHE(L1I, READ, MISS)));
    g.push_back(d);

    Grupo m;
    m.nome = "memoria";
    m.eventos.push_back(ev("ciclos",               "FIXED_CYCLES",                HW(CPU_CYCLES)));
    m.eventos.push_back(ev("instrucoes",           "FIXED_INSTRUCTIONS",          HW(INSTRUCTIONS)));
    m.eventos.push_back(ev("loads+stores",         "INST_LDST",                   -1, 0));
    m.eventos.push_back(ev("L1D-loads",            NULL,                          CACHE(L1D, READ, ACCESS)));
    m.eventos.push_back(ev("L1D-load-misses",      "L1D_CACHE_MISS_LD_NONSPEC",   CACHE(L1D, READ, MISS)));
    m.eventos.push_back(ev("L1D-store-misses",     "L1D_CACHE_MISS_ST_NONSPEC",   -1, 0));
    m.eventos.push_back(ev("cache-references",     NULL,                          HW(CACHE_REFERENCES)));
    m.eventos.push_back(ev("cache-misses",         NULL,                          HW(CACHE_MISSES)));
    m.eventos.push_back(ev("dTLB-misses",          "L2_TLB_MISS_DATA",            CACHE(DTLB, READ, MISS)));
    m.eventos.push_back(ev("ciclos-esperando-L1D", "LDST_UNIT_WAITING_OLD_L1D_CACHE_MISS", -1, 0));
    g.push_back(m);

    return g;
}

// -------------------------------------------------------------------------

static bool medir_grupo(const Grupo &g, int profundidade, unsigned long long &nos){
    Medidor medidor;
    if (!medidor.configurar(g.eventos)) return false;

    std::vector<u64> total(medidor.ativos.size(), 0);
    nos = 0;

    Interface::profundidade_maxima = profundidade;
    Interface::tempo_maximo = 1 << 25;
    Interface::profundidade_fixa = true;
    Interface::tempo_fixo = false;

    // Mesmo laço de Bench::run_standard_bench, com os contadores ligados só
    // durante Search::pensar.
    for (int i = 0; i < Bench::bench_fens_count; i++){
        Hash::limpar_tt();
        char posicao[128], lado[8], roques[8], ep[8], hm[8], fm[8];
        if (sscanf(Bench::bench_fens[i], "%127s %7s %7s %7s %7s %7s",
                   posicao, lado, roques, ep, hm, fm) < 6) continue;
        Update::setar_posicao(estado_principal, posicao, lado, roques, ep, hm, fm);

        medidor.comecar();
        Search::pensar(estado_principal, false);
        medidor.parar(&total[0]);
        nos += (unsigned long long) estado_principal.lances_avaliados;
    }
    medidor.encerrar();

    printf("\n[grupo %s] profundidade %d, %llu nós\n", g.nome, profundidade, nos);
    u64 ciclos = 0, instrucoes = 0;
    for (size_t i = 0; i < medidor.ativos.size(); i++){
        if (!strcmp(medidor.ativos[i].nome, "ciclos")) ciclos = total[i];
        if (!strcmp(medidor.ativos[i].nome, "instrucoes")) instrucoes = total[i];
    }
    for (size_t i = 0; i < medidor.ativos.size(); i++){
        printf("  %22s %16llu   %8.1f/nó", medidor.ativos[i].nome,
               (unsigned long long) total[i], nos ? (double) total[i] / nos : 0.0);
        if (instrucoes && strcmp(medidor.ativos[i].nome, "instrucoes") && strcmp(medidor.ativos[i].nome, "ciclos"))
            printf("   %7.2f por mil instr.", 1000.0 * total[i] / instrucoes);
        printf("\n");
    }
    if (ciclos && instrucoes) printf("  %22s %16.2f\n", "IPC", (double) instrucoes / ciclos);

    // Razões no estilo perf stat.
    for (size_t i = 0; i < medidor.ativos.size(); i++){
        const char *n = medidor.ativos[i].nome;
        const char *base = NULL;
        if (!strcmp(n, "branch-misses")) base = "desvios";
        if (!strcmp(n, "L1D-load-misses")) base = "L1D-loads";
        if (!strcmp(n, "cache-misses")) base = "cache-references";
        if (!strcmp(n, "ciclos-esperando-L1D")) base = "ciclos";
        if (!base) continue;
        for (size_t j = 0; j < medidor.ativos.size(); j++){
            if (!strcmp(medidor.ativos[j].nome, base) && total[j]){
                printf("  %22s %15.2f%% de %s\n", n, 100.0 * total[i] / total[j], base);
            }
        }
        // No Apple Silicon não há contador de loads isolado: usa loads+stores.
        if (!strcmp(n, "L1D-load-misses")){
            for (size_t j = 0; j < medidor.ativos.size(); j++){
                if (!strcmp(medidor.ativos[j].nome, "loads+stores") && total[j])
                    printf("  %22s %15.2f%% de loads+stores\n", n, 100.0 * total[i] / total[j]);
            }
        }
    }
    return true;
}

int main(int argc, char **argv){
    int profundidade = 11;
    std::vector<std::string> pedidos;
    for (int i = 1; i < argc; i++){
        if (atoi(argv[i]) > 0) profundidade = atoi(argv[i]);
        else pedidos.push_back(argv[i]);
    }

    Init::init();

    std::vector<Grupo> todos = grupos();
    unsigned long long nos_ref = 0;
    bool algum = false;
    for (size_t i = 0; i < todos.size(); i++){
        bool pedido = pedidos.empty();
        for (size_t j = 0; j < pedidos.size(); j++) if (pedidos[j] == todos[i].nome) pedido = true;
        if (!pedido) continue;
        unsigned long long nos = 0;
        if (!medir_grupo(todos[i], profundidade, nos)) return 1;
        if (algum && nos != nos_ref){
            printf("  AVISO: nós diferentes entre grupos (%llu vs %llu)\n", nos, nos_ref);
        }
        nos_ref = nos;
        algum = true;
    }
    if (!algum){
        fprintf(stderr, "grupo desconhecido; use: desvios memoria\n");
        return 1;
    }
    return 0;
}
