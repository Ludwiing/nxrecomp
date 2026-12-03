// Las funciones de NVN2 sin implementar tienen cada una su stub: avisa una vez con su nombre y devuelve 0
// (1 si es un Initialize). Un nombre que nadie conoce sigue recibiendo el stub mudo.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "nxrt.h"

uint64_t nvn_proc_address(const char *name);
NxFn nx_hle_lookup(uint64_t a);
void nx_host_enter(void) {}
void nx_host_leave(void) {}

static uint64_t llamar(const char *nombre) {
    Ctx c = {0};
    c.x[0] = 0x1234;
    nx_hle_lookup(nvn_proc_address(nombre))(&c);
    return c.x[0];
}

int main(void) {
    char log[] = "/tmp/nvn2_pend_XXXXXX";
    int fd = mkstemp(log);
    if (fd < 0 || !freopen(log, "w+", stderr)) return 2;
    uint64_t a = nvn_proc_address("nvnCommandBufferBindShadingRateImage");
    uint64_t b = nvn_proc_address("nvnCommandBufferBuildAccelerationStructures");
    int ok = a && b && a != b && a != nvn_proc_address("nvnNadieConoceEsto");
    ok = ok && llamar("nvnCommandBufferBindShadingRateImage") == 0 && llamar("nvnCommandBufferBindShadingRateImage") == 0;
    ok = ok && llamar("nvnDlssNetworkInitialize") == 1 && llamar("nvnNadieConoceEsto") == 0;
    // Una función de NVN conocida y sin escribir ya no cierra el juego: avisa con [RED] una vez y devuelve 0.
    ok = ok && llamar("nvnCommandBufferDrawTexture") == 0 && llamar("nvnCommandBufferDrawTexture") == 0;
    fflush(stderr);
    char buf[2048] = {0};
    rewind(stderr);
    size_t n = fread(buf, 1, sizeof buf - 1, stderr);
    (void)n;
    unlink(log);
    int avisos = 0;
    for (const char *p = buf; (p = strstr(p, "sin implementar")); p++) avisos++;
    ok = ok && avisos == 2 && strstr(buf, "nvnCommandBufferBindShadingRateImage") && strstr(buf, "nvnDlssNetworkInitialize (") == 0 &&
         strstr(buf, "nvnDlssNetworkInitialize: función de NVN2 sin implementar (devuelve 1)");
    const char *red = strstr(buf, "[RED] NVN: nvnCommandBufferDrawTexture todavía no está implementada");
    ok = ok && red && !strstr(red + 1, "[RED] NVN: nvnCommandBufferDrawTexture");
    printf("%s: stubs con nombre para NVN2 sin implementar (%d avisos)\n", ok ? "OK" : "MAL", avisos);
    return !ok;
}
