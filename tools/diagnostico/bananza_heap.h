// Incluir en la unidad generada que contiene ambos callbacks del asignador.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include "nxrt.h"

static const unsigned char marca[16] = {
    0xd2, 0x58, 0x72, 0xf9, 0x38, 0xad, 0x47, 0xcc,
    0x59, 0xed, 0xe2, 0x73, 0xf1, 0x82, 0x68, 0xbc
};
static pthread_mutex_t mutex_bloques = PTHREAD_MUTEX_INITIALIZER;
static struct Bloque { uint64_t ptr, bytes, lr, pagina; unsigned char hdr[16]; } bloques[64];
static unsigned secuencia;

static void bananza_revisar(uint64_t liberado, Ctx *c) {
    for (unsigned i = 0; i < 64; ++i) {
        struct Bloque *b = &bloques[i];
        if (!b->ptr) continue;
        if (b->hdr[0] && memcmp((void *)(b->ptr - 16), b->hdr, 16)) {
            fprintf(stderr, "[canario-cabecera] CAMBIO ptr=%#lx bytes=%lu reserva_lr=%#lx detector_lr=%#lx tid=%ld\n",
                    b->ptr, b->bytes, b->lr, c->x[30], syscall(SYS_gettid));
            memset(b->hdr, 0, 16);  // avisar una sola vez
        }
        if (memcmp((void *)(b->ptr + b->bytes), marca, sizeof marca)) {
            fprintf(stderr, "[canario] alterado bloque=%#lx bytes=%lu reserva_lr=%#lx detector_lr=%#lx detector_tid=%ld\n",
                    b->ptr, b->bytes, b->lr, c->x[30], syscall(SYS_gettid));
            abort();
        }
        if (b->ptr == liberado) {
            if (b->pagina && mprotect((void *)b->pagina, 4096, PROT_READ | PROT_WRITE)) {
                perror("mprotect al liberar");
                abort();
            }
            *b = (struct Bloque){0};
        }
    }
}

static void bananza_reserva_real(Ctx *);
void f_893fef0(Ctx *c) {
    uint64_t salida = c->x[1], pedido = ld64(salida), lr = c->x[30];
    int slot = -1;
    pthread_mutex_lock(&mutex_bloques);
    bananza_revisar(0, c);
    if (pedido && pedido <= UINT64_MAX / 2 && (++secuencia % 8 == 0)) {
        for (unsigned i = 0; i < 64; ++i) {
            if (!bloques[i].ptr && !bloques[i].bytes) {
                slot = i;
                bloques[i].bytes = 1; // apartado mientras se ejecuta el callback
                break;
            }
        }
    }
    pthread_mutex_unlock(&mutex_bloques);
    // Dos páginas permiten alinear la barrera incluso con un bloque sin alinear.
    int proteger = slot >= 0 && getenv("NX_BANANZA_BARRERA") && sysconf(_SC_PAGESIZE) == 4096;
    uint64_t extra = sizeof marca + (proteger ? 8192 : 0);
    if (slot >= 0) st64(salida, pedido + extra);
    bananza_reserva_real(c);
    if (slot < 0) return;
    pthread_mutex_lock(&mutex_bloques);
    uint64_t ptr = c->x[0], total = ld64(salida);
    bloques[slot].bytes = 0;
    if (ptr && total >= pedido + extra) {
        uint64_t bytes = total - sizeof marca;
        uint64_t pagina = 0;
        if (proteger) {
            uint64_t inicio = (ptr + total - 4096) & ~UINT64_C(4095);
            memcpy((void *)inicio, marca, sizeof marca);
            if (!mprotect((void *)inicio, 4096, PROT_READ)) {
                pagina = inicio;
                bytes = inicio - ptr;
            }
        }
        if (!pagina) memcpy((void *)(ptr + bytes), marca, sizeof marca);
        st64(salida, bytes);
        bloques[slot] = (struct Bloque){ptr, bytes, lr, pagina, {0}};
        memcpy(bloques[slot].hdr, (const void *)(ptr - 16), 16);
        if (secuencia <= 1024)
            fprintf(stderr, "[canario] armado bloque=%#lx bytes=%lu reserva_lr=%#lx pagina=%#lx\n", ptr, bytes, lr, pagina);
    }
    pthread_mutex_unlock(&mutex_bloques);
}

static void bananza_antes_de_liberar(Ctx *c) {
    pthread_mutex_lock(&mutex_bloques);
    bananza_revisar(c->x[1], c);
    pthread_mutex_unlock(&mutex_bloques);
}
