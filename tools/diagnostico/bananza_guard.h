// Variante de bananza_heap.h: protege la página que contiene la CABECERA (ptr-16)
// de una reserva muestreada. Cualquier escritura del juego en esa cabecera faults
// en la instrucción culpable. Se incluye en la unidad que define f_893fef0/f_8940110.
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
static struct Bloque { uint64_t ptr, bytes, pagina; } bloques[32];
static unsigned secuencia;

static void revisar(uint64_t liberado, Ctx *c) {
    for (unsigned i = 0; i < 32; ++i) {
        struct Bloque *b = &bloques[i];
        if (!b->ptr) continue;
        if (b->pagina && memcmp((void *)(b->ptr - 16), marca, sizeof marca)) {
            fprintf(stderr, "[guard] CABECERA ALTERADA ptr=%#lx bytes=%lu detector_lr=%#lx tid=%ld\n",
                    b->ptr, b->bytes, c->x[30], syscall(SYS_gettid));
        }
        if (b->ptr == liberado) {
            if (b->pagina && mprotect((void *)b->pagina, 4096, PROT_READ | PROT_WRITE)) perror("guard mprotect RW");
            *b = (struct Bloque){0};
        }
    }
}

static void real_reserva(Ctx *c);
void f_893fef0(Ctx *c) {
    uint64_t salida = c->x[1], pedido = ld64(salida), lr = c->x[30];
    int slot = -1;
    pthread_mutex_lock(&mutex_bloques);
    revisar(0, c);
    if (pedido && pedido <= UINT64_MAX / 2 && (++secuencia % 64 == 0))
        for (unsigned i = 0; i < 32; ++i)
            if (!bloques[i].ptr) { slot = i; bloques[i].bytes = 1; break; }
    pthread_mutex_unlock(&mutex_bloques);
    int guardar = slot >= 0 && getenv("NX_BANANZA_GUARD") && sysconf(_SC_PAGESIZE) == 4096;
    uint64_t extra = guardar ? 32768 : 0;
    if (slot >= 0) st64(salida, pedido + extra);
    real_reserva(c);
    if (slot < 0) return;
    pthread_mutex_lock(&mutex_bloques);
    uint64_t ptr = c->x[0], total = ld64(salida);
    bloques[slot].bytes = 0;
    if (ptr && total >= pedido + extra) {
        uint64_t B = guardar ? ((ptr + 16 + 8191 + 8192) & ~UINT64_C(4095)) : ptr;
        uint64_t usable = total - (B - ptr) - 16;
        if (guardar && usable >= pedido && B - ptr >= 4096) {
            uint64_t pagina = B - 4096;
            memcpy((void *)(B - 16), marca, sizeof marca);
            if (!mprotect((void *)pagina, 4096, PROT_READ)) {
                st64(salida, B);
                bloques[slot] = (struct Bloque){B, usable, pagina};
                if (secuencia <= 512)
                    fprintf(stderr, "[guard] armado ptr=%#lx B=%#lx bytes=%lu pagina=%#lx lr=%#lx\n",
                            ptr, B, usable, pagina, lr);
            } else {
                st64(salida, ptr);
            }
        } else {
            st64(salida, ptr);
        }
    } else {
        st64(salida, ptr);
    }
    pthread_mutex_unlock(&mutex_bloques);
}

void guard_antes_liberar(Ctx *c) {
    pthread_mutex_lock(&mutex_bloques);
    revisar(c->x[1], c);
    pthread_mutex_unlock(&mutex_bloques);
}
