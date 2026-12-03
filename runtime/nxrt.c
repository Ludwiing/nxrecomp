// Runtime de nxrecomp: carga la imagen del módulo en su dirección de la Switch,
// lo que el código traducido no puede hacer solo: registros de sistema, trampas, el reloj.
#define _GNU_SOURCE
#include "nxrt.h"
#include "nxkern.h"

#include <signal.h>
#include <dlfcn.h>
#include <ucontext.h>
#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

// El contador de la Switch va a 19,2 MHz; el SDK de Switch 2 lo convierte a 31,25 MHz (32 ns por tick:
// nn::os::GetSystemTickFrequency responde 0x1dcd650). Con la frecuencia de Switch 1 un juego de Switch 2 mide
// cada cuadro 1,63 veces más corto y su control de cuadros se queda en 20 o 30 fps (hallado por nxnative).
uint64_t nx_tick_hz(void) {
    static uint64_t hz;
    if (!hz) {
        const char *p = getenv("NX_PLATAFORMA"); // lo pone NX2Linux según el NPDM/ExeFS
        hz = p && !strcmp(p, "switch2") ? 31250000ull : 19200000ull;
    }
    return hz;
}

uint64_t nx_ticks_de_ns(uint64_t ns) {
    uint64_t hz = nx_tick_hz();
    return ns / 1000000000ull * hz + ns % 1000000000ull * hz / 1000000000ull;
}

void nx_map_fixed(uint64_t addr, uint64_t size, const char *what) {
    void *p = mmap((void *)(uintptr_t)addr, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED || p != (void *)(uintptr_t)addr) {
        fprintf(stderr, "[nxrt] no pude mapear %s en 0x%llx (%llu bytes)\n", what,
                (unsigned long long)addr, (unsigned long long)size);
        exit(1);
    }
}

uint64_t nx_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

void nx_clock_gettime(Ctx *c) {
    struct timespec ts;
    int r = clock_gettime((clockid_t)(int)c->x[0], &ts);
    if (r == 0) {
        st64(c->x[1], (uint64_t)ts.tv_sec);
        st64(c->x[1] + 8, (uint64_t)ts.tv_nsec);
    }
    c->x[0] = (uint64_t)(uint32_t)r;
}

uint64_t nx_ticks(void) {
    return nx_ticks_de_ns(nx_now_ns());
}

uint64_t nx_mrs(Ctx *c, int reg) {
    switch (reg) {
    case NX_TPIDR_EL0: return c->tpidr;
    case NX_TPIDRRO_EL0: return c->tpidrro;
    case NX_CNTFRQ_EL0: return nx_tick_hz();
    case NX_CNTPCT_EL0:
    case NX_CNTVCT_EL0: return nx_ticks();
    case NX_DCZID_EL0: return 4; // DC ZVA borra bloques de 64 bytes
    case NX_NZCV: return (uint64_t)c->n << 31 | (uint64_t)c->z << 30 | (uint64_t)c->c << 29 | (uint64_t)c->v << 28;
    case NX_FPCR: return c->fpcr;
    case NX_FPSR: return c->fpsr;
    case NX_CTR_EL0: return 0x8444c004; // líneas de caché de 64 bytes, como el Cortex-A57
    }
    return 0;
}

void nx_msr(Ctx *c, int reg, uint64_t v) {
    switch (reg) {
    case NX_TPIDR_EL0:
        c->tpidr = v;
        if (getenv("NX_TRACE_TLS")) {
            uint64_t hook_tp = 0;
            if (c->tpidrro) memcpy(&hook_tp, (const void *)(uintptr_t)(c->tpidrro + 0x1f0), sizeof hook_tp);
            fprintf(stderr, "[tls] TP write ctx=%p tpidrro=%#llx TLR+1f0=%#llx TP=%#llx\n", (void *)c,
                    (unsigned long long)c->tpidrro, (unsigned long long)hook_tp, (unsigned long long)v);
        }
        break;
    case NX_NZCV: c->n = v >> 31 & 1; c->z = v >> 30 & 1; c->c = v >> 29 & 1; c->v = v >> 28 & 1; break;
    case NX_FPCR: c->fpcr = v; break;
    case NX_FPSR: c->fpsr = v; break;
    default: fprintf(stderr, "[RED] escritura a registro de sistema %d ignorada\n", reg);
    }
}

void nx_dc_zva(Ctx *c, uint64_t addr) {
    (void)c;
    memset((void *)(uintptr_t)(addr & ~63ull), 0, 64);
}

void nx_trap(Ctx *c, uint64_t pc, uint32_t word, const char *why) {
    (void)c;
    fflush(stdout);
    fprintf(stderr, "[RED] instrucción 0x%08x en 0x%llx: %s\n", word, (unsigned long long)pc, why);
    exit(1);
}

// Un salto indirecto a una dirección que el recompilador no vio como entrada. No se puede seguir,
// pero se anota en NX_PISTAS (si está definido): la próxima recompilación la toma como función
// (nxrecomp.py --pistas) y el juego pasa de ahí. NX2Linux lo hace solo.
static void trace_host_stack(void) {
    if (!getenv("NX_TRACE_BOOT")) return;
    void *frames[32];
    int count = backtrace(frames, 32);
    for (int k = 0; k < count; k++) {
        Dl_info frame = {0};
        dladdr(frames[k], &frame);
        fprintf(stderr, "[stack] %s +0x%llx\n", frame.dli_fname ? frame.dli_fname : "?",
                (unsigned long long)((uintptr_t)frames[k] - (uintptr_t)frame.dli_fbase));
    }
}

// Lee memoria del invitado sin poder fallar: process_vm_readv sobre el propio proceso devuelve
// EFAULT (en vez de SIGSEGV) si la dirección no está mapeada o está protegida. Se usa dentro del
// manejador de fallos, donde un segundo fallo taparía el original.
static int leer_seguro(uint64_t a, void *out, size_t n) {
    struct iovec local = {.iov_base = out, .iov_len = n};
    struct iovec remota = {.iov_base = (void *)(uintptr_t)a, .iov_len = n};
    return a && process_vm_readv(getpid(), &local, 1, &remota, 1, 0) == (ssize_t)n;
}

// Texto de una lectura segura: el valor, o "ilegible" si la dirección no se pudo leer.
static const char *fmt_seguro(char *buf, size_t tam, uint64_t a, size_t n) {
    uint64_t v = 0;
    if (!leer_seguro(a, &v, n)) return "ilegible";
    snprintf(buf, tam, "%#llx", (unsigned long long)v);
    return buf;
}

#include "nx_describir.h"
static void trace_guest_stack(const Ctx *c);
int nx_leer_seguro(uint64_t a, void *out, size_t n) { return leer_seguro(a, out, n); }

const char *nx_describir_dir(uint64_t a, char *buf, size_t n) { return nx_describir(a, buf, n); }
void nx_pila_invitado(const Ctx *c) { trace_guest_stack(c); }

static void trace_guest_stack(const Ctx *c) {
    uint64_t fp = c->x[29];
    uint64_t lo = NX_STACK_BASE, hi = NX_STACK_BASE + NX_STACK_SIZE;
    // Los hilos del juego pueden tener la pila en el heap (nn::os::CreateThread con memoria propia): entonces se
    // sigue la cadena dentro de 16 MiB por encima del fp inicial; leer_seguro descarta lo que no sea legible.
    if (fp < lo || fp > hi - 16) lo = fp, hi = fp + (16u << 20);
    for (int depth = 0; depth < 16; depth++) {
        if ((fp & 7) || fp < lo || fp > hi - 16) break;
        // La región de pilas está reservada entera, pero solo las pilas de los hilos están abiertas.
        uint64_t frame[2];
        if (!leer_seguro(fp, frame, sizeof frame)) {
            fprintf(stderr, "  [guest stack %02d] fp=0x%llx ilegible\n", depth, (unsigned long long)fp);
            break;
        }
        uint64_t prev = frame[0], lr = frame[1];
        char donde[256];
        fprintf(stderr, "  [guest stack %02d] fp=0x%llx lr=0x%llx %s\n", depth, (unsigned long long)fp,
                (unsigned long long)lr, nx_describir_dir(lr, donde, sizeof donde));
        if (prev <= fp || prev > hi - 16) break;
        fp = prev;
    }
}

// Devuelve 1 si `a` cae dentro de algún módulo recompilado.
static int nx_en_codigo(uint64_t a) {
    for (int k = 0; k < nx_nmodules; k++)
        if (a >= nx_modules[k].base && a < nx_modules[k].base + nx_modules[k].size)
            return 1;
    return 0;
}

void nx_bad_jump(Ctx *c, uint64_t from, uint64_t to) {
    fflush(stdout);
    // nx_buscar() has no guest PC when the build was not made with --traza.
    // For a null BLR target, LR is the instruction after that call, so retain
    // the call site instead of reporting the unhelpful address 0x0.
    if (!from && c && c->x[30] >= 4) from = c->x[30] - 4;

    // Destino fuera de cualquier módulo = puntero corrupto o vtable sin llenar,
    // no código faltante. Loguear y continuar en vez de matar el proceso.
    if (to && !nx_en_codigo(to)) {
        static uint64_t vistas[64];
        static int nvistas;
        int ya = 0;
        for (int k = 0; k < nvistas; k++) if (vistas[k] == to) { ya = 1; break; }
        if (!ya) {
            if (nvistas < 64) vistas[nvistas++] = to;
            fprintf(stderr, "[nxrt] dispatch a 0x%llx (desde 0x%llx): fuera de código, ignorado (vtable corrupta)\n",
                    (unsigned long long)to, (unsigned long long)from);
            if (c) {
                fprintf(stderr, "[nxrt]   regs: x0=%llx x8=%llx x24=%llx x25=%llx x26=%llx sp=%llx\n",
                        (unsigned long long)c->x[0], (unsigned long long)c->x[8],
                        (unsigned long long)c->x[24], (unsigned long long)c->x[25],
                        (unsigned long long)c->x[26], (unsigned long long)c->sp);
                uint64_t obj = c->x[26];
                if (obj > 0x1000 && obj < 0x8000000000ull) {
                    uint64_t vt = 0;
                    if (leer_seguro(obj, &vt, 8))
                        fprintf(stderr, "[nxrt]   [x26]=%llx (vtable ptr), [vtable+32]=%llx\n",
                                (unsigned long long)vt, (unsigned long long)to);
                }
            }
            fflush(stderr);
        }
        return;
    }

    fprintf(stderr, "[RED] salto indirecto a 0x%llx (desde 0x%llx): no es una función recompilada\n",
            (unsigned long long)to, (unsigned long long)from);
    // A null callback is a runtime/game-state failure, not an undiscovered code
    // address. Keep its LR and host stack so it can be diagnosed without feeding
    // 0x0 back into the static recompiler as a bogus hint.
    if (c && (!to || getenv("NX_TRACE_BOOT"))) {
        fprintf(stderr, "[nxrt] PC invitado: 0x%llx; LR: 0x%llx\n",
                (unsigned long long)c->pc, (unsigned long long)c->x[30]);
        if (!to) {
            for (int k = 0; k < 31; k += 4) {
                fprintf(stderr, "  x%-2d %016llx", k, (unsigned long long)c->x[k]);
                for (int j = k + 1; j < k + 4 && j < 31; j++)
                    fprintf(stderr, "  x%-2d %016llx", j, (unsigned long long)c->x[j]);
                fputc('\n', stderr);
            }
            trace_guest_stack(c);
        }
        trace_host_stack();
    }
    const char *pistas = getenv("NX_PISTAS");
    FILE *f = to && pistas && *pistas ? fopen(pistas, "a") : NULL;
    if (f) {
        fprintf(f, "0x%llx\n", (unsigned long long)to);
        fclose(f);
        fprintf(stderr, "[nxrt] anotado en %s: recompila con --pistas para seguir\n", pistas);
    } else if (!to) {
        fprintf(stderr, "[nxrt] destino nulo: no se agrega a pistas porque no es una dirección de código\n");
    }
    // NX_SOBREVIVIR_SIGSEGV: dispatch a null o a código faltante no mata el proceso.
    // La llamada simplemente no sucede y el caller sigue con x0 = 0 (retorno falso).
    {
        static int sobrevivir_bj = -1;
        if (sobrevivir_bj < 0) sobrevivir_bj = getenv("NX_SOBREVIVIR_SIGSEGV") != NULL;
        if (sobrevivir_bj) {
            static int n_bj;
            if (++n_bj <= 50)
                fprintf(stderr, "[nxrt] bad_jump #%d a 0x%llx lr=0x%llx: x0=0x%llx x8=0x%llx x19=0x%llx x20=0x%llx\n",
                        n_bj, (unsigned long long)to,
                        c ? (unsigned long long)c->x[30] : 0ull,
                        c ? (unsigned long long)c->x[0] : 0ull,
                        c ? (unsigned long long)c->x[8] : 0ull,
                        c ? (unsigned long long)c->x[19] : 0ull,
                        c ? (unsigned long long)c->x[20] : 0ull);
            fflush(stderr);
            if (c) c->x[0] = 0;
            return;
        }
    }
    // Los hilos de presentación siguen activos. Un cierre fatal debe terminar
    // el proceso antes de que los destructores desmonten sus recursos.
    fflush(stderr);
    _exit(3);
}

void nx_import_call(Ctx *c, int index) {
    (void)c;
    fflush(stdout);
    fprintf(stderr, "[RED] se llamó a %s, que ningún módulo define y el runtime todavía no implementa\n",
            nx_imports[index]);
    exit(1);
}

uint64_t nx_symbol(const char *name) {
    for (int k = 0; k < nx_nsymbols; k++)
        if (!strcmp(nx_symbols[k].name, name)) return nx_symbols[k].addr;
    return 0;
}

// ---------- diagnóstico de fallos ----------
// Si el código traducido accede a memoria inválida, se dice dónde: la dirección que falló,
// la última instrucción ARM ejecutada (con --traza) y los registros del hilo.
static __thread Ctx *crash_ctx;
void nx_set_crash_ctx(Ctx *c) { crash_ctx = c; }

// ---------- vigilancia de memoria ----------
// Por página de 4 KiB: el sello de su última escritura vista y su estado (0 nunca protegida, 1
// protegida, 2 abierta después de una escritura). Tabla de dos niveles sobre 47 bits.
#define VPAG 12
#define VBLOQUE 14 // páginas por bloque: 64 MiB
typedef struct {
    uint32_t sello[1u << VBLOQUE];
    uint8_t estado[1u << VBLOQUE];
} Bloque;
static Bloque *bloques[1u << (47 - VPAG - VBLOQUE)];
static uint32_t sello_global = 1;
static int vigia = -1;

int nx_vigia_activa(void) {
    if (vigia < 0) vigia = !getenv("NX_SIN_VIGIA");
    return vigia;
}

static Bloque *bloque(uint64_t pg, int crear) {
    uint64_t i = pg >> VBLOQUE;
    if (i >= sizeof bloques / sizeof *bloques) return NULL;
    Bloque *b = __atomic_load_n(&bloques[i], __ATOMIC_ACQUIRE);
    if (!b && crear) {
        Bloque *n = calloc(1, sizeof *n);
        if (!__atomic_compare_exchange_n(&bloques[i], &b, n, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) free(n);
        else b = n;
    }
    return b;
}

uint32_t nx_vigia_proteger(uint64_t addr, uint64_t size) {
    if (!nx_vigia_activa() || !size) return __atomic_load_n(&sello_global, __ATOMIC_SEQ_CST);
    uint64_t p0 = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG;
    for (uint64_t pg = p0; pg < p1;) {
        Bloque *b = bloque(pg, 1);
        if (!b) break;
        uint64_t fin = ((pg >> VBLOQUE) + 1) << VBLOQUE; // hasta el fin del bloque o del rango
        if (fin > p1) fin = p1;
        uint64_t ini = pg;
        for (; pg < fin; pg++) __atomic_store_n(&b->estado[pg & ((1u << VBLOQUE) - 1)], 1, __ATOMIC_SEQ_CST);
        if (mprotect((void *)(uintptr_t)(ini << VPAG), (fin - ini) << VPAG, PROT_READ)) // con un hueco, página por página
            for (uint64_t q = ini; q < fin; q++)
                if (mprotect((void *)(uintptr_t)(q << VPAG), 1u << VPAG, PROT_READ))
                    __atomic_store_n(&b->estado[q & ((1u << VBLOQUE) - 1)], 0, __ATOMIC_SEQ_CST);
    }
    return __atomic_load_n(&sello_global, __ATOMIC_SEQ_CST);
}

int nx_vigia_cambio(uint64_t addr, uint64_t size, uint32_t desde) {
    if (!nx_vigia_activa()) return 1;
    uint64_t p0 = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG;
    for (uint64_t pg = p0; pg < p1; pg++) {
        Bloque *b = bloque(pg, 0);
        if (!b) return 1; // nunca protegida: no se sabe
        uint32_t i = pg & ((1u << VBLOQUE) - 1);
        if (!__atomic_load_n(&b->estado[i], __ATOMIC_SEQ_CST) || __atomic_load_n(&b->sello[i], __ATOMIC_SEQ_CST) > desde) return 1;
    }
    return 0;
}

static void (*al_leer)(uint64_t);
void nx_vigia_al_leer(void (*fn)(uint64_t)) { al_leer = fn; }

static uint8_t estado_de(uint64_t pg) {
    Bloque *b = bloque(pg, 0);
    return b ? __atomic_load_n(&b->estado[pg & ((1u << VBLOQUE) - 1)], __ATOMIC_SEQ_CST) : 0;
}

void nx_vigia_ocultar(uint64_t addr, uint64_t size) {
    if (!nx_vigia_activa() || !size) return;
    uint64_t p0 = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG;
    for (uint64_t pg = p0; pg < p1; pg++) {
        Bloque *b = bloque(pg, 1);
        if (b) __atomic_store_n(&b->estado[pg & ((1u << VBLOQUE) - 1)], 3, __ATOMIC_SEQ_CST);
    }
    mprotect((void *)(uintptr_t)(p0 << VPAG), (p1 - p0) << VPAG, PROT_NONE);
}

// Abre sin copiar. Para la CPU el contenido cambia (lo que se escriba ahora no lo dibujó la GPU en
// esta memoria): un sello nuevo, para que las texturas que la leen se recarguen.
void nx_vigia_destapar(uint64_t addr, uint64_t size) {
    if (!nx_vigia_activa() || !size) return;
    uint64_t p0 = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG;
    uint32_t s = __atomic_add_fetch(&sello_global, 1, __ATOMIC_SEQ_CST);
    for (uint64_t pg = p0; pg < p1; pg++) {
        Bloque *b = bloque(pg, 0);
        if (!b) continue;
        uint32_t i = pg & ((1u << VBLOQUE) - 1);
        if (__atomic_load_n(&b->estado[i], __ATOMIC_SEQ_CST) != 3) continue;
        __atomic_store_n(&b->sello[i], s, __ATOMIC_SEQ_CST);
        __atomic_store_n(&b->estado[i], 2, __ATOMIC_SEQ_CST);
        mprotect((void *)(uintptr_t)(pg << VPAG), 1u << VPAG, PROT_READ | PROT_WRITE);
    }
}

void nx_vigia_resolver(uint64_t addr, uint64_t size) {
    if (!nx_vigia_activa() || !size) return;
    for (uint64_t pg = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG; pg < p1; pg++)
        if (estado_de(pg) == 3) {
            if (al_leer) al_leer(pg << VPAG);
            if (estado_de(pg) == 3) nx_vigia_destapar(pg << VPAG, 1u << VPAG); // nadie la reclamó
        }
}

// Abre la página `pg` con un sello nuevo. Devuelve 0 si no era una página vigilada.
static int abrir(uint64_t pg) {
    Bloque *b = bloque(pg, 0);
    if (!b) return 0;
    uint32_t i = pg & ((1u << VBLOQUE) - 1);
    uint8_t e = __atomic_load_n(&b->estado[i], __ATOMIC_SEQ_CST);
    if (!e) return 0;
    if (e == 3) { // escondida: que el dueño la copie a memoria; el acceso se repite (y si escribe, vuelve)
        nx_vigia_resolver(pg << VPAG, 1);
        return 1;
    }
    if (e == 1) __atomic_store_n(&b->sello[i], __atomic_add_fetch(&sello_global, 1, __ATOMIC_SEQ_CST), __ATOMIC_SEQ_CST);
    __atomic_store_n(&b->estado[i], 2, __ATOMIC_SEQ_CST);
    return !mprotect((void *)(uintptr_t)(pg << VPAG), 1u << VPAG, PROT_READ | PROT_WRITE);
}

void nx_vigia_tocar(uint64_t addr, uint64_t size) {
    if (!nx_vigia_activa() || !size) return;
    nx_vigia_resolver(addr, size);
    for (uint64_t pg = addr >> VPAG, p1 = (addr + size + (1u << VPAG) - 1) >> VPAG; pg < p1; pg++) {
        Bloque *b = bloque(pg, 0);
        if (b && __atomic_load_n(&b->estado[pg & ((1u << VBLOQUE) - 1)], __ATOMIC_SEQ_CST) == 1) abrir(pg);
    }
}

__attribute__((weak)) void nx_volcar_tls(void) {}
__attribute__((weak)) void nx_volcar_anillos(void) {}

// Trampolín al que se redirige un hilo worker tras SIGSEGV recuperable: corre en contexto
// normal (no de señal), así que puede tomar cerraduras y llamar pthread_exit sin problemas.
static __attribute__((noreturn)) void nx_crash_trampoline(void) {
    nx_exit_thread();
}

static void on_crash(int sig, siginfo_t *si, void *uc) {
    // Un acceso a una página vigilada: se anota (o se copia lo que estaba en la GPU), se abre y la
    // instrucción se repite.
    if (sig == SIGSEGV && si->si_code == SEGV_ACCERR && abrir((uint64_t)(uintptr_t)si->si_addr >> VPAG)) return;

    // NX_SOBREVIVIR_SIGSEGV: si un worker toca una dirección con puntero corrupto:
    //   1. mmap/mprotect la página (incluida la 0 si mmap_min_addr lo permite).
    //   2. Si falla: saltar la instrucción x86, máximo 3 veces por RIP (evita loops).
#if defined(__x86_64__)
    if (sig == SIGSEGV) {
        static int sobrevivir = -1;
        if (sobrevivir < 0) sobrevivir = getenv("NX_SOBREVIVIR_SIGSEGV") != NULL;
        if (sobrevivir) {
            uintptr_t addr = (uintptr_t)si->si_addr;
            uintptr_t pagina = addr & ~(uintptr_t)0xFFF;
            // Contador por página: si ya recuperamos la misma N veces, es un loop (la página
            // ya está bien pero algo sigue faulteando) → caer al skip/thread-kill.
            #define PAGE_SLOTS 64
            static struct { uintptr_t pg; int n; } pg_tab[PAGE_SLOTS];
            int pslot = (unsigned)(pagina * 2654435761u) % PAGE_SLOTS;
            if (pg_tab[pslot].pg != pagina) { pg_tab[pslot].pg = pagina; pg_tab[pslot].n = 0; }
            {
                int ok = 0;
                int prot = PROT_READ | PROT_WRITE | (pagina < 0x10000 ? PROT_EXEC : 0);
                if (pg_tab[pslot].n < 5 || pagina < 0x10000) {
                    if (si->si_code == SEGV_MAPERR) {
                        ok = mmap((void *)pagina, 4096, prot,
                                  MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != MAP_FAILED;
                        if (!ok)
                            ok = mprotect((void *)pagina, 4096, prot) == 0;
                    } else
                        ok = mprotect((void *)pagina, 4096, prot) == 0;
                }
                if (ok) {
                    pg_tab[pslot].n++;
                    static int n_parcheados;
                    if (++n_parcheados <= 20)
                        fprintf(stderr, "[nxrt] SIGSEGV recuperado #%d: code=%d %s en 0x%llx (acceso a 0x%llx)\n",
                                n_parcheados, si->si_code,
                                si->si_code == SEGV_MAPERR ? "mmap" : "mprotect",
                                (unsigned long long)pagina, (unsigned long long)addr);
                    return;
                }
            }
            // mmap falló (mmap_min_addr alto o colisión): saltar instrucción x86 con límite por RIP.
            {
                ucontext_t *ctx = (ucontext_t *)uc;
                uintptr_t rip = (uintptr_t)ctx->uc_mcontext.gregs[REG_RIP];
                // Tabla hash pequeña de RIP → conteo de skips (evita loops infinitos).
                #define SKIP_SLOTS 64
                static struct { uintptr_t rip; int n; } skip_tab[SKIP_SLOTS];
                int slot = (unsigned)(rip * 2654435761u) % SKIP_SLOTS;
                if (skip_tab[slot].rip != rip) { skip_tab[slot].rip = rip; skip_tab[slot].n = 0; }
                if (++skip_tab[slot].n > 3) goto skip_fallthrough; // demasiados skips en este RIP
                const uint8_t *ip = (const uint8_t *)rip;
                int i = 0;
                while (ip[i] == 0x66 || ip[i] == 0x67 || ip[i] == 0xF2 || ip[i] == 0xF3
                       || (ip[i] >= 0x40 && ip[i] <= 0x4F)) i++;
                int op = ip[i++];
                if (op == 0x0F) op = 0x100 | ip[i++];
                int tiene_modrm = (op >= 0x00 && op <= 0x3F) || (op >= 0x80 && op <= 0x8F)
                    || op == 0x63 || op == 0x69 || op == 0x6B || op == 0xC7 || op == 0xFF
                    || (op >= 0x100 && (op & 0xC0) != 0x180);
                if (!tiene_modrm) goto skip_fallthrough;
                uint8_t modrm = ip[i++];
                uint8_t mod = modrm >> 6, rm = modrm & 7;
                if (mod != 3 && rm == 4) i++;
                if (mod == 0 && rm == 5) i += 4;
                else if (mod == 1) i += 1;
                else if (mod == 2) i += 4;
                if (op == 0x69) i += 4;
                else if (op == 0x6B || op == 0xC7) i += (op == 0xC7 ? 4 : 1);
                static int n_saltados;
                if (++n_saltados <= 50)
                    fprintf(stderr, "[nxrt] SIGSEGV recuperado (skip) #%d: salté %d bytes en RIP 0x%llx (acceso a 0x%llx)\n",
                            n_saltados, i, (unsigned long long)rip, (unsigned long long)addr);
                ctx->uc_mcontext.gregs[REG_RIP] += i;
                return;
            skip_fallthrough:;
            }
        }
    }
#endif
    fflush(stdout);
    fprintf(stderr, "\n[nxrt] %s en la dirección 0x%llx\n", sig == SIGSEGV ? "violación de segmento" : "error de bus",
            (unsigned long long)(uintptr_t)si->si_addr);
#if defined(__x86_64__)
    uintptr_t ip = (uintptr_t)((ucontext_t *)uc)->uc_mcontext.gregs[REG_RIP];
    Dl_info info = {0};
    dladdr((void *)ip, &info);
    fprintf(stderr, "[nxrt] instrucción host: 0x%llx; desplazamiento ELF: 0x%llx\n",
            (unsigned long long)ip, (unsigned long long)(ip - (uintptr_t)info.dli_fbase));
    trace_host_stack();
#else
    (void)uc;
#endif
    Ctx *c = crash_ctx;
    if (c && c->ring_head) {
        uint32_t h = c->ring_head & (NX_TRACE_RING - 1);
        fprintf(stderr, "[nxrt] últimas %d instrucciones ARM (PC LR x0 x1 x2 x3 SP):\n", NX_TRACE_RING);
        for (uint32_t k = 0; k < NX_TRACE_RING; k++) {
            uint32_t i = (h + 1 + k) & (NX_TRACE_RING - 1);
            typeof(c->ring[0]) *e = &c->ring[i];
            if (!e->pc) continue;
            fprintf(stderr, "  [%02u] pc=%#llx lr=%#llx x0=%#llx x1=%#llx x2=%#llx x3=%#llx sp=%#llx\n", k,
                    (unsigned long long)e->pc, (unsigned long long)e->lr, (unsigned long long)e->x0,
                    (unsigned long long)e->x1, (unsigned long long)e->x2, (unsigned long long)e->x3,
                    (unsigned long long)e->sp);
        }
    }
    nx_volcar_anillos();
    if (c) {
        KThread *thread = nx_current_thread();
        // TPIDR_EL0, el TLS (TPIDRRO_EL0 puede ser el buffer de SendSyncRequestWithUserBuffer) y lo
        // que hay en ellos los escribe el juego: se leen sin poder fallar.
        char b0[24], b1[24], b2[24], b3[24], b4[24];
        uint64_t tt = 0, tp_word1 = 0;
        int tt_ok = c->tpidrro && leer_seguro(c->tpidrro + 0x1f8, &tt, sizeof tt);
        int tp1_ok = c->tpidr && leer_seguro(c->tpidr + 8, &tp_word1, sizeof tp_word1);
        fprintf(stderr, "[nxrt] TLS state TPIDR_EL0=%#llx TPIDRRO_EL0=%#llx TLR+1f0=%s TLR+1f8=%s\n",
                (unsigned long long)c->tpidr, (unsigned long long)c->tpidrro,
                c->tpidrro ? fmt_seguro(b0, sizeof b0, c->tpidrro + 0x1f0, 8) : "-",
                c->tpidrro ? fmt_seguro(b1, sizeof b1, c->tpidrro + 0x1f8, 8) : "-");
        fprintf(stderr, "[nxrt] TLS words TP[0]=%s TP[8]=%s DTV[0..2]=%s,%s,%s\n",
                c->tpidr ? fmt_seguro(b0, sizeof b0, c->tpidr, 8) : "-",
                c->tpidr ? fmt_seguro(b1, sizeof b1, c->tpidr + 8, 8) : "-",
                tp1_ok && tp_word1 ? fmt_seguro(b2, sizeof b2, tp_word1, 8) : "-",
                tp1_ok && tp_word1 ? fmt_seguro(b3, sizeof b3, tp_word1 + 8, 8) : "-",
                tp1_ok && tp_word1 ? fmt_seguro(b4, sizeof b4, tp_word1 + 16, 8) : "-");
        fprintf(stderr, "[nxrt] thread id=%llu handle=%#x TLR+110=%s ThreadType=%s ThreadType+1b0=%s\n",
                (unsigned long long)(thread ? thread->id : 0), thread ? thread->handle : 0,
                c->tpidrro ? fmt_seguro(b0, sizeof b0, c->tpidrro + 0x110, 4) : "-",
                c->tpidrro ? fmt_seguro(b1, sizeof b1, c->tpidrro + 0x1f8, 8) : "-",
                tt_ok && tt ? fmt_seguro(b2, sizeof b2, tt + 0x1b0, 4) : "-");
        fprintf(stderr, "[nxrt] thread entry=%#llx\n", (unsigned long long)(thread ? thread->entry : 0));
        // x4 es un registro del juego, no necesariamente un puntero (p. ej. 0x4000): solo su valor.
        fprintf(stderr, "[nxrt] x4=%#llx (valor del registro; no se lee la memoria a la que apunte)\n",
                (unsigned long long)c->x[4]);
        // Diagnóstico opcional (NX_CRASH_CADENAS=1): las cadenas imprimibles a las que apuntan x0..x28, leídas con la
        // lectura segura (una dirección sin mapear no provoca otro fallo). Sirve, p. ej., para ver el nombre de un
        // recurso que el juego buscaba en la pila cuando cayó.
        if (getenv("NX_CRASH_CADENAS"))
            for (int k = 0; k < 29; k++) {
                char s[97];
                if (c->x[k] < 0x10000 || !leer_seguro(c->x[k], s, sizeof s - 1)) continue;
                s[sizeof s - 1] = 0;
                int n = 0;
                while (s[n] >= 0x20 && s[n] < 0x7f) n++;
                if (n >= 4 && !s[n]) fprintf(stderr, "[nxrt] x%d → \"%s\"\n", k, s);
            }
        // Solo las entradas que dio el recompilador (sin direcciones de un juego: leer una sin mapear aquí,
        // dentro del manejador de fallos, taparía el fallo original).
        if (&nx_thread_hook_got[0])
            fprintf(stderr, "[nxrt] GOT de hooks de hilo nnmusl: %#llx/%#llx\n",
                    (unsigned long long)nx_thread_hook_got[0], (unsigned long long)nx_thread_hook_got[1]);
        fprintf(stderr, "[nxrt] última instrucción ARM: 0x%llx (0 si no se compiló con --traza)\n", (unsigned long long)c->pc);
        trace_guest_stack(c);
        if (getenv("NX_CRASH_TLS")) nx_volcar_tls();
        for (int k = 0; k < 31; k += 4) {
            for (int j = k; j < k + 4 && j < 31; j++) fprintf(stderr, "  x%-2d %016llx", j, (unsigned long long)c->x[j]);
            fprintf(stderr, "\n");
        }
        fprintf(stderr, "  sp  %016llx\n", (unsigned long long)c->sp);
    }
    // Si NX_SOBREVIVIR_SIGSEGV=1 y el hilo es un worker (no el principal), redirigir
    // la ejecución al trampolín que termina solo este hilo sin matar el proceso.
#if defined(__x86_64__)
    {
        static int sobrevivir = -1;
        if (sobrevivir < 0) sobrevivir = getenv("NX_SOBREVIVIR_SIGSEGV") != NULL;
        KThread *thr = nx_current_thread();
        if (sobrevivir && sig == SIGSEGV && thr && thr->entry) {
            static int n_recuperados;
            n_recuperados++;
            fprintf(stderr, "[nxrt] SIGSEGV recuperable #%d: worker entry=%#llx, terminando solo este hilo\n",
                    n_recuperados, (unsigned long long)thr->entry);
            fflush(stderr);
            ((ucontext_t *)uc)->uc_mcontext.gregs[REG_RIP] = (greg_t)(uintptr_t)nx_crash_trampoline;
            return;
        }
    }
#endif
    _exit(128 + sig);
}

void nx_install_crash_handler(void) {
    static char altstack[64 * 1024];
    stack_t ss = {.ss_sp = altstack, .ss_size = sizeof altstack};
    sigaltstack(&ss, NULL);
    struct sigaction sa = {0};
    sa.sa_sigaction = on_crash;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER; // la copia de un render target puede tocar otra página vigilada
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    // Pre-mapear las primeras páginas (0x0..0xF000) para que null+offset no mate workers.
    if (getenv("NX_SOBREVIVIR_SIGSEGV")) {
        int prot = PROT_READ | PROT_WRITE | PROT_EXEC;
        for (uintptr_t p = 0; p < 0x10000; p += 4096)
            mmap((void *)p, 4096, prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        fprintf(stderr, "[nxrt] pre-mapeadas páginas 0x0..0xF000 para NX_SOBREVIVIR_SIGSEGV\n");
    }
}

// Con nxrecomp --traza y NX_TRAZA_FUNC=1: cada función traducida avisa al entrar.
void nx_trace_func(Ctx *c, uint64_t addr) {
    static int on = -1;
    if (on < 0) on = getenv("NX_TRAZA_FUNC") != NULL;
    if (on) fprintf(stderr, "[func] 0x%llx (x30 0x%llx)\n", (unsigned long long)addr, (unsigned long long)c->x[30]);
}
