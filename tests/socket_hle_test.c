// HLE de nn::socket (runtime/nxsocket_hle.c): eventfd del host con las banderas del SDK traducidas a las de Linux.
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "nxsocket_hle.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "MAL: %s (línea %d)\n", #x, __LINE__); exit(1); } } while (0)

int main(void) {
    static Ctx c;
    uint64_t leido = 0;

    c.x[0] = 0;
    c.x[1] = 0x6;   // sin bloqueo | cierre en exec, como lo pide el SDK (en Linux esos bits darían EINVAL)
    nx_socket_eventfd(&c);
    int fd = (int)c.x[0];
    CHECK(fd >= 0);
    CHECK(fcntl(fd, F_GETFL) & O_NONBLOCK);
    CHECK(fcntl(fd, F_GETFD) & FD_CLOEXEC);

    c.x[0] = fd;
    c.x[1] = (uint64_t)(uintptr_t)&leido;
    nx_socket_eventfd_read(&c);
    CHECK(c.x[0] == (uint64_t)-1);   // vacío y sin bloqueo: vuelve en vez de quedarse esperando

    c.x[0] = fd;
    c.x[1] = 5;
    nx_socket_eventfd_write(&c);
    CHECK(c.x[0] == 0);
    c.x[0] = fd;
    c.x[1] = (uint64_t)(uintptr_t)&leido;
    nx_socket_eventfd_read(&c);
    CHECK(c.x[0] == 0 && leido == 5);
    close(fd);

    nx_socket_nosf_eventfd(&c);
    int nosf = (int)c.x[0];
    CHECK(nosf >= 0);
    c.x[0] = nosf;
    nx_socket_nosf_eventfd_trigger(&c);
    uint64_t v = 0;
    CHECK(read(nosf, &v, sizeof v) == (ssize_t)sizeof v && v == 1);
    c.x[0] = nosf;
    nx_socket_nosf_eventfd_close(&c);
    CHECK(fcntl(nosf, F_GETFD) == -1);

    puts("OK: HLE de nn::socket (eventfd con banderas del SDK, leer/escribir, NoSf)");
    return 0;
}
