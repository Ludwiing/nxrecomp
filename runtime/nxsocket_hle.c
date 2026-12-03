// HLE de nn::socket para Switch 2: las funciones del SDK de sockets se reemplazan por
// llamadas directas al sistema del host. En la consola, nn::socket pasa por IPC al servicio
// BSD de Horizon; fuera de ella, Initialize aborta con resultado 0x81b y las demás necesitan
// el estado interno que Initialize habría creado. Este HLE evita ambos problemas.
#include <sys/eventfd.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include "nxrt.h"

// nn::socket::detail::EventFd(unsigned long initval, int flags) → int
// nn::socket::EventFd(unsigned long initval, nn::socket::EventFdFlags flags) → int
// En la consola crean un eventfd a través del servicio BSD; aquí llaman al del host.
// Traducción de flags de eventfd de Switch (BSD) a Linux.
// Switch usa los valores de FreeBSD: EFD_SEMAPHORE=0x1, EFD_NONBLOCK=0x4, EFD_CLOEXEC=0x2.
// Linux: EFD_SEMAPHORE=1, EFD_CLOEXEC=0x80000, EFD_NONBLOCK=0x800.
static int eventfd_flags_switch_to_linux(int sw) {
    int lx = 0;
    if (sw & 0x1) lx |= EFD_SEMAPHORE;  // 0x1 → 0x1
    if (sw & 0x2) lx |= EFD_CLOEXEC;    // 0x2 → 0x80000
    if (sw & 0x4) lx |= EFD_NONBLOCK;   // 0x4 → 0x800
    return lx;
}

void nx_socket_eventfd(Ctx *c) {
    unsigned int initval = (unsigned int)c->x[0];
    int sw_flags = (int)c->x[1];
    int flags = eventfd_flags_switch_to_linux(sw_flags);
    int fd = eventfd(initval, flags);
    if (fd < 0) {
        fprintf(stderr, "[hle] nx_socket_eventfd(%u, 0x%x→0x%x): %s\n", initval, sw_flags, flags, strerror(errno));
        c->x[0] = (uint64_t)(int64_t)-1;
    } else {
        c->x[0] = (uint64_t)(uint32_t)fd;
    }
}

// nn::socket::EventFdRead(int fd, unsigned long *value) → int
void nx_socket_eventfd_read(Ctx *c) {
    int fd = (int)c->x[0];
    uint64_t val = 0;
    ssize_t r = read(fd, &val, sizeof val);
    if (r == (ssize_t)sizeof val) {
        st64(c->x[1], val);
        c->x[0] = 0;
    } else {
        c->x[0] = (uint64_t)(int64_t)-1;
    }
}

// nn::socket::EventFdWrite(int fd, unsigned long value) → int
void nx_socket_eventfd_write(Ctx *c) {
    int fd = (int)c->x[0];
    uint64_t val = c->x[1];
    ssize_t r = write(fd, &val, sizeof val);
    c->x[0] = (r == (ssize_t)sizeof val) ? 0 : (uint64_t)(int64_t)-1;
}

// nn::socket::detail::NoSfEventFd() → int   (eventfd sin flags)
void nx_socket_nosf_eventfd(Ctx *c) {
    int fd = eventfd(0, 0);
    c->x[0] = (fd >= 0) ? (uint64_t)(uint32_t)fd : (uint64_t)(int64_t)-1;
}

// nn::socket::detail::NoSfEventFdClose(int fd)
void nx_socket_nosf_eventfd_close(Ctx *c) {
    close((int)c->x[0]);
}

// nn::socket::detail::NoSfEventFdTrigger(int fd) — escribe 1 para despertar un poll
void nx_socket_nosf_eventfd_trigger(Ctx *c) {
    uint64_t val = 1;
    write((int)c->x[0], &val, sizeof val);
}

// nn::socket::detail::Poll/Select — el juego puede llamarlas después de crear eventfds.
// Poll(PollFd *fds, unsigned long nfds, int timeout) → int
void nx_socket_poll(Ctx *c) {
    // Sin red real, devolvemos 0 (timeout expirado, sin eventos).
    c->x[0] = 0;
}

// GetLastErrno / GetLastError / GetHErrno — devuelven 0 (sin error)
void nx_socket_no_error(Ctx *c) {
    c->x[0] = 0;
}
