// El contador del sistema va a 19,2 MHz en Switch 1 y a 31,25 MHz (32 ns por tick) en Switch 2.
// Uso: tick_hz_test [switch2]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nxrt.h"

int main(int argc, char **argv) {
    int s2 = argc > 1 && !strcmp(argv[1], "switch2");
    setenv("NX_PLATAFORMA", s2 ? "switch2" : "switch1", 1);
    uint64_t hz = s2 ? 31250000ull : 19200000ull;
    Ctx c = {0};
    int ok = nx_tick_hz() == hz && nx_mrs(&c, NX_CNTFRQ_EL0) == hz && nx_ticks_de_ns(1000000000ull) == hz &&
             nx_ticks_de_ns(3600ull * 1000000000ull) == 3600 * hz &&   // sin desbordar ni perder precisión
             nx_ticks_de_ns(s2 ? 32 : 625) == (s2 ? 1 : 12);
    uint64_t a = nx_ticks(), b = nx_ticks_de_ns(nx_now_ns());
    ok = ok && b >= a && b - a < hz;                                   // el contador sale del mismo reloj
    printf("%s: contador a %llu Hz (%s)\n", ok ? "OK" : "MAL", (unsigned long long)nx_tick_hz(), s2 ? "Switch 2" : "Switch 1");
    return !ok;
}
