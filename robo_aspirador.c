#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_MOTIVO 256

#ifdef __cplusplus
    #include <cstdlib>
    #define MALLOC(T, N) (T*)std::malloc(sizeof(T) * (N))
    #define FREE(P) std::free(P)
#else
    #define MALLOC(T, N) (T*)malloc(sizeof(T) * (N))
    #define FREE(P) free(P)
#endif

typedef struct {
    int r;
    int c;
} Ponto;

typedef enum {
    LIMPAR,
    MOVER_N,
    MOVER_S,
    MOVER_L,
    MOVER_O,
    FICAR
} Acao;

typedef struct {
    Acao *v;
    int cap;
    int ini;
    int sz;
} Log;

typedef struct {
    int N;
    int M;
    int T;
    char **g;
    Ponto S;
    int sujeira_total;
} Mapa;

typedef struct {
    int passos;
    int limpezas;
    int bloqueios;
    int riscos;
    int acoes_sem_progresso;
} Metricas;

void flush_stdin(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {}
}

void espera_enter(void) {
    int ch;
    printf("Pressione Enter para continuar...");
    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != EOF) {}
}

void log_init(Log *log, int cap) {
    log->v = MALLOC(Acao, cap);
    log->cap = cap;
    log->ini = 0;
    log->sz = 0;
}

void log_push(Log *log, Acao a) {
    if (log->cap <= 0) return;

    if (log->sz < log->cap) {
        log->v[(log->ini + log->sz) % log->cap] = a;
        log->sz++;
    } else {
        log->v[log->ini] = a;
        log->ini = (log->ini + 1) % log->cap;
    }
}

void log_free(Log *log) {
    if (log->v != NULL) {
        FREE(log->v);
        log->v = NULL;
    }
    log->cap = 0;
    log->ini = 0;
    log->sz = 0;
}

const char *nome_acao(Acao a) {
    switch (a) {
        case LIMPAR: return "LIMPAR";
        case MOVER_N: return "MOVER NORTE";
        case MOVER_S: return "MOVER SUL";
        case MOVER_L: return "MOVER LESTE";
        case MOVER_O: return "MOVER OESTE";
        case FICAR: return "FICAR";
        default: return "DESCONHECIDA";
    }
}

int dentro(const Mapa *m, int r, int c) {
    return r >= 0 && r < m->N && c >= 0 && c < m->M;
}

int eh_sujo(const Mapa *m, int r, int c) {
    return dentro(m, r, c) && m->g[r][c] == '*';
}

int eh_bloqueio(const Mapa *m, int r, int c) {
    return !dentro(m, r, c) || m->g[r][c] == '#';
}

int eh_transitavel(const Mapa *m, int r, int c) {
    return dentro(m, r, c) && m->g[r][c] != '#';
}

int linha_valida(const char *linha, int M) {
    int i;
    if ((int)strlen(linha) != M) return 0;
    for (i = 0; i < M; i++) {
        char ch = linha[i];
        if (!(ch == '.' || ch == '*' || ch == '#' || ch == 'S' || ch == '!')) {
            return 0;
        }
    }
    return 1;
}

void imprimir_mapa(const Mapa *m, Ponto pos) {
    int i, j;
    printf("\nMapa atual:\n");
    for (i = 0; i < m->N; i++) {
        for (j = 0; j < m->M; j++) {
            if (i == pos.r && j == pos.c) {
                putchar('R');
            } else {
                putchar(m->g[i][j]);
            }
        }
        putchar('\n');
    }
}

Acao decide_reflex(const Mapa *m, Ponto pos, int *dir_h, char *motivo, size_t tam_motivo) {
    if (eh_sujo(m, pos.r, pos.c)) {
        snprintf(motivo, tam_motivo,
                 "Regra 1: a celula atual esta suja, entao a acao escolhida foi LIMPAR.");
        return LIMPAR;
    }

    if (eh_sujo(m, pos.r - 1, pos.c)) {
        snprintf(motivo, tam_motivo,
                 "Regra 2: existe sujeira no vizinho NORTE, entao o robo se move para cima.");
        return MOVER_N;
    }
    if (eh_sujo(m, pos.r + 1, pos.c)) {
        snprintf(motivo, tam_motivo,
                 "Regra 2: existe sujeira no vizinho SUL, entao o robo se move para baixo.");
        return MOVER_S;
    }
    if (eh_sujo(m, pos.r, pos.c + 1)) {
        snprintf(motivo, tam_motivo,
                 "Regra 2: existe sujeira no vizinho LESTE, entao o robo se move para a direita.");
        return MOVER_L;
    }
    if (eh_sujo(m, pos.r, pos.c - 1)) {
        snprintf(motivo, tam_motivo,
                 "Regra 2: existe sujeira no vizinho OESTE, entao o robo se move para a esquerda.");
        return MOVER_O;
    }

    if (*dir_h >= 0) {
        if (eh_transitavel(m, pos.r, pos.c + 1)) {
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): a direcao atual da varredura e LESTE, entao o robo segue para a direita.");
            return MOVER_L;
        }
        if (eh_transitavel(m, pos.r + 1, pos.c)) {
            *dir_h = -1;
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): LESTE bloqueado, entao o robo desce e inverte a varredura para OESTE.");
            return MOVER_S;
        }
        if (eh_transitavel(m, pos.r, pos.c - 1)) {
            *dir_h = -1;
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): sem poder ir a LESTE nem descer, o robo recua para OESTE para contornar o obstaculo.");
            return MOVER_O;
        }
    } else {
        if (eh_transitavel(m, pos.r, pos.c - 1)) {
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): a direcao atual da varredura e OESTE, entao o robo segue para a esquerda.");
            return MOVER_O;
        }
        if (eh_transitavel(m, pos.r + 1, pos.c)) {
            *dir_h = 1;
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): OESTE bloqueado, entao o robo desce e inverte a varredura para LESTE.");
            return MOVER_S;
        }
        if (eh_transitavel(m, pos.r, pos.c + 1)) {
            *dir_h = 1;
            snprintf(motivo, tam_motivo,
                     "Regra 3 (zig-zag): sem poder ir a OESTE nem descer, o robo recua para LESTE para contornar o obstaculo.");
            return MOVER_L;
        }
    }

    if (eh_transitavel(m, pos.r - 1, pos.c)) {
        snprintf(motivo, tam_motivo,
                 "Fallback: sem opcao no zig-zag, tenta NORTE como movimento alternativo.");
        return MOVER_N;
    }
    if (eh_transitavel(m, pos.r + 1, pos.c)) {
        snprintf(motivo, tam_motivo,
                 "Fallback: sem opcao anterior, tenta SUL como movimento alternativo.");
        return MOVER_S;
    }
    if (eh_transitavel(m, pos.r, pos.c + 1)) {
        snprintf(motivo, tam_motivo,
                 "Fallback: sem opcao vertical, tenta LESTE como movimento alternativo.");
        return MOVER_L;
    }
    if (eh_transitavel(m, pos.r, pos.c - 1)) {
        snprintf(motivo, tam_motivo,
                 "Fallback: sem opcao vertical, tenta OESTE como movimento alternativo.");
        return MOVER_O;
    }

    snprintf(motivo, tam_motivo,
             "Fallback final: nao ha nenhuma celula transitavel ao redor, entao o robo fica parado.");
    return FICAR;
}

int aplicar_acao(Mapa *m, Ponto *pos, Acao a, Metricas *met) {
    int nr = pos->r;
    int nc = pos->c;
    int efetiva = 1;

    if (a == LIMPAR) {
        if (m->g[pos->r][pos->c] == '*') {
            m->g[pos->r][pos->c] = '.';
            m->sujeira_total--;
            met->limpezas++;
            met->acoes_sem_progresso = 0;
        } else {
            met->acoes_sem_progresso++;
        }
        return 1;
    }

    switch (a) {
        case MOVER_N: nr--; break;
        case MOVER_S: nr++; break;
        case MOVER_L: nc++; break;
        case MOVER_O: nc--; break;
        case FICAR:
            met->acoes_sem_progresso++;
            return 1;
        default:
            met->acoes_sem_progresso++;
            return 0;
    }

    if (eh_bloqueio(m, nr, nc)) {
        met->bloqueios++;
        met->acoes_sem_progresso++;
        efetiva = 0;
    } else {
        pos->r = nr;
        pos->c = nc;
        if (m->g[nr][nc] == '!') {
            met->riscos++;
        }
        met->acoes_sem_progresso = 0;
    }

    return efetiva;
}

void liberar_mapa(Mapa *m) {
    int i;
    if (m->g != NULL) {
        for (i = 0; i < m->N; i++) {
            if (m->g[i] != NULL) {
                FREE(m->g[i]);
            }
        }
        FREE(m->g);
        m->g = NULL;
    }
}

int encontrar_inicio_alternativo(Mapa *m) {
    int i, j;
    for (i = 0; i < m->N; i++) {
        for (j = 0; j < m->M; j++) {
            if (m->g[i][j] == '.' || m->g[i][j] == '*' || m->g[i][j] == '!') {
                m->S.r = i;
                m->S.c = j;
                return 1;
            }
        }
    }
    m->S.r = 0;
    m->S.c = 0;
    return 0;
}

int main(void) {
    Mapa m;
    Ponto pos;
    Metricas met;
    Log log;
    int passo_a_passo;
    int i, j;
    int tem_S = 0;
    char buffer[2048];
    clock_t inicio, fim;
    double tempo_cpu;
    int mostrar_final;
    int sujeira_inicial;
    int dir_h = 1;

    memset(&m, 0, sizeof(Mapa));
    memset(&met, 0, sizeof(Metricas));
    memset(&log, 0, sizeof(Log));

    printf("=== Robo Aspirador como Agente Reflex em C ===\n");
    printf("Informe N M T (linhas, colunas e limite de passos):\n");

    if (scanf("%d %d %d", &m.N, &m.M, &m.T) != 3) {
        printf("Erro: nao foi possivel ler N, M e T.\n");
        return 1;
    }

    if (m.N <= 0 || m.M <= 0 || m.T < 0) {
        printf("Erro: N e M devem ser positivos e T deve ser maior ou igual a zero.\n");
        return 1;
    }

    flush_stdin();

    m.g = MALLOC(char*, m.N);
    if (m.g == NULL) {
        printf("Erro de memoria ao alocar linhas do mapa.\n");
        return 1;
    }
    for (i = 0; i < m.N; i++) m.g[i] = NULL;

    printf("Digite %d linhas do mapa, cada uma com exatamente %d caracteres usando . * # S e opcionalmente !\n", m.N, m.M);

    for (i = 0; i < m.N; i++) {
        m.g[i] = MALLOC(char, m.M + 1);
        if (m.g[i] == NULL) {
            printf("Erro de memoria ao alocar a linha %d do mapa.\n", i + 1);
            liberar_mapa(&m);
            return 1;
        }

        while (1) {
            printf("Linha %d: ", i + 1);
            if (fgets(buffer, sizeof(buffer), stdin) == NULL) {
                printf("Erro na leitura da linha %d.\n", i + 1);
                liberar_mapa(&m);
                return 1;
            }

            buffer[strcspn(buffer, "\r\n")] = '\0';

            if (!linha_valida(buffer, m.M)) {
                printf("Linha invalida. Ela deve ter exatamente %d caracteres e usar apenas . * # S !\n", m.M);
                continue;
            }

            strcpy(m.g[i], buffer);
            break;
        }

        for (j = 0; j < m.M; j++) {
            if (m.g[i][j] == 'S') {
                m.S.r = i;
                m.S.c = j;
                m.g[i][j] = '.';
                tem_S = 1;
            } else if (m.g[i][j] == '*') {
                m.sujeira_total++;
            }
        }
    }

    if (!tem_S) {
        int ok = encontrar_inicio_alternativo(&m);
        if (ok) {
            printf("Aviso: nenhuma posicao S foi informada. O programa escolheu (%d, %d) como inicio.\n", m.S.r, m.S.c);
        } else {
            printf("Aviso: nao foi possivel achar uma celula ideal; usando (0, 0).\n");
        }
    }

    printf("Deseja modo passo-a-passo? (1=sim, 0=nao): ");
    if (scanf("%d", &passo_a_passo) != 1) {
        printf("Erro ao ler a escolha do modo de execucao.\n");
        liberar_mapa(&m);
        return 1;
    }
    flush_stdin();

    log_init(&log, 64);
    pos = m.S;
    sujeira_inicial = m.sujeira_total;

    if (passo_a_passo) {
        printf("\nModo passo-a-passo ativado. O robo sera mostrado como R.\n");
        imprimir_mapa(&m, pos);
        espera_enter();
    }

    inicio = clock();

    for (i = 0; i < m.T; i++) {
        char motivo[MAX_MOTIVO];
        Acao a;
        int ok;

        if (m.sujeira_total == 0) {
            break;
        }

        a = decide_reflex(&m, pos, &dir_h, motivo, sizeof(motivo));
        ok = aplicar_acao(&m, &pos, a, &met);
        met.passos++;
        log_push(&log, a);

        if (passo_a_passo) {
            printf("\nPasso %d\n", met.passos);
            printf("Acao: %s\n", nome_acao(a));
            printf("Motivo: %s\n", motivo);
            printf("Resultado: %s\n", ok ? "ok" : "bloqueado");
            imprimir_mapa(&m, pos);
            printf("Metricas parciais -> sujeira restante: %d | limpezas: %d | bloqueios: %d | riscos: %d\n",
                   m.sujeira_total, met.limpezas, met.bloqueios, met.riscos);
            espera_enter();
        }
    }

    fim = clock();
    tempo_cpu = (double)(fim - inicio) / CLOCKS_PER_SEC;

    printf("\n=== Resultado final ===\n");
    printf("Passos executados: %d\n", met.passos);
    printf("Limite de passos T: %d\n", m.T);
    printf("Limpezas realizadas: %d\n", met.limpezas);
    printf("Tentativas bloqueadas: %d\n", met.bloqueios);
    printf("Entradas em risco (!): %d\n", met.riscos);
    printf("Sujeira inicial: %d\n", sujeira_inicial);
    printf("Sujeira restante: %d\n", m.sujeira_total);
    if (sujeira_inicial > 0) {
        double perc = 100.0 * (sujeira_inicial - m.sujeira_total) / sujeira_inicial;
        printf("Porcentagem removida: %.2f%%\n", perc);
    } else {
        printf("Porcentagem removida: 100.00%%\n");
    }
    printf("Tempo de CPU: %.6f s\n", tempo_cpu);
    printf("Posicao final do robo: (%d, %d)\n", pos.r, pos.c);

    printf("\nDeseja ver o mapa final? (1=sim, 0=nao): ");
    if (scanf("%d", &mostrar_final) == 1 && mostrar_final == 1) {
        imprimir_mapa(&m, pos);
    }

    log_free(&log);
    liberar_mapa(&m);
    return 0;
}
