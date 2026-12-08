# Progreso de compatibilidad con Switch 2

## Estado inicial — 2026-11-11

Objetivo: ejecución verificable en Linux x86-64 mediante recompilación estática, con gráficos, audio, controles y partida. Compilar no demuestra que un juego sea jugable.

### Fases

| Fase | Estado |
| --- | --- |
| 0. Auditoría | En curso |
| 1. Códigos 3 y 139 | Diagnóstico parcial; sin solución verificada |
| 2. Memoria y servicios | Pendiente de comparación y pruebas |
| 3. NVN2, SM86 y Vulkan | Pendiente de auditoría y pruebas diferenciales |
| 4. Regresiones | Pendiente |
| 5. Ejecución real | Pendiente |
| 6. Compatibilidad y optimización | Pendiente |

### Entorno y cambios existentes

- HEAD local `b9b8a06`; el árbol contiene numerosas modificaciones y archivos nuevos previos. Conservarlos; consultar `git status --short` para el inventario actualizado.
- Clang 23.1.3, GCC 16.2.1 y Python 3.14.8. Espacio disponible en el sistema de archivos del proyecto: 78 GiB al comenzar esta auditoría.
- El grafo local identifica `recomp/` para ARM64 a C, `runtime/nxkern.c` y `runtime/nxipc.c` para Horizon, `runtime/nvn/` para gráficos y `tools/sm86*` para shaders. Esta descripción requiere revisión detallada.
- Existe una integración local restaurada de Hookshot para OOT; no demuestra compatibilidad del runtime genérico de NX2Linux.

### Juegos registrados como Switch 2

| ID | Nombre en biblioteca | Estado observado |
| --- | --- | --- |
| 0400486024dec000 | The Legend of Zelda Ocarina of Time, v131072 | Extracción registrada; ejecutable Hookshot construido en `build/hookshot-oot-output`, sin verificar arranque |
| 04008e001f098000 | Nintendo Switch Sports Resort | Pasos de construcción registrados; ejecución sin verificar en esta auditoría |
| 0400d4201c6ea000 | base | Pasos de construcción registrados; ejecución sin verificar en esta auditoría |

Los registros de pasos no prueban que los ejecutables actuales sean válidos ni que los juegos sean jugables. No se han modificado partidas en esta auditoría.

### Evidencia previa y límites

- Una ejecución aislada de OOT con el runtime genérico terminó en SIGSEGV al acceder a `0x20`; la pila observada incluye `f_8966a20`, `f_8966800` y `f_8966760`. La causa raíz sigue sin demostrar.
- Código 3: pendiente identificar el proceso concreto y su registro para cada caso; no atribuir todos los códigos 3 a una misma causa.
- Hookshot aceptó el `.nup` de OOT y compiló un ejecutable separado. El inventario de shaders falló por ausencia de `zstandard`; el constructor indica que se compilarán durante la ejecución. Aún no se ha comprobado ventana, imagen, audio, controles ni partida.
- Hookshot se inició con una copia de los datos guardados y el renderizador Vulkan local: el registro muestra dispositivo NVIDIA y presentación de cuadros. Falta verificar menú, controles, audio y partida.
- La ficha de OOT apunta a esa construcción y a la copia de datos. Se verificó mediante `motor.jugar` con `Popen` simulado que selecciona el ejecutable Hookshot; falta verificar el botón en una sesión reiniciada de la interfaz.
- GitHub informa la versión v2.1.0; la compilación local se identificó como v2.0.3-dirty. La actualización aún no se ha aplicado ni medido.
- Comparación NXNative: pendiente localizar y consultar la versión local y sus documentos; no sustituir el repositorio local por el público.

### Próximas tareas

1. Completar inventario de ejecutables, registros y dependencias, sin mostrar claves.
2. Preparar matriz NXNative/Linux con referencias concretas y licencia.
3. Identificar el proceso y la causa del código 3 a partir de registros existentes.
4. Reproducir y diagnosticar el 139 sin modificar partidas; agregar pruebas para causas demostradas.
5. Ejecutar pruebas específicas, regresiones Switch 1 y validaciones progresivas según los componentes modificados.

### Actualización Hookshot 2.1.0 (11 de noviembre de 2026)

- Se clonó la versión oficial v2.1.0 en `~/Projects/Hookshot-v2.1.0` (commit `8ef84611049f4fc31835a0b12793cf074ed49c3c`), sin sustituir la copia local modificada de Hookshot.
- El constructor local de NX2Linux prefiere esa versión; la ficha de OOT sigue apuntando a la construcción anterior hasta verificar la nueva. La ruta del botón se comprobó con `Popen` simulado; falta verificarla en la interfaz reiniciada.
- Construcción de OOT 2.1.0 en curso en `build/hookshot-v210-output`, registro `build/hookshot-v210-build.log`; utiliza la copia aislada de guardado únicamente cuando se lance con el perfil configurado. No se han comprobado 60 FPS.
- Limpieza: se eliminaron 481643088 bytes de una copia idéntica del ejecutable anterior y 100794368 bytes de una copia idéntica de image.bin, conservando sus copias en la salida funcional. Los objetos con enlaces físicos compartidos no se eliminaron porque no liberarían bloques.
- `py_compile` de especiales.py y `graphify update .` terminaron correctamente. `tests.app_entradas_test` se interrumpió al prolongarse; había informado fallos en la selección del binario nativo y en el arranque de un juego de prueba, que requieren investigación y no deben interpretarse como aprobados.

### Principios de Hookshot 2.1.0 y adaptación potencial

Análisis local del commit `8ef84611049f4fc31835a0b12793cf074ed49c3c`; el trabajo de Claude sobre memoria Horizon y las pruebas generales ocurre en paralelo. No se han integrado estos componentes todavía.

| Componente | Evidencia en Hookshot | Aplicación a NX2Linux |
| --- | --- | --- |
| Recompilación ARM64 | `third_party/a64-kit/lift/suyu/arm64_to_c.h`: descubrimiento de bloques y emisión C. | Comparar cobertura de saltos indirectos y semántica con `recomp/` mediante pruebas diferenciales; no sustituir a ciegas el recompilador. |
| Arranque e inicializadores | `nx2/standalone.py:166`: genera datos de módulos, orden DT_INIT, parámetros del hilo principal y metadatos a partir de la imagen. | Contrastar con la preparación de `recomp/` y el arranque de `runtime/nxmain.c`; probar orden y metadatos con entradas sintéticas antes de cambiarlo. |
| Servicios y SDK | `nx2/standalone.py:1`: sustituye funciones de servicios `nn::` por implementaciones del host, manteniendo otras funciones del SDK recompiladas. | Comparar implementaciones Horizon/IPC y la frontera SDK en `runtime/nxsvc*` y `runtime/nxipc.c`; no trasladar los stubs que devuelven cero, contrarios al requisito del proyecto. |
| Gráficos NVN2 | `nx2/standalone.py:66`: identifica exportaciones NVN del SDK y las encamina a `host/nvn2.c`; `gpu/render/rx_nvn.cpp` implementa parte de la interfaz. | Contrastar la cobertura de funciones y ABI con `runtime/nvn/`, especialmente entradas directas y `GetProcAddress`; conservar Vulkan y validar con pruebas. |
| Shaders | `gpu/shaderbatch.cpp` y `gpu/third_party/suyu/shader_recompiler/` forman parte de su canal gráfico. | Comparar cobertura SM86 y generación SPIR-V con las herramientas locales; verificar licencias de cada componente antes de reutilizar código. |
| Especialización de juego | El log de construcción registra parches concretos OOT para pantalla, temporización y otros aspectos. | Separar la técnica general de los parches por título y build ID; estos cambios no demuestran compatibilidad con Sports o Mario. |

La licencia principal de Hookshot es GPL-3.0; sus componentes tienen licencias propias. Comprobar compatibilidad y atribuciones antes de copiar código. La traducción ARM64 de OOT en v2.1.0 se completó; la compilación x86-64 continúa, con 468 archivos y las cabeceras Vulkan, SPIR-V y VMA detectadas. No se ha probado jugabilidad ni rendimiento de esta versión.

## Sesión Claude — fases 2, 3 y 4 genéricas (11 de noviembre de 2026)

Alcance: solo trabajo genérico con programas de prueba sintéticos. No se ejecutaron, leyeron ni depuraron los tres títulos Switch 2 de la biblioteca (origen: copias descargadas, ver sus `juego.json`). Referencia: nxnative actualizado en GitHub (`seedds/nxnative`, consultado por la API el 2026-11-11; la copia en `~/src/nxnative` es del 2026-10-31 y no se pudo actualizar con `git fetch`). Licencia de nxnative: MIT; no se copió código, solo datos de formato y de comportamiento documentados.

Preparación: `/tmp` (tmpfs con cuota) estaba lleno con ~10 GB de builds de diagnóstico `/tmp/nx2linux-*` y `/tmp/.enlazar-*` de sesiones anteriores; se borraron con permiso del usuario. Las pruebas se corren con `TMPDIR=build/tmp` para no volver a llenarlo.

### Cambios (todos sin commit, para revisión)

| Archivo | Cambio | Evidencia | Prueba |
| --- | --- | --- | --- |
| `runtime/nvn/nvn2_program.h` | `nvn2_control_tam()`: si `+0x30` vale 0, se supone 0xd0 (sección más chica observada) en lugar de rechazar la sección. Lo usan `nvn2_control_stage_leer` y `nvn2_mesh_info_leer`. | nxnative `dm/gfx/tools/shader_split.py` (`nvn2_ctl`, `nvn2_stage`): `+0x30` es el largo propio solo dentro de archivos BNSH (0xd8; 0xd0 en efectos; 0x930/0x338 en sead) y vale **0 en los BAHS de agl y en memoria**; nxnative lee `+0x56` sin largo. Antes, toda sección NVN2 entregada desde memoria quedaba sin etapa: `prog_set_shaders` no contaba task/mesh y `vk_exec_draw.c:629` devolvía 0. | `tests/nvn2_program_test.c`: 4 casos nuevos (etapa y metadatos mesh con `+0x30 = 0`, tamaño supuesto 0xd0); siguen rechazándose largos 1..0x56 y > 0x1000. 32/32 OK. |
| `runtime/nvn/gfx_shader.c` | La copia del control task/mesh usa `nvn2_control_tam()` (con 0 copiaba 0 bytes). | La misma. | Compila (`clang -fsyntax-only`); suite completa. |
| `runtime/nxkern.c` (4 líneas) | TLS+0x110 vuelve a guardar el **id de hilo del kernel** (`t->id`) en vez del handle. No se tocó `+0x1F8` ni `ThreadType+0x1B0`. | nxnative `docs/reference/threads.md` «The thread ID at ThreadLocalRegion+0x110 (SDK 22)»: `InternalCriticalSection::IsLockedByCurrentThread` compara la palabra del mutex con `[tpidrro+0x110]`, y el valor correcto es «el que responde `svcGetThreadId`». Aquí `GetThreadId` (svc 0x25) devuelve `t->id`. `ArbitrateLock` acepta igual handle o id (`thread_by_handle_or_id`), así que los mutex del kernel no dependen del cambio. | `guest/libnx/kernel` (`make test`): con el handle daba `id del hilo en TLS+0x110: no, no`; con el id, idéntico a `guest/esperado/kernel.txt`. |
| `runtime/nxmain.c` | Sin `nn::init::Start`, en vez de `_exit(3)` se usa el arranque anterior (orden de nxnative `dm/host/main.c`): `_init_libc0`, `nnosInitialize(handle)`, `_init_libc1`, `nninitInitializeSdkModule`, `nninitStartup`, `_init_libc2`, constructores y `nnMain`. Con `NX_TRACE_BOOT=1`, cada símbolo ausente se informa (`[boot] X ausente, se omite`). El camino con `nn::init::Start` no cambió. | Es el código de HEAD `b9b8a06`, quitado en el árbol sin commit. Era una causa genérica de **código de salida 3**: todo programa con `nnMain` sin ese símbolo terminaba con 3. | `multi` (2 módulos): antes, salida vacía; ahora idéntica a la referencia nativa. `sustituir_test`: antes 6 MAL; ahora 7/7 OK. |
| `guest/multi/main.c`, `guest/multi/sdk.c` | Los contadores de los constructores pasan a `volatile`. | Clang -O2 **evaluaba los constructores al compilar** (GlobalOpt): `INIT_ARRAYSZ = 0`, `main_inits = 12` ya escrito en `.data`, `nx_ninits = 0`. Así ninguna prueba ejercitaba el despacho de constructores del runtime. | Ahora `INIT_ARRAYSZ` es 16 (main) y 8 (sdk), y `NX_TRACE_BOOT` muestra 3 constructores despachados una vez cada uno. Un duplicado daría `main 132`. `multi`, `nso_test` (ZBIC = LZ4) y `sustituir_test`: OK. |
| `tests/vi2_session_test.c` | Se agregó el stub `nx_out_bytes` (copia de `nxipc.c`). | El VI2 sin commit (`nxsvc_vi.c:339,344,432`) empezó a usarla y la prueba no enlazaba. | `test-startup` vuelve a enlazar y pasa. |
| `tests/app_entradas_test.py` | El juego de prueba lleva una fecha válida en `pasos` y crea `c/nxgame.h` y `c/programa.c`. Antes comprueba que **sin** esos archivos el juego no figure listo. | `motor.py` (sin commit) exige ese C y una fecha más nueva que `recomp/`; la prueba usaba el texto `"test"`. | 5/5 OK. |

#### Alternativas consideradas

- **TLS+0x110 = handle** (el árbol sin commit): es coherente para el SDK mientras el mismo valor se escriba y se compare, pero contradice la evidencia de nxnative y lo que devuelve `GetThreadId`, y rompe `kernel`. Si el handle se eligió por algo concreto de otro título, falta documentarlo; con el id, los mutex del kernel siguen funcionando.
- **Arranque**: (a) volver a la secuencia por símbolos como camino principal: se descartó para no pisar la decisión de la otra sesión de usar `nn::init::Start` cuando existe. (b) Mantener `_exit(3)` con un mensaje mejor: dejaría rotos homebrew con SDK, `multi` y `sustituir_test`. (c) **Elegida**: respaldo por símbolos solo cuando falta `nn::init::Start`. Las dos ramas terminan en `_exit` y se excluyen entre sí, así que ningún constructor corre dos veces.

#### Símbolos ausentes y constructores

- **Símbolos ausentes**: `nx_symbol(nombre)` busca en la tabla de símbolos dinámicos de todos los módulos que genera el recompilador, y devuelve 0 si el nombre no está. `call()` entonces omite ese paso (no todo programa exporta cada paso de inicio) y con `NX_TRACE_BOOT=1` lo informa. `nn::init::Start` se busca igual y decide la rama.
- **Constructores sin duplicar**: `recomp/program.py` `boot()` arma `nx_inits` con el `DT_INIT` de cada módulo (salvo `rtld`, ya reemplazado por el enlace del recompilador). Agrega las entradas de `DT_INIT_ARRAY` **solo si** `_init_dispatches_array` no encuentra, dentro de `DT_INIT`, referencias ADRP/ADD a los dos extremos del arreglo, o sea si `DT_INIT` no lo recorre por sí mismo. En el respaldo, `nninitStartup` y los demás no corren constructores; el runtime despacha cada entrada de `nx_inits` una vez. **Límite**: el detector es estático. Un `DT_INIT` que lea los extremos de otra forma (GOT, `_DYNAMIC`) daría falso negativo y duplicaría constructores. `multi` solo cubre el caso sin `DT_INIT`; el caso con un `DT_INIT` que recorre el arreglo no tiene prueba.

### Fase 2 — memoria y GetInfo comparados con nxnative (`dm/host/hle_svc.c`)

| Punto | NX2Linux | nxnative | Decisión |
| --- | --- | --- | --- |
| Región alias | 64 GiB fija | perfil o 64 GB en Mac (hardware: 64 GB) | Igual que el hardware; nada que cambiar. |
| SetHeapSize mayor que la región | `R_OUT_OF_MEMORY` | 0xD001 (búsqueda binaria de DKC) | Igual. |
| GetInfo 16/17 (recurso del sistema) | del NPDM | del perfil (32 MB por defecto) | Correcto: con el NPDM. |
| GetInfo 20 (contexto de excepción) | búfer estático de 4 KiB | ídem, alineado a 4 KiB | Sin evidencia de que la alineación importe; pendiente menor. |
| GetInfo 24 (hilos libres) | 256 fijo | 96 − hilos vivos (pm, Monster Train 2) | **No se cambió**: `threads[]` nunca libera entradas, así que 96 − vivos llegaría a 0 tras 96 creaciones. Hace falta registrar el fin de cada hilo primero. |
| GetInfo 7/22 (memoria usada) | solo el heap | heap + `mem_used` + bss (+ alias con `mem_map_limit`) | No se cambió: nxnative cuenta el alias solo con una opción de perfil; aplicarlo a todos arriesga TotK/SSBU. Pendiente con una prueba. |
| GetInfo 29–32 (memoria remota) y 33 (página) | 0 y 0x1000, solo en Switch 2 | 0 y 0x1000 (DK Bananza) | Igual. |
| Tipo desconocido | `R_INVALID_ENUM` | 0 y `[RED]` | NX2Linux es más fiel a Horizon; se deja. |

### Fase 3

- NVN2: se corrigió lo de `+0x30` (arriba). El resto del encabezado (largo de instrucciones en +0x38, c1 entre +0x40 y +0x44, etapa en +0x56, mesh en +0x58..+0x63) coincide con `dmsh_ampere.py` y `shader_split.py`. nxnative también documenta el número de registros en +0x4c y que +0x40 es +0x38 redondeado a 0x100. No se usan aquí todavía.
- SM86: `sm86_dec_test` (C contra Python) da 24000 instrucciones, 22375 decodificadas y 1370 códigos desconocidos. Las bajadas a Maxwell → SPIR-V corren en la GPU (cómputo, BRX/CALL/RET y fragmento). nxnative ya tiene pruebas de HMMA, memoria Ampere, ALU y control de flujo (`dm/gfx/tests/test_dmsh_*`). Compararlas caso por caso queda pendiente.

### Fase 4 — `TMPDIR=build/tmp make -k test`

- Antes de los cambios: no enlazaban `vi2_session_test` ni `deko_gpu` (este por una carrera con mi edición durante la compilación, no por un defecto). Además fallaban `kernel`, `multi` (salida vacía), `sustituir_test` (6 MAL) y `app_entradas_test` (2 MAL).
- Después: ver la línea «Suite final» al pie.
- Switch 1 cubierto por la suite: hola, neon, vm, multi, hilos, servicios, retorno_br, libnx (basico, sistema, kernel, cuentas, hola_mundo, simplegfx, mandos, audio), deko3d (9 ejemplos y 4 propios), shaders, ASTC y audren. TotK y SSBU no se probaron: no se usan esas copias en este trabajo.

### Para revisar (no se modificó)

- ~~Dirección fija `0xde29e30` en `thread_main`~~: resuelto más abajo, en «Direcciones fijas de OoT quitadas del runtime».
- `runtime/nxkern.c` `thread_new`: bloque TLS de 0x2000 y TP en el centro, «como Hookshot». No rompe la suite, pero tampoco tiene una prueba propia.
- `setup_host_args` (`nxmain.c`) está definida pero no se llama.

#### Cambio adicional (hecho después de la suite anterior)

| Archivo | Cambio | Evidencia | Prueba |
| --- | --- | --- | --- |
| `tests/program_boot_test.py` | Los módulos falsos llevan `name`, y se agregó un módulo `rtld` que debe omitirse. | `program.py` (sin commit) ahora pregunta `m.name == "rtld"`. La prueba terminaba con `AttributeError` sin imprimir MAL. Esta es la prueba que cubre el caso «`DT_INIT` recorre su propio `init_array`»: ese arreglo se omite y los demás se ejecutan. | OK. |

**Suite final**: ver «Verificación» en la sección siguiente. Una corrida anterior (`make-test4`) informó 75 OK y exit 0 solo en la consola: el exit no quedó en su log, así que no se cuenta como evidencia.

### Próximas tareas genéricas (prioridad)

1. Recompilar los títulos ya construidos (su C no define `nx_thread_hook_got`) y verificar con un dump propio que los hooks hallados son los esperados.
2. Registrar el fin de los hilos en `threads[]`; después, GetInfo 24 = 96 − vivos, con una prueba libnx.
3. Memoria usada (GetInfo 7/22) con módulos y alias mapeado, con prueba propia y sin romper TotK/SSBU.
4. Comparar `sm86_dec` y las bajadas con los casos de `dm/gfx/tests/test_dmsh_ampere_*` y `test_dmsh_hmma` de nxnative, y bajar los 1370 códigos desconocidos.
5. Leer el número de registros (+0x4c) del control NVN2 y validar que +0x40 sea +0x38 redondeado a 0x100.

### Direcciones fijas de OoT quitadas del runtime (2026-11-11)

**Problema.** Dos lecturas de direcciones fijas sacadas de un build de OoT corrían en todos los títulos:
- `runtime/nxkern.c` `thread_main` leía `ld64(0xde29e30)` y `ld64(0xde29e38)` como entradas de la GOT de los hooks de hilo de nnmusl. Esa rama corre en **todo** título Switch 2, porque `recomp/sustituciones-switch2.txt` reemplaza `nn::os::CreateThread` por `nx_thread_create`.
- `runtime/nxrt.c` (diagnóstico de `on_crash`) leía `0xde67008`/`0xde67010`/`0xde5dc40`/`0xde5dc48` dentro del manejador de fallos.

El usuario aportó un core de otro título: el fallo original es la lectura de `0xde29e30` en `thread_main`, y el SIGSEGV en `0xde67008` es la recursión del `on_crash`. Ese título no se ejecutó en esta sesión.

**Cambio.**

| Archivo | Cambio |
| --- | --- |
| `recomp/program.py` | `thread_hook_gots()`: busca en el `.text` de cada módulo la entrada de hilo del SDK (`mrs x1, tpidrro_el0; add x1, x1, #0x1f8; str x0, [x1]`, la misma firma que ya usa `nxkern.c`). En las 40 instrucciones siguientes toma los dos primeros pares ADRP + LDR (64 bits) y devuelve sus direcciones en la GOT. Si dos entradas dan pares distintos, devuelve (0, 0) con un aviso: no se adivina. |
| `recomp/nxrecomp.py` | Emite `const uint64_t nx_thread_hook_got[2]` e imprime `[RED] hooks de hilo: …` cuando hay conflicto. |
| `runtime/nxrt.h` | Declaración **débil**: el C generado antes de este cambio no la define y entonces no se llama ningún hook, en vez de leer basura. |
| `runtime/nxkern.c` | `thread_hook(k)` reemplaza las lecturas fijas. Se conserva el descarte del thunk de BSS lleno de ceros y la traza `NX_TRACE_THREAD_CREATE` muestra got/slot/función. |
| `runtime/nxrt.c` | `on_crash` muestra solo `nx_thread_hook_got`, si existe. Se quitaron las lecturas de «TLS alloc callbacks», que no tienen fuente genérica. |

Se descartó **aislar por build ID**: haría falta el build ID y los valores de un dump propio verificado, y además la tabla solo serviría para ese build. Hallar los slots en la imagen sirve para cualquier título sin tabla. Si la firma no está, no hay hook: es el comportamiento seguro.

**Efecto pendiente de verificar.** Un título ya construido tiene que volver a pasar por «recompilar» para tener los hooks (TLS por hilo de nnmusl). Mientras tanto ya no falla en `0xde29e30`, pero corre sin hooks. No se verificó con ningún juego: falta un dump propio.

**Licencia.** Se compararon `~/Projects/Hookshot-v2.1.0/host/hos_thread.c` y `nx2/standalone.py` (GPL-3.0) con `nx_thread_create_common`, `thread_main` y el detector nuevo. **No se encontró texto copiado**: la estructura, los nombres y los comentarios son distintos. Coinciden la técnica (crear el hilo sin `MapAliasStack`, hook de inicio con x0 = ThreadType, TP desde TLR+0x1F0, hook de salida, buscar los hooks tras la firma de la entrada de hilo) y datos del ABI del SDK y de la codificación ARM64. Los comentarios ahora dicen «idea de Hookshot (GPL-3.0); código propio». No es una revisión legal: si se quiere certeza, conviene que la revise alguien con criterio jurídico antes de publicar.

**Prueba.** `tests/thread_hooks_test.py` (en `make test`):
- Ensambla con clang/ld.lld (`aarch64-none-elf`) una entrada de hilo sintética; lo esperado son las direcciones de `got_ini` y `got_fin` según llvm-nm. Esto es un oráculo independiente de las codificaciones.
- Casos: una entrada; dos entradas iguales; entradas distintas, que deben dar (0, 0) y un aviso; código sin la firma, que debe dar (0, 0).
- Además falla si algún `runtime/*.c` lee una dirección fija del invitado (`ldNN(0x…)`). El patrón se comprobó contra las dos líneas viejas (las detecta) y contra un acceso relativo como `ld64(t->tls + 0x1f8)` (no lo marca).

### Verificación

`(TMPDIR=build/tmp make -k test; echo "MAKE_EXIT=$?") > build/tmp/make-test5.log 2>&1`: la última línea del log es **`MAKE_EXIT=0`**, con 76 líneas OK, 0 MAL y 0 trazas. Incluye `thread_hooks_test`, `kernel`, `multi`, `sustituir_test`, `app_entradas_test`, `program_boot_test` y `nvn2_program_test`.

### Mario Tennis Fever: SIGSEGV inicial y diagnóstico seguro (2026-11-11)

**Core del build probado.** PID 2706212 (`0400d4201c6ea000/juego`) cae con SIGSEGV. El stack contiene una recursión de `on_crash`, pero el frame 40 conserva la primera instrucción del juego: `f_8ee5ff0+0x24e` (`juego+0x3d5182e`). Los registros huésped muestran x8=0 y x9=`0x8ee9980`; la instrucción host es `mov %rcx,(%rax)`, un `st64` huésped a dirección nula.

La secuencia de C generada en `c/funciones_0007.c` corresponde a `L_8ee6050` (`f9000109`). El código lee `0x9b6ec10` → `0x9ba6520`, encuentra cero en `*(0x9ba6520)` y trata de escribir allí `0x8ee9980`. La evidencia ubica el fallo en una inicialización huésped con un puntero global nulo; todavía no demuestra por qué ese puntero no se inicializó ni qué servicio o ruta lo debía inicializar.

**Cambio de diagnóstico, no reparación del fallo huésped.** Claude modificó únicamente `runtime/nxrt.c` para que `on_crash` no tape el primer SIGSEGV al intentar leer direcciones huésped no válidas. Quitó la desreferencia directa de x4 (en este core vale `0x4000`), protegió las lecturas de TLS y la pila huésped con `process_vm_readv`, y conserva las trazas existentes. Revisé el diff aislado contra `/tmp/nxrt.c.antes`: se limita a las funciones de lectura segura, `trace_guest_stack` y el bloque TLS de `on_crash`; no modifica otros cambios locales del archivo.

**Verificación disponible:** Claude compiló `runtime/nxrt.c` como objeto con Clang y probó las lecturas seguras con dirección nula, no mapeada, protegida y válida; también comprobó que `on_crash` ya no contiene desreferencias `ldNN`/`*` de registros huésped. `graphify update .` terminó con código 0. No se ha reconstruido ni vuelto a ejecutar Mario con este cambio: el crash del core se produjo con el binario anterior. La compilación aislada no demuestra que Mario arranque ni corrige aún el puntero huésped nulo.

**Sports Resort:** la recompilación de `04008e001f098000` continúa activa en `nxrecomp.py`; al último chequeo tenía 16 procesos de trabajo activos y la salida C llegaba al grupo `funciones_0058.c`. No se publicó un porcentaje nuevo en `registro.txt`; no se interrumpió el proceso.

### Confirmación de `rtld` y revisión de la corrección (2026-11-11)

**Causa identificada en el core de Mario.** La secuencia de arranque es `nn::init::Start` → `nnMain` → `nn::ro::InitializeWithPortName`. La escritura fallida es `*g_pLookupGlobalManualFunctionPointer = LookupGlobalManual`: el símbolo se encuentra en `0x9ba6520`, el valor escrito es `0x8ee9980`, y la ranura estaba a cero. El desensamblado de `rtld` de ese mismo ExeFS (`/tmp/mtf/rtld.s`, `0x8000948..0x8000a94`) confirma el bucle que busca y publica cinco variables `nn::ro::detail::g_p*` en cada módulo. La traducción original no ejecutaba ese bucle.

**Corrección revisada.** `Program.rtld_ro_vars()` descubre las variables por nombre de símbolo y emite sus índices/direcciones; `nxmain.c` invoca `nx_rtld_publicar_ro()` después de copiar los módulos; el runtime inicializa la lista manual como circular vacía, publica la bandera de depuración y la ranura del buscador manual. Los dos símbolos de carga automática quedan sin publicar porque requieren objetos dinámicos que NX2Linux aún no implementa; con `NX_TRACE_BOOT=1` se informa esa limitación. El C generado de Mario en `/tmp/mtf/c/programa.c` contiene `{4, 0x9ba6520}` y pasa la comprobación de sintaxis de Clang. No se parcheó el C del juego.

**Protección de ejecutables viejos revisada.** `Juego.runtime_desactualizado` compara el binario con las fuentes que enlaza el compilador. `paso_hecho()` invalida la recompilación si cambió `recomp/*.py` o `recomp/*.txt`, y la compilación si cambió el runtime. `motor.jugar()` vuelve a verificarlo antes de abrir `ultima_partida.txt`; la UI ofrece «Actualizar runtime».

**Verificación de código:** `make test-startup` terminó con código 0; `tests/rtld_ro_test.py`, `tests/thread_hooks_test.py`, `tests/program_boot_test.py` y `tests/app_entradas_test.py` terminaron con código 0. La prueba de `app_entradas_test.py` da un aviso PyGIWarning no fatal. `git diff --check` no encontró errores de formato.

**Estado real, sin afirmar todavía que Mario ya funciona:** el binario anterior se reconstruyó antes de estos cambios y produjo el core del 22:41. `./app/nx2linux.sh --lista` marcó Mario y Sports Resort «a medias» tras detectar las fuentes nuevas. Se inició una nueva actualización de Mario desde NX2Linux a las 23:02; al último estado estaba al 25 %, regenerando C. Aún no se ha ejecutado ese binario ni se ha confirmado que llegue al menú. Nintendo Switch Sports Resort se detuvo explícitamente al 44 %; sus archivos parciales se conservaron y no quedan procesos de esa construcción.

**Siguiente:** dejar terminar la actualización de Mario; comprobar que `programa.c` contiene el slot de índice 4; luego ejecutar Mario desde NX2Linux y revisar el nuevo registro/core. Solo declarar resuelto si pasa la inicialización y llega al menú o a una partida. Si falla después, diagnosticar el nuevo punto sin atribuirle el fallo anterior.

### Bajada SM86 → Maxwell propia en el runtime, opcional (sesión Claude, 2026-11-11)

**Punto de partida, verificado en el código.** El usuario pidió usar el enfoque de Hookshot: SM86 bajado a Maxwell (`lower_to_maxwell.h`) y luego un traductor Maxwell. Hookshot es GPL-3.0, así que no se copió nada de él. Así estaba la vía de shaders de NVN2 en nxrecomp:
- **Vértice, fragmento y cómputo:** `gfx_shader.c` manda el SM86 a `totk_xlate` con `arch=sm86`. Ahí lo lee el decodificador Ampere de nxnative (parche `0005a`, MIT) dentro del traductor de Ryujinx. No hay bajada a Maxwell.
- **Task y mesh:** usan `AmpereLowering.cs` y `MeshSpirv.cs` en `~/Projects/totk-pc-recomp/tools/xlate/`, sin seguimiento en git. Su cabecera dice «NX2navi @76c3661, MIT», pero esos archivos entraron en NX2navi en `77d0c0b`, después de la importación MIT (`0478c13`). El README de NX2navi dice que sus agregados son «all rights reserved». **Problema de licencia sin resolver.** No se tocó: está en otro proyecto, y la bajada propia no arma task/mesh.
- **Bajada propia:** nxrecomp ya tenía la suya, `tools/sm86_baja*.py` y `tools/sm86_programa.py` (MIT, probadas contra nvdisasm y en la GPU), pero el runtime no la usaba.

**Cambio.** `NX_SM86_BAJADA=propia` activa la bajada propia. Por omisión (o con `nxnative`) no cambia nada.

| Archivo | Cambio |
|---|---|
| `runtime/nvn/sm86_propia.c/.h` (nuevo) | Corre `python3 tools/sm86_programa.py armar` sobre el área del programa y su c1, y devuelve el Maxwell y el c1 reescrito (tablas de BRX). Si no puede bajar, da el error con el motivo del script. El script sale de `NX_SM86_PROGRAMA` o de la primera carpeta padre del ejecutable que tenga `tools/`. La huella (contenido de `sm86_programa.py`, `sm86.py`, `sm86_baja*.py`, `mxisa.json` y `build/sm86_spec.json`) cambia las claves de caché. |
| `runtime/nvn/gfx_shader.c` | `sm86_identity()` mezcla la huella con la identidad del traductor, así el SPIR-V de las dos vías nunca comparte caché. En `translate_one`, con el modo activo, los programas NVN2 de vértice, fragmento y cómputo se bajan antes y van como Maxwell (sin `arch` ni `nvn2_cs`). Task/mesh sigue igual. Si falla, no vuelve en silencio a la otra vía. |
| `tests/sm86_propia_test.c/.py`, `Makefile` | Prueba en `make test`, detallada abajo. |

**Prueba** (`tests/sm86_propia_test.py`):
- Toma los programas de `tests/sm86_programa_test.py` (cómputo, saltos con BRX y tabla en c1, fragmento con SPH) y comprueba que el runtime entrega byte a byte lo mismo que `armar()`, incluido el c1 reescrito, y que no deja archivos de paso.
- Una instrucción inventada da el mismo motivo que `armar()`, y un script ausente da un error que nombra `NX_SM86_PROGRAMA`.
- Solo `propia` activa el modo, y un valor desconocido avisa. La huella cambia al cambiar una regla y no se arma si falta `sm86_spec.json`.
- Prueba de mutación: se hizo que el runtime devolviera el c1 sin reescribir y la prueba falló con dos MAL; con el código restaurado vuelve a OK.

**Lo que no está verificado:**
- No se corrió con ningún juego (falta un dump propio), así que no se sabe qué fracción de los shaders reales baja sin «sin regla».
- Cómputo: el programa bajado conserva los offsets de c[0] de NVN2, pero en modo Maxwell el traductor no recibe `nvn2_cs`. Falta comprobar con un shader real si eso cambia lo que se lee de c[0].
- Cada shader no cacheado lanza un proceso de Python, así que es más lento que la vía por omisión. Sirve para comparar, no para jugar.

**Siguiente:** con un dump propio, correr con `NX_SM86_BAJADA=propia` y `TOTK_XLATE_KEEP`, contar los fallos «sin regla» por código de operación y comparar el SPIR-V de las dos vías. Para task/mesh, decidir con el usuario cómo resolver la licencia de `AmpereLowering.cs`/`MeshSpirv.cs` (pedir permiso al autor o escribir una vía propia).

### Cobertura de la bajada propia: censo y reglas de VOTE, FSET y PLOP3 (sesión Claude, 2026-11-11)

**Por qué así.** El paso siguiente anotado era contar fallos con un dump propio, y no hay ninguno en el equipo. Las pruebas `dm/gfx/tests/test_dmsh_*.py` de seedds/nxnative (MIT, commit `1ee0252`) traen encodings SM86 reales de shaders de Mario Kart World, Ocarina of Time y Pokopia, con su texto de nvdisasm. Se bajaron siete de esos archivos al scratchpad, solo como datos de entrada; no se copió nada al repositorio.

**Censo** (`tools/sm86_censo.py <carpeta>`, nuevo): 158 instrucciones distintas. Antes se bajaban 97, había 50 sin regla y 11 que no decodificaban. Ahora se bajan **101**, 46 siguen sin regla y 11 siguen sin decodificar. El detalle de lo que falta está en `docs/pendientes.md` (medio float, superficies, ISBE, HMMA, CAS, texturas con UR).

**Reglas nuevas** en `tools/sm86_baja_predicados.py`:
- `VOTE`: pasa a `Vote` con los mismos campos.
- `FSET.BF`: pasa a `FsetR` o `FsetC` con `BVal = 1`. Si B es un inmediato, se carga antes en un temporal con MOV32I.
- `PLOP3.LUT` sobre predicados: cada entrada distinta va a un temporal como -1/0 (con `SEL`), y cada salida es un `LOP3` a RZ con `DestPred` y `PredicateOp = Nz`. La salida que escribe el predicado de la guarda va última.

Los campos se comprobaron con nvdisasm cambiando un bit a la vez:
- `FSET`: comparación en los bits 76-79 (mismo orden que FComp), operación lógica en 74-75, FTZ en 80, y ningún bit que quite `.BF`.
- `VOTE`: modo en 72-73.
- `PLOP3`: el bit 67 convierte la tercera entrada en UPn.

La semántica de Maxwell sale del código de Ryujinx (Vote, EmitFset, EmitLop3/EmitLopPredWrite, EmitSel).

**Prueba:** `python3 tools/sm86_baja_predicados.py probar 1500`, incluida en `make test`.
- Ejecuta la instrucción SM86 y lo bajado sobre los mismos estados en un warp de 32 hilos, con floats especiales: NaN, infinitos, ±0 y denormales.
- `probar` de `sm86_baja.py` no cambia los bits de modificadores: con él, todo FSET al azar salía con la comparación F, y la mutación `BVal=0` pasaba sin detectarse. Por eso este módulo trae su propio `probar`, que sí los cambia.
- Siete mutaciones (BVal, Bop, FComp, VoteMode, PredicateOp, orden de las salidas, PT) dan entre 9 y 194 diferencias cada una; el código correcto da 0.

**Sin regla a propósito:**
- PLOP3 que toma el signo de un registro o de una constante, o UPn como entrada.
- PLOP3 con las dos salidas en el mismo predicado: no se sabe cuál gana en el hardware.

**Límite conocido:** Ryujinx no aplica FTZ en FSET (ni en FSETP), así que un denormal compara como su valor y no como 0.

### Identificación de juegos Switch 1/2 en NX2Linux (11 de noviembre de 2026)

"Identidad" aquí significa lo verificable por estructura y metadatos (TOC del `.nup`, ACI0 del `main.npdm`, metadatos que lee `nx_extract`, NACP). No implica autenticidad criptográfica ni legal.

Fallos reproducidos con `tests/identidad_juego_test.py` (fixtures sintéticos, sin juegos reales ni biblioteca del usuario):

- `nup_extraer.py --info` daba `base = min(ids) & ~0xFFF`: un `.nup` con solo la actualización se agregaba como juego base, y uno sin `main`/`main.npdm`, con NPDM de otro programa o con títulos de dos juegos se aceptaba.
- Para NSP/XCI, el `[title id]` del nombre del archivo se tomaba sin leer el paquete: un archivo renombrado pasaba por otro juego.
- Sin NACP (todos los dumps de Switch 2 vistos), el nombre visible era el del archivo con etiquetas (`[0400…]`, `[v…]`) o el de la carpeta genérica (`base`, `65536`).

Cambios:

- `tools/nup_extraer.py --info`: clasifica cada título (`base`/`update`/`dlc`), rechaza mezclas de juegos, imprime `npdm <programa>` del título que se extrae y `falta main.npdm`/`falta main`.
- `motor.title_id`: para `.nup` exige NPDM presente y del mismo juego; sin base devuelve el id `…800`, así `clasificar` lo rechaza como juego y `clasificar_contenido` lo acepta como actualización. NSP/XCI: siempre `nx_extract --title`.
- `motor.nombre_externo`: nombre provisional limpio (sin etiquetas finales, separa `CamelCase`, sube desde carpetas genéricas sin pasar del home/Downloads); si el nombre trae un `[title id]` de otro juego, se usa `Juego <title id>`.
- `juego.json` guarda `identidad: {title_id, nombre_fuente}` (`nacp`, `motor especial` o `archivo`). Al volver a importar se conserva un nombre de NACP o de motor especial; uno de `archivo` se recalcula. Las fichas antiguas con nombre `base`, numérico o con `[id]` se muestran con el nombre derivado sin reescribir `juego.json`.
- Diálogo de agregar (`ventana.py`): muestra nombre y Title ID además del archivo. Hookshot (`especiales.py`) usa `identidad` para decidir si pone su nombre conocido.

Verificación en solo lectura con dumps locales: el `.nup` de OOT da `0400486024dec000`, `npdm` coincidente y nombre "The Legend of Zelda Ocarina of Time"; `MarioTennisFever_v1.1.1/base` da `0400d4201c6ea000` y "Mario Tennis Fever". No se extrajo ni recompiló ningún juego instalado.

Pendiente: elegir la carpeta raíz de un dump (`<juego>/base` + `<juego>/updates/<versión>`) no toma la actualización automáticamente; los dumps de Switch 2 no traen NACP, así que su nombre sigue siendo provisional (`nombre_fuente: archivo`) salvo motor especial; la estructura del `.nup` en 0x20–0x30 de cada título no está documentada y no se usa.

Seguimiento (mismo día): `make test-identidad` corre `tests/identidad_juego_test.py` y es prerrequisito de `make test` (si falla, la suite falla). Los nombres de archivo con guiones como separadores (`Mario-Tennis-Fever-Switch-2`, sin espacios y con 2 o más guiones) se muestran con espacios ("Mario Tennis Fever"); un solo guion (`Spider-Man`) o un nombre con espacios conserva sus guiones.

### Medio float y PRMT en la bajada propia (sesión Claude, 2026-11-12)

**Medio float** (`tools/sm86_baja_medios.py`, nuevo): HADD2, HMUL2, HFMA2, HSETP2 y HSET2.
- **Encoding:** la especificación generada solo tenía un bit de sufijo por operando, así que el mapa salió de
  nvdisasm, un bit a la vez y en cada forma. Por ejemplo, el sufijo de A va en los bits 74-75 y el de B en 60-61;
  HFMA2 cambia el lugar de B y C según la forma. ptxas confirmó dónde van H0 y H1 en el inmediato.
- **Bajada:** usa siempre las formas R de Maxwell. Los inmediatos y las constantes pasan antes por un temporal,
  porque Ryujinx recorta el inmediato a 10 bits por mitad y lee la constante como F32. Los `-`/`||` que Maxwell no
  tiene se resuelven con el signo del producto o con un AND sobre los bits de signo.
- **Tres pruebas:**
  1. Ejecución SM86 contra lo bajado (`probar`): 0 distintas. Nueve mutaciones; las que caen en la bajada se
     detectan.
  2. Oráculo nvdisasm (`oraculo`): compara la lectura de operandos y modificadores. Detecta lo que la ejecución no
     puede ver (B y C cambiados, mitades del inmediato al revés, un sufijo corrido). Encontró dos casos que la
     primera versión manejaba mal:
     - HMUL2/HFMA2 con FMZ y FTZ a la vez es una instrucción inválida, y la regla la aceptaba.
     - En HADD2.F32 el bit 73 no aparece en el texto de nvdisasm.

     Los dos quedaron sin regla.
  3. GPU: HADD2 y HFMA2 (con `-A` y `.H1_H1`) bajados, traducidos por `totk_xlate` y ejecutados en la RTX 4060
     dan el valor esperado.
- **Censo de nxnative:** 111 de 158 (antes 101).

**PRMT: fallo corregido.** La prueba en la GPU mostró que `PRMT R5, R1, 0x1032, RZ` bajado daba 0, en lugar de
0x33441122, sin ningún error. Causa: la regla anterior bajaba al `PrmtR` de Maxwell, y el Ryujinx que se compila
(`build/xlate/ryujinx`, `InstEmit.cs`) no implementa PrmtR/PrmtI/PrmtC/PrmtRc: solo deja un log.
- **Ahora** (`tools/sm86_baja_prmt.py`): con selector inmediato y modo normal, se arma byte por byte con BFE/BFI,
  incluida la réplica del bit de signo.
- **Pruebas:** ejecución contra SM86 (0 distintas, cuatro mutaciones detectadas) y GPU (selector `0x7e40`, con
  signo, da `0x80ff0244`).
- **Corrección de la prueba en la GPU:** al principio usaba el selector `0x8e40`, que da `0x00ff0244`. Con un byte 3
  esperado en 0 no se veía un error que deje ahí lo que tenía el temporal (empieza en 0), y la mutación `k == 2` pasó
  sin detectarse. Con `0x7e40` la prueba la detecta.
- **Sobre las mutaciones:** se corren con `python3 -B`. Una mutación que no cambia el tamaño del archivo, restaurada
  en el mismo segundo, dejaba un `.pyc` viejo que Python tomaba como vigente: así se vio un fallo falso en
  `make test`.
- **Sin regla:** selector en registro o en constante, y los modos F4E, B4E, ECL, etc.

**Revisión general:** se compararon todas las instrucciones Maxwell que generan las reglas (también las de nombre
armado en tiempo de ejecución) con las 49 que este Ryujinx no implementa. Solo coinciden PrmtR (corregida) y Pixld
(ya anotada en pendientes).

**Límite conocido:** Ryujinx calcula el medio float en F32 y redondea al final. Una suma o un FMA puede redondear dos
veces donde el hardware redondea una; lo mismo pasa con los shaders de Switch 1.

### Codec de vídeo Switch 2: diagnóstico y ABI local (12 de noviembre de 2026)

Mario Tennis Fever ya supera inicialización de ventanas y NVN, pero no presenta ningún cuadro. El cierre actual no
es SIGSEGV: el SDK propaga `UnknownCommand` desde `nx2:gsv` 991 y ejecuta `svcBreak Panic` en
`movie::VideoFrame::GetEndOfStreamState` / `movie::VideoDecoder::Configure`. Los sondeos previos de éxito vacío en
GSV 991 y `nx2:viddec` 200/101 solo condujeron a `GetInputEvent` no implementado y `svc 0x80`; fueron retirados.

La build local `build/mtf-ro` es SDK 20.5 y contiene la familia de símbolos `nn::codec` VP9: work-buffer sizing,
ambas inicializaciones, finalización, registro/desregistro de buffers, Start/Stop/Flush, evento de envío,
SubmitInputBuffer, Acquire/ReleaseOutputBuffer y OutputBufferProperties. También incluye el pool y la lectura de
imágenes. El código recompilado muestra que `GetVp9DecoderSubmissionReadyEvent` devuelve `decoder + 8`; no se debe
usar el desplazamiento `+0x100` de SDK más reciente sin distinguir la versión.

La referencia de implementación de nxnative es `dm/host/hle_codec_video.c` (MIT): VP9 con libvpx en hilo de fondo,
colas de paquetes e imágenes, pool de salida, sincronización, propiedades de frame y EOS. En el equipo está
disponible libvpx 1.17.0. Próximo trabajo prioritario: portar/adaptar esa capa al ABI ARM64 `Ctx` y al kernel de
eventos/handles de nxrecomp; reemplazar los símbolos `nn::codec` en vez de hacer que el juego dependa de respuestas
IPC vacías; enlazar libvpx y añadir pruebas aisladas de VP9/ABI.

**Avance local (12 nov 2026):** añadido `runtime/nxcodec.c/.h`, backend VP9 con libvpx que copia imágenes I420
decodificadas a memoria propia, valida dimensiones/planos y propaga errores. `tests/nxcodec_vp9_test.c` genera y
decodifica dos frames VP9 consecutivos, validando continuidad de referencias, timestamp y planos I420;
`make test-codec` pasa. `tools/compilar.py` y el build local enlazan `-lvpx`.
Como smoke test adicional, el C generado de Mario Tennis se compiló a `build/tmp/mario-vp9-backend` (282 unidades,
libvpx resuelta por `ldd`); este ejecutable de prueba no se lanzó porque aún no tiene la sustitución HLE del codec.
Esto aún no sustituye los símbolos `nn::codec`, no administra pools/eventos del SDK y no integra imágenes al
renderizador. **Mario Tennis Fever sigue sin soporte HLE completo y no está validado como jugable.** Siguiente:
implementar la ABI de decoder/pool confirmada para SDK 20.5, probarla aislada y después ejecutar la película hasta
confirmar que llega un frame a presentación; mantener intacto el ejecutable principal hasta completar la validación.

## Mario Tennis Fever: ejecución aislada y shader BRX (2026-11-12)

- Reconstruí el runtime local y ejecuté `build/mtf-r6/juego` con `RomFS.img.native` y directorios nuevos bajo `build/mtf-r6/isolation/`; no se usó ni tocó la partida guardada normal.
- Corregí `nxcodec_syncpt_create` para crear el evento interproceso. En esta ejecución el juego pasó la inicialización del decodificador VP9 y renderizó la cinemática a 2560x1440 en Vulkan/RTX 4060. Esto no demuestra todavía entrada al menú ni jugabilidad.
- La barrera siguiente, en la ruta de shader SM86 directa, es una traducción de vertex shader: `BRX` en el archivo de entrada `ad7c54ee...b8a8`, instrucción Ampere reportada en `0x420`. La repetición exacta offline de `totk_xlate --serve` devuelve `BRX with no target found in the c1 jump table`.
- Para no adivinar la causa, añadí `TOTK_XLATE_KEEP_FAILED=1` en `runtime/nvn/gfx_shader.c`. En ejecución diagnóstica conserva el `.code` y `.job` (incluye `c1`) solo al fallar, para reproducir el shader sin volver a entrar al juego. Queda apagado por omisión.
- Artefactos aislados: `build/mtf-r6/shader-cache/ad7c54ee3646866198fa0784383a7375223f91eee0c45b00f457efc7da43b8a8.{code,job}`; 4480 bytes de código enviado, etapa `vs`, `c1` de 256 bytes. Reproducción: `build/mtf-r6/diagnostics/brx/replay.job`.
- La prueba con `NX_SM86_BAJADA=propia` no es una solución global: en este build los shaders fallan antes con instrucciones no cubiertas como `ALD.64`, `SULD.P.2D` y `UIADD3`. El shader BRX capturado también comienza con una instrucción que esa ruta no acepta. No activar esta opción por defecto.
- Estado: el proceso de prueba se cerró tras la captura. El título/menú aún no está verificado. Próximo paso: analizar el `BRX` del artefacto con Claude y revisar la relación entre las direcciones de la tabla c1, la base del código Ampere y el rango de bloques del decoder; añadir una prueba sintética del caso antes de cambiar la resolución de destinos.

### Corrección del BRX de Mario Tennis

- Causa confirmada en `totk-pc-recomp/tools/xlate/Program.cs`: `Accessor` entrega los bytes y las lecturas de c1, pero no implementaba `QueryConstantBuffer1Size()`. La interfaz Ryujinx devuelve 0 por omisión; `FindBrxTargetsAmpere` usa ese tamaño como fin de tabla, no lee ni una entrada y el emisor rechaza el BRX por falta de destinos.
- Cambio local en el traductor: `QueryConstantBuffer1Size() => _c1.Length`.
- Se compiló un traductor paralelo en `~/Projects/totk-pc-recomp/build/nxrecomp-brx-debug/totk_xlate`, sin sustituir el anterior.
- Reproducción con el shader VS conservado: antes `fail ... BRX with no target found`; después `ok ad7c54ee...b8a8`. El SPIR-V resultante pasó `spirv-val --target-env vulkan1.2`.
- Volví a ejecutar `build/mtf-r6/juego` con el traductor nuevo y una caché vacía y aislada. Confirmé render VP9 2560x1440 y escenas 3D posteriores; a los 3 minutos el proceso seguía activo, sin errores de traducción, sin Panic y sin otros `svcBreak` aparte de los avisos normales de PreLoadDll/PostLoadDll. El menú y los controles aún requieren verificación.
- Para que NX2Linux use la corrección al jugar, falta activar este traductor desde la ruta que `motor.py` selecciona por defecto (`totk-pc-recomp/build/xlate/totk_xlate`) o configurar `TOTK_XLATE` por juego; primero revisaré y respaldaré el binario actual y pediré a Claude una revisión independiente cuando se restablezca su cuota.

### Mario Tennis Fever tras el EOS VP9: pantalla de título y entrada (2026-11-12)

Diagnóstico del proceso vivo `build/mtf-r6/juego-eos-modules` (PID 3549291), sin detenerlo ni adjuntar depurador (`ptrace_scope=1`; `/proc/<pid>/mem` denegado). Su stderr va a una tubería de Codex y no se leyó.

- **No está en el logo ni cargando.** Captura de la ventana (`grim`): es la pantalla de título (arte de Mario Tennis Fever) con el aviso inferior parpadeando. En dos capturas a 1,5 s solo cambia la región del aviso (bbox 516,578–696,622). Los glifos de texto salen como bloques blancos (problema de textura/shader de fuente, fuera de este cambio).
- Sin carga en curso: `read_bytes` de `/proc/<pid>/io` sin cambios en 5 s; la posición de los fd del RomFS sin cambios. Ningún hilo gira: CPU total ≈ 32 % de un núcleo, los hilos del juego en `futex_wait`, el principal en `poll` (bucle SDL). La caché de shaders creció a las 07:05:37–38 (película) y 07:08:33–53 (título); nada después. El juego espera una pulsación.
- **Ruta de entrada estática:** el módulo `ro_dd35eb9e…` importa `nn::hid::GetNpadStyleSet` y `GetNpadState` (una entrada) de FullKey, JoyDual y Handheld. En el SDK 20.5 del juego, `NpadSharedMemoryAccessor` (sdk 0x93cfd14) usa npad en `shmem+0x9A00` con paso `0x5000` y el LIFO en `npad+0x28`: coincide con `runtime/nxinput.c`.
- **Diferencia encontrada:** `nn::hid::detail::GetNpadStates` (sdk 0x93d0540) trata cada entrada como un seqlock: con el bit 0 del número de la entrada (`entrada+0`) encendido reintenta (`TBNZ`), compara el número antes y después de copiar y exige que dos estados seguidos difieran en 1. El runtime ponía en la entrada el número de muestreo, que sube de 1 en 1: la mitad de las entradas eran impares. Una lectura de una entrada esperaba al siguiente muestreo (≤ 5 ms de giro); una de varias no terminaba nunca.
- **Cambio:** con `NX_PLATAFORMA=switch2`, `lifo_push` escribe en la entrada `2 × muestreo` (par) y `2 × muestreo − 1` (impar) mientras copia el estado; el muestreo del estado sigue subiendo de 1 en 1. Switch 1 queda igual.
- **Prueba:** `tests/hid_npad_seqlock_test.c` (`make build/hid_npad_seqlock_test`, incluida en `test-startup`) reproduce el lector del SDK sobre el LIFO del runtime con el hilo de muestreo activo. Con el `nxinput.c` anterior falla (`1:0 17:0 portátil:0`); con el cambio pasa. `make test-startup` pasa. La prueba Switch 1 `mandos` (libnx, `NX_PULSAR`) compilada aparte en `/tmp` da la salida esperada.
- **Sin verificar:** no se envió ninguna pulsación al proceso vivo y el cambio no está en ese ejecutable (necesita recompilar el runtime del juego). No está probado que el título pase al menú. Para la lectura de una entrada que usa el juego, el seqlock solo explica esperas cortas, no un bloqueo permanente; si al pulsar A (tecla `Z`; Enter es `+`) con la ventana enfocada no avanza, la causa está en otra parte.
- **Hallazgo para verificar el menú:** `NX_PULSAR` solo avanza en `nx_display_present` (presentación por software). En la ruta Vulkan no se llama a `nx_input_frame`, así que hoy no se puede guionizar la entrada de un juego Switch 2. Habría que llamarlo por cuadro presentado en la ruta Vulkan; no se cambió.

#### Corrección: Z con la ventana enfocada no cambió la pantalla (`build/mtf-r6/juego-hid-fix`)

Codex compiló el arreglo del seqlock y envió Z (A) con la ventana enfocada; la pantalla no cambió. Lo anterior no prueba que el juego esté esperando entrada ni que la entrada funcione.

- **Ruta revisada:** `SDL_EVENT_KEY_DOWN/UP` (`run_vulkan` en `nxdisplay.c`) → `nx_input_event` → `publish` → `lifo_push` en FullKey (npad 0, `+0x9A00+0x28`) y portátil (`+0x31A00+0x378`). En el SDK traducido, `GetNpadState` es `detail::GetNpadStates` con una entrada: solo lee la entrada más nueva. Las restricciones de control-pad (`NpadSharedMemoryAccessor` +0x70/+0xF0) son campos del accessor que valen 0 y solo enmascaran direcciones opuestas de la cruceta, no A.
- **Defecto demostrado:** si `KEY_DOWN` y `KEY_UP` llegan en el mismo lote SDL (pulsación sintética o muy rápida), A solo existe entre dos escrituras del LIFO. El muestreo siguiente la tapa antes de que el juego lea. `tests/hid_key_cycle_test.c` con el `nxinput.c` anterior: `el juego vio A en 0 de 20 cuadros siguientes`. Una pulsación sostenida de 60 ms sí llegaba como B_A, con y sin el cambio.
- **Cambio mínimo:** un botón de teclado o mando soltado antes de 70 ms queda apretado hasta cumplirlos (`MIN_HOLD_NS`, dos cuadros a 30 fps). El hilo de muestreo lo suelta. `NX_PULSAR` no cambia. Con el cambio: 20 de 20; la sostenida se suelta a los 200 ms; un lector de 17 estados ve números de muestreo consecutivos.
- **Diagnóstico opcional:** `NX_TRAZA_ENTRADA=1` imprime en stderr con prefijo `[entrada]`, hasta 400 líneas:
  - la memoria de hid adjunta y si usa el seqlock de Switch 2;
  - el foco de la ventana;
  - cada tecla o botón de mando (sin repeticiones) con el bit asignado;
  - lo publicado: cola, número y muestreo de la entrada FullKey más nueva, y sus botones;
  - las liberaciones diferidas.
- **Cómo leer la traza:**
  - Sin línea de memoria adjunta: el juego no pidió la memoria por `IAppletResource` y el LIFO que escribimos no es el que lee.
  - Sin líneas `tecla`: SDL no entrega los eventos (foco o compositor).
  - Con `publicado … botones 0x1` y la pantalla sin cambio: la entrada llega al LIFO y el bloqueo está en el juego. Puede ser otra condición del título: estilo, cuenta, applet o estado de carga.
- **Sin verificar:** no se tocó el proceso `juego-hid-fix`. No se sabe si la Z de Codex fue una pulsación sintética, que el defecto explica, o una sostenida, en cuyo caso la causa está en otra parte. Falta recompilar y repetir con `NX_TRAZA_ENTRADA=1`.

#### Actualización: Mario Tennis Fever llega a la cancha; `LDC.IS` y `CS2R SRZ` (12 nov 2026)

- La build `build/mtf-r6/juego-recfix3`, con la corrección genérica de `SHF.L.U32` para detectar destinos `BRX`, se ejecutó 10 minutos con RomFS nativo y directorios de guardado/SDMC aislados. No se cerró por crash: `timeout` terminó la prueba con código 124. La pantalla avanzó hasta una escena de cancha, pero con triángulos negros, cuadro de diálogo ilegible y errores Vulkan de viewport fuera de límites; no se considera jugable.
- Dos shaders nuevos fallaron en el traductor Ampere por `LDC` con modo de dirección. El shader `ps` `37b1a070…` contiene, en `0xd0`, `LDC.IS R9, c[0x0][R9]`. Campos crudos: tamaño B32, modo `.IS` = 2, banco inmediato 0, registro de dirección R9, bit bindless 91 = 0. No es un acceso bindless.
- `runtime/nvn` registra que el traductor Ampere de `totk_xlate` rechaza todos los modos de dirección en `ALdc`; por eso ese camino no puede procesar el shader. La semántica de `.IS` que aplica el frontend Maxwell de Ryujinx y que ya implementa la bajada propia de nxrecomp es: `slot = banco + (Ra >> 16)`, `offset = (Ra & 0xffff) + desplazamiento_signed`; conserva acceso y tamaño. La prueba `SOLO=LDC python3 -B tools/sm86_baja.py probar 1000` dio 1000/1000 sin errores.
- Añadí `tools/sm86_baja_cs2r.py`: solo traduce `CS2R` desde `SRZ` a cero (un registro para 32 bits, dos para 64); otros registros especiales fallan explícitamente. `tests/sm86_cs2r_test.py` pasa. El shader real anterior ahora completa la bajada propia y `totk_xlate` responde `ok`; `spirv-val --target-env vulkan1.2` también lo acepta.
- **Pendiente crítico:** no se ha ejecutado el juego con esa ruta propia después del cambio. Una ejecución propia anterior reportó otras instrucciones ausentes (`SULD.P.2D` y `UIADD3` uniforme), así que esta corrección aislada no demuestra que el juego vaya a renderizar correctamente. El camino predeterminado sigue rechazando `LDC.IS`. No se modificó el código del traductor externo ni se copió código GPL.
- Nintendo Switch Sports Resort continúa en `tools/compilar.py` para x86-64, PID 3681408 al último sondeo; Claude conserva la responsabilidad sobre esa compilación. No se observó todavía un ejecutable nuevo ni se inició el juego.

### Bajada propia de SULD.P.2D observada en Mario Tennis Fever (2026-11-12)

- `nvdisasm` confirmó que el shader `44e263c8…` usa `SULD.P.2D.R.IGN R3, [R4], 0x0, 0x8` en el offset `0x140`; el descriptor está en el buffer 0, offset 8, con máscara del canal R. Es una lectura de superficie, no un `TLD` de textura ordinario.
- `tools/sm86_baja_suld.py` añade una bajada propia a Maxwell `Suld`, conserva la guarda, coordenadas, dimensión, máscara de canales y desplazamiento del descriptor. Rechaza dimensiones distintas de 2D, buffers distintos de 0, formatos no reconocidos y registros fuera de alcance. La regla se carga automáticamente desde `sm86_baja.py`.
- La referencia de Hookshot confirma que su cambio reciente habilita `SULD.P` 1D y que la ruta Maxwell ya manejaba 2D; la adaptación local usa el formato de instrucción y el encoder Maxwell existentes, sin copiar ese código: https://github.com/NotRexed/Hookshot/pull/1447
- `python3 -B tools/sm86_baja_suld.py probar` pasa para el encoding extraído y verifica el rechazo de dimensiones y buffers no admitidos. Falta probar el shader completo y luego el juego: este avance no acredita aún que el enlace de la superficie NVN2 esté resuelto en Vulkan.

### Nintendo Switch Sports Resort: bootstrap de `nx2:chatgsv` (2026-11-12)

Las ejecuciones locales `run9`–`run12` ya superaban `chat:u` y GSV 1201/1202, pero no abrían ventana. El último HLE respondía éxito vacío a `nx2:chatgsv` comandos 1 y 11; los registros mostraron `svcWaitSynchronization` con cero handles, un crecimiento hasta 1768 hilos a los 20 s y trazas `NX_TRAZA_SVC` que llenaron un archivo de prueba de 409 MB. Los procesos de prueba fueron terminados; no se modificaron partidas.

Corrección local:
- `runtime/nxsvc_am.c`: la sesión de `InitializeChatContext` conserva un ID local válido (1); comando 1 lo devuelve como u32; comando 11 valida el ID y devuelve un handle copiado para un evento local no señalizado. Cada copia recibe un handle guest separado sobre el mismo `KEvent`, de modo que cerrar una copia no invalida la propiedad del servicio. Los comandos desconocidos ya no responden éxito silencioso.
- `tests/applet_startup_test.c`: prueba la cadena 1201/1202, el ID, argumentos incompletos/incorrectos, el tipo y estado inicial del evento y handles de copia distintos que apuntan al mismo evento.
- El arnés temporal `/tmp/sr-run/lanzar.sh` ya limpia `NX_TRAZA_SVC` y `NX_TRACE_WAITS`, que heredaba de la sesión de depuración; así evita volver a generar registros de cientos de MB.

Verificación: `make build/applet_startup_test && build/applet_startup_test` → `AppletOE startup, chat GSV id/event ABI, GSV syncpoints, and video codec session ABI: PASS`.

**Sin verificar todavía:** falta recompilar Sports Resort con este runtime y relanzarlo. El ID 1 y el evento representan un contexto local sin GameChat/cámara/red; no implementan GameChat real. La meta siguiente es confirmar que desaparece el bucle de espera, llega una ventana, se mide frametime y se inspeccionan los recuadros. No declarar el título jugable hasta esa prueba.

### Sports Resort: progreso en el arranque de GameChat (2026-11-12)

Al lanzar Sports Resort desde NX2Linux con `NX_DATOS_SISTEMA` apuntando al archivo vacío de prueba para `0x4000000000000849`, pasó el `QueryMountSystemDataCacheSize` que antes abortaba. El archivo es un stand-in de 112 bytes, no contiene datos reales del sistema y no demuestra compatibilidad de ese cache.

La siguiente ejecución identificó `nx2:chatgsv` comando 103 durante `nn::chat::detail::InitializeUserService`. Una traza IPC limitada capturó peticiones de 12 bytes con nombre `chatN` de ocho bytes (relleno NUL) y versión u32 no nula; esta build envió `chat2/1`, `chat7/2`, `chat8/3` y `chat9/4`. El runtime responde éxito solo a ese formato sintáctico en el bootstrap local; no implementa funciones online ni audio/video de GameChat. `tests/applet_startup_test.c` comprueba el formato y rechaza tamaño, nombre y versión inválidos. La prueba focalizada pasó.

Tras admitir `chat2/1` y `chat7/2`, el juego avanzó a `chat8/3`; al admitir ese par, avanzó a `chat9/4`. La fuente actual valida la familia `chatN` y versión no nula para evitar recompilar por cada variante. La build de Sports Resort aún necesita recompilarse con ese cambio y probarse. El usuario tiene otra recompilación activa; evitar concurrir con ella. La última build ejecutada se detuvo en `chat9/4`; no hay evidencia todavía de que aparezca una ventana o menú.

### Mario Tennis Fever: carga del NRO de GameChat

El registro anterior de Mario Tennis Fever llega a `nn::ro::LoadModule` y encuentra un NRO con SHA-256 `dd35eb9ebc3b053927671bfd46222877cca9e0651ae75f43381859cab894ead8`, pero no estaba traducido: `ldr:ro` comando 0 devolvía UnknownCommandId y el SDK abortaba. Una nueva recompilación iniciada por NX2Linux usa `--modulos-ro` con la carpeta local `nro`; su fase de compilación x86-64 sigue en curso y aún no hay ejecutable actualizado ni prueba de arranque.


## Mario Tennis Fever: shader LDC bindless/mode (2026-11-12)

- Evidencia visual del usuario: cancha con grandes triángulos negros y texto del diálogo en bloques blancos.
- `ultima_partida.txt` repite fallos de traducción de shaders para la instrucción Ampere `LDC` `000e2400000088000000000017177b82` (`NotSupportedException: ... LDC with a bindless bank or an address mode`).
- Decodificación local: SM86 `LDC`, dirección mode 2, tamaño 32-bit, `R23`; el rechazo reportado es por el modo de dirección que el traductor recibe sin bajar a Maxwell.
- La bajada propia ya emite una LDC Maxwell (`0xef94200000071717`) para esta instrucción. La comparación semántica de esa instrucción dio cero diferencias; además `SOLO=LDC python3 -B tools/sm86_baja.py probar 3000` pasó (3000/3000).
- Configuré solo Mario Tennis Fever con `NX_SM86_BAJADA=propia` en su `juego.json`, para que el próximo arranque use la bajada local y no reenvíe esa forma SM86 rechazada por `totk_xlate`. El proceso que ya está abierto no lee el cambio; no lo interrumpí.
- Pendiente de verificación: cerrar y volver a abrir el juego, confirmar que el registro ya no repita ese error y revisar si desaparecen los artefactos. Otros opcodes SM86 aún podrían fallar en la bajada local y deben diagnosticarse con su propio registro.

## 2026-11-12 — Mario Tennis Fever: captura con geometría/texto dañados

La captura muestra triángulos negros en el escenario y texto convertido en bloques blancos. La evidencia de shader asociada apunta a una lectura SM86 `LDC.IS` que el traductor previo rechazaba; con la bajada opcional a Maxwell, Ryujinx aceptaba la instrucción pero `QueryConstantBufferUse()` devolvía la máscara vacía por omisión, por lo que la lectura dinámica se convertía en cero.

Cambios de esta comprobación:
- `tools/xlate/Program.cs`: Accessor informa los 18 slots uniformes NVN representados por el runtime (`c[0]..c[17]`) para que LDC con índice dinámico genere selecciones/cargas reales.
- `tests/sm86_programa_test.py`: añade caso GPU de LDC.IS y mensajes de resultado.
- `tests/sm86_programa_vk.c`: aumenta la capacidad de bindings de la prueba; reflejar los 18 cbufs más el ssbo excedía el límite anterior de 15 entradas y hacía inválida la prueba.

Verificación en RTX 4060: `LDC.IS` → Maxwell → SPIR-V produjo todos los valores esperados en 64 hilos. Los casos ordinarios, PRMT, HADD2 y HFMA2 también pasaron. La prueba separada `saltos`/BRX falló en esta corrida (48 de 64 resultados divergentes); la suite no se declara verde y ese fallo queda pendiente de aislar. La captura visual aún requiere reiniciar con el ejecutable/runtime reconstruido y el traductor actualizado; no se afirma todavía que la escena esté corregida.


### Seguimiento visual de Mario Tennis Fever — 2026-11-12

- `app/nx2linux/motor.py` ahora pasa `NX_SM86_PROGRAMA` a `tools/sm86_programa.py` cuando la fuente local está disponible; la variable específica del título conserva prioridad. `tests/app_entradas_test.py` comprueba ambos casos.
- La bajada opcional `NX_SM86_BAJADA=propia` no cubre shaders reales de este juego: el registro mostró `SHFL.UP`, `UIADD3` y `SUST` sin regla. Se quitó esa opción del perfil de Mario Tennis Fever para usar el traductor SM86 estándar, ya probado con el traductor AOT parchado. No se borró su caché ni se tocaron partidas.
- Corregido el servicio HID: `GetNpadJoyHoldType` es el comando 121, responde un `u64` con `0` (vertical/predeterminado); 127 es `StopLrAssignmentMode`, sin payload. El mapeo anterior hacía abortar el juego en `nn::hid::GetNpadJoyHoldType`. Regresión `make build/hid_startup_test && build/hid_startup_test`: PASS.
- Relink del ejecutable Mario Tennis Fever: 285 archivos. Ejecución desde NX2Linux: llegó al video de introducción con imagen nítida y sin errores de traducción de shaders; proceso seguía activo al verificar. La captura anterior con el menú corrupto correspondía a la bajada propia incompleta.
- La nota anterior sobre BRX que reportó fallo con un `dotnet publish` sin parches no describe el build usado finalmente: con `tools/build_xlate.py` y los 18 parches oficiales, las pruebas dirigidas de BRX, LDC.IS, PRMT, HADD2 y HFMA2 pasaron en RTX 4060.
- Pendiente: probar controles y avanzar a una partida; no se enviaron entradas durante esta validación.

### Fuente de texto de Mario Tennis Fever — 2026-11-12

Corrección del diagnóstico inicial: la causa más probable de los bloques de texto no era únicamente la ausencia de símbolos de botones. La documentación de nxnative describe el mismo fallo en Mario Tennis Fever: el segundo `ScalableFontEngine` pide 50 KiB para su caché, la TTF anfitriona necesita más, `FSS_load_font` falla con 201 y el juego ignora el error. `SetFont` falla después y el caché de glifos devuelve nulo. El mínimo documentado por esa implementación es 512 KiB. Referencia: [nxnative, shared fonts](https://github.com/seedds/nxnative/blob/main/docs/reference/services.md#shared-fonts).

Cambios locales:
- `recomp/nxrecomp.py` admite la regla `símbolo @funcion`: emite también el cuerpo ARM64 recompilado bajo un nombre auxiliar y entrega su `NxFn` al wrapper. El wrapper puede ajustar argumentos y continuar llamando el código original; las reglas HLE previas no cambian.
- `runtime/nxfont.c` envuelve `ScalableFontEngine::Initialize`, `GetPointerToWorkBuffer` y `Finalize`. Para motores que piden menos de 512 KiB, inicializa el motor con un buffer temporal de 512 KiB. El getter devuelve el buffer original del juego, que la aplicación libera; el temporal se libera al finalizar el motor. Si no se puede reservar el temporal, se informa y se conserva la ruta original.
- `recomp/sustituciones-switch2.txt` registra los tres métodos SDK por sus símbolos mangled, sin direcciones de juego.
- Makefile, compilador Python y pruebas incluyen `runtime/nxfont.c`; `tests/wrap_sustitucion_test.py` comprueba la emisión del cuerpo y del wrapper, y `tests/nxfont_work_test.c` comprueba buffers pequeños, getter, finalización y el caso de 512 KiB existente.

Verificación: las dos pruebas nuevas, `tests/sustituir_test.py` y `tests/compilar_runtime_test.py` pasan. Se recompiló Mario Tennis Fever a C desde sus módulos instalados, en `/tmp/nx2linux-mario-fontfix-c`; el registro confirma `47 funciones reemplazadas (44 HLE, 3 envueltas)` y 109.364 funciones emitidas. El enlace del ejecutable candidato está en curso. Aún no se ha visto el resultado en el juego; hace falta iniciar ese candidato y comprobar los glifos y la carga de fuente.

### Aclaración posterior: captura de texto en bloques y estado real del binario (2026-11-12)

- La afirmación anterior de que el arreglo de fuente seguía pendiente quedó desactualizada: `/tmp/nx2linux-mario-fonttrace` se enlazó el 12:32 y se ejecutó con `NX_TRAZA_FONT`. El registro muestra que el motor pidió 51.200 bytes, recibió 524.288, y las llamadas observadas a `LoadFont` y `SetFont` devolvieron `0`.
- Eso prueba que esas llamadas no reportaron error; no prueba que el juego generara glifos correctos. La misma ejecución produjo 1.420 errores de traducción de shader, incluyendo `LDC` con modo de dirección, y terminó con `svcBreak Panic` en `GetNpadJoyHoldType`. La imagen de cuadros blancos no se puede atribuir solo al buffer de fuente; el renderizado de shaders también estaba incompleto. La asociación exacta del shader fallido con cada glifo de la captura sigue sin demostrarse.
- `build/xlate/totk_xlate` del proyecto totk-pc-recomp tenía fecha 10:40, anterior al cambio de `QueryConstantBufferUse()` en `tools/xlate/Program.cs` (11:47); por tanto el candidato usó un traductor obsoleto para el arreglo de `LDC.IS`.
- Construí una copia aislada y actual del traductor en `/tmp/nx2linux-totk-xlate-latest/totk_xlate`, sin reemplazar el binario compartido. El smoke test de SPIR-V Maxwell produjo respuesta `ok`, y `spirv-val --target-env vulkan1.3` terminó con código 0.
- Aún no se ha validado el `LDC.IS` de un shader real del juego con esta copia ni se ha vuelto a ejecutar el candidato usando el entorno completo de NX2Linux. Una ejecución directa sin ese entorno terminó antes de inicializar gráficos por `GetInfo(29)`, así que no aporta evidencia sobre la imagen. El ejecutable instalado en la biblioteca data de 12:02 y también es anterior a estas pruebas.
- Próximo paso: volver a lanzar mediante `entorno_juego()` (con rutas temporales de guardado/caché y `TOTK_XLATE=/tmp/nx2linux-totk-xlate-latest/totk_xlate`), observar errores de shader y capturar imagen. No declarar corregidas las letras hasta verificar que el texto se vea en esa ejecución.

### Sports Resort: SIGSEGV al cargar recursos enumerados (2026-11-12)

- Registro de las 14:24:33 AST: SIGSEGV en dirección `0x150`; el backtrace guest pasa por una ruta de carga de recursos. La inspección del C recompilado y del ejecutable enlazó la lectura `[x23+0x150]` con `x23 == 0`: el loader devolvió null porque el juego intentó cargar una entrada llamada `.listing` como recurso.
- La RomFS extraída contiene 530 archivos `.listing`, respuestas `LIST` de FTP dejadas por `wget --mirror`; cada directorio tenía uno. No son recursos del juego.
- `tools/romfs_native.py` ahora omite una entrada `.listing` solo si tiene al menos una línea y todas coinciden con el formato Unix de FTP. Los archivos vacíos, solo espacios u otros `.listing` se conservan. `FORMAT = 2` invalida el sello anterior de dos campos para forzar la reconstrucción de la imagen nativa.
- Regresiones: `tests/romfs_native_test.py` cubre listados FTP, conservación de `.listing` ajenos/vacíos y reconstrucción desde sello viejo. `python3 tests/romfs_native_test.py -v`: 4 pruebas OK. Verificación local del archivo de Sports Resort: conversión CoW terminó y excluyó 530 `.listing`; `RomFS.img` original conservó su mtime. La imagen derivada `RomFS.img.native` se regeneró el 12 de noviembre a las 14:32 AST; el cambio reciente para conservar `.listing` vacíos no altera esos 530 archivos.
- La corrección no se ha validado en una nueva sesión de juego. El siguiente paso es iniciar Sports Resort desde NX2Linux con la imagen `.native` recién generada y comprobar si supera este acceso nulo; puede aparecer un fallo posterior.

### Avisos de coredump de las pruebas negativas (2026-11-12)

- Los avisos de proceso `t` a las 14:19 y 14:23 eran SIGABRT intencionales de variantes negativas temporales de la prueba HID (`__assert_fail → abort`), no crashes de Mario Tennis ni Sports Resort. No hubo OOM; los volcados existentes no se borraron.
- `tests/hid_npad_condition_test.c` cambió sus comprobaciones a fallos con código 1 y limita `RLIMIT_CORE=0` solo en los hijos de prueba. Tras el cambio, la prueba nueva y `hid_startup_test` pasan y `coredumpctl list --since '2026-11-12 14:26:51'` no encuentra nuevos volcados.
- El arreglo HID de Mario Tennis publica modo y `HidNpadIdType_No1` (`0`, jugador 1) en `NpadCondition` únicamente con `NX_PLATAFORMA=switch2`, en coherencia con el Npad conectado que `nxinput` expone. La regresión ahora reproduce los errores `2202-0710` y `2202-0751` sobre memoria vacía y verifica que ambos getters lean el estado tras adjuntar HID. `build/hid_npad_condition_test` y `build/hid_startup_test`: PASS; compilación `clang -O2 -Wall -Wextra -Iruntime -c runtime/nxsvc_hid.c`: sin avisos. Todavía falta que el usuario vuelva a comprobar en NX2Linux el selector de modalidad; no se declara corregido en ejecución real.

### Estado del binario de Sports Resort y evidencia del SIGSEGV (2026-11-12)

- NX2Linux recompiló el ejecutable instalado de Sports Resort a las 14:48:43 AST: `juego`, 1.253.608.560 bytes, 671 archivos compilados. La RomFS derivada se había regenerado a las 14:32:49 AST.
- Al revisar el estado después de esa compilación, `ultima_partida.txt` seguía fechado a las 14:24:33 AST, con el fallo anterior en `0x150`; `coredumpctl list --since '2026-11-12 14:40:00'` no encontró volcados. Por tanto, esa evidencia no demuestra un fallo del ejecutable de las 14:48 ni que la corrección haya funcionado.
- El usuario mostró después un aviso de código 139, pero la captura por sí sola no proporciona PID, instrucción ni un registro nuevo correlacionable. La atribución del aviso al ejecutable recompilado queda pendiente de una ejecución del binario actual cuyo `ultima_partida.txt` se actualice. No se inició el juego desde la sesión de Codex.
- La captura más reciente coincide con la compilación que termina a las 14:22:47 y el registro `ultima_partida.txt` de las 14:24:33; por tanto, documenta el mismo acceso a `0x150` causado por el `.listing` FTP, no un fallo nuevo posterior a regenerar `RomFS.img.native` o recompilar el ejecutable. El usuario pidió abrir otra sesión de Claude para este fallo; el intento respondió `usage_limit_reached` (límite de 5 horas, reinicio indicado a las 16:50 AST), así que Claude no llegó a inspeccionar el caso.
- Se abrió la sesión delegada de Claude `21d41c80-5a4a-4755-8570-956e122e9621`; Claude alcanzó el límite de cinco horas durante la inspección, sin editar archivos ni entregar conclusión. El registro de esa sesión confirma cero líneas añadidas o eliminadas. Revisión posterior: no hay proceso de compilación ni proceso `juego` activo.

### Sports Resort: runtime HID actualizado en el ejecutable instalado (2026-11-12)

- Después de incorporar la limpieza de botones/ejes al perder foco o desconectar el mando, NX2Linux detectó que Sports Resort tenía el runtime desactualizado. Se inició desde el botón **Actualizar runtime**; la aplicación mostró el avance y terminó la etapa `Compilar a x86-64` a las 15:04:29 AST: 671 archivos compilados con 8 hilos.
- Comprobaciones posteriores: `juego` actualizado a las 15:04:28; el registro de construcción cierra correctamente; el binario contiene el mensaje nuevo `mando SDL %u desconectado; limpiando estado HID`; la biblioteca refrescada muestra `Compilado · Switch 2 experimental`. No quedó ningún compilador activo.
- No se abrió el juego. La última `ultima_partida.txt` disponible todavía es la de las 14:24; esta actualización solo incorpora el nuevo runtime y no valida el arranque ni demuestra que el SIGSEGV anterior haya desaparecido. La siguiente prueba de ejecución debe generar un registro nuevo.
- Verificación posterior: `tests/romfs_native_test.py -v` pasa sus 4 casos, incluidos el filtrado conservador de respuestas FTP y la conservación de `.listing` que no son listados FTP. En el estado actual, `RomFS.img.native` sigue fechado a las 14:32:49, `juego` a las 15:04:28, mientras `ultima_partida.txt` sigue a las 14:24:33; no hay proceso del juego activo ni coredump posterior a las 15:00. El código 139 de la captura es, por tanto, evidencia del intento anterior; la build posterior aún necesita una prueba de ejecución del usuario.

### HID: liberar controles al perder foco o desconectar el mando (2026-11-12)

- `runtime/nxinput.c` solo registraba los eventos `SDL_EVENT_WINDOW_FOCUS_LOST` y `SDL_EVENT_GAMEPAD_REMOVED`; una tecla o botón que no recibiera su evento de liberación podía quedar publicado como sostenido indefinidamente. Ahora ambos eventos limpian los botones, liberaciones diferidas y ejes del origen correspondiente antes de publicar el siguiente estado HID.
- `tests/hid_key_cycle_test.c` reproduce una tecla A sostenida al perder el foco y un mando A/eje X activos al desconectarlo; verifica que el estado FullKey vuelve a botones y ejes en reposo.
- `make build/hid_key_cycle_test && build/hid_key_cycle_test`: PASS (20/20 pulsaciones cortas visibles, entrada sostenida visible y liberada, limpieza por foco perdido y desconexión). `build/hid_startup_test`: PASS; `git diff --check`: PASS. El cambio requiere recompilar el runtime embebido para llegar a los juegos instalados; no se inició ningún juego en esta sesión.


### Sports Resort: prueba aislada del ejecutable actualizado — 2026-11-12

- NX2Linux instaló el runtime actualizado a las 15:19:25 AST. La captura del código 139 y `ultima_partida.txt` (mtime 14:24:33) son anteriores a esa build y a la RomFS derivada regenerada a las 14:32:49; no prueban un crash de la versión actual. El registro antiguo termina en SIGSEGV `0x150`; el diagnóstico previo relacionó esa lectura nula con el nombre `.listing` generado por FTP.
- Ejecuté el binario actual mediante `motor.jugar()` con `NX_SDMC`, `NX_GUARDADO`, volcados NRO, pistas, cachés XDG y temporales redirigidos a `/tmp/nx2linux-sports-gdb-f9if1tbj` (directorio privado). La ejecución no generó SIGSEGV ni core durante 1 min 47 s, pero tampoco abrió ventana: el último evento fue `chat:u 3`, después de inicializar NVN2 y Vulkan. Se cerró solo el PID de esta prueba; guardados y datos instalados no se tocaron.
- `gdb -p` no pudo adjuntarse porque `ptrace_scope=1`; no se cambió la configuración del sistema. El log aislado queda en `/tmp/nx2linux-sports-gdb-f9if1tbj/launch.log`. No se demostró que `chat:u 3` sea la causa del bloqueo: es el último mensaje observado.
- Se encargó a Claude investigar la captura y los registros, sin compilar ni lanzar el juego. La API devolvió HTTP 429 `usage_limit_reached`, reinicio 16:50 AST; la sesión no llegó a empezar y no hubo cambios de Claude.
- Estado: el SIGSEGV antiguo no se reprodujo con el ejecutable actualizado en esta sesión, pero el juego aún no llega a una ventana ni a una pantalla jugable. Próximo paso: capturar una traza del hilo en el punto posterior a `chat:u 3` con instrumentación propia del runtime, evitando cambiar `ptrace_scope`, y reintentar la delegación a Claude cuando la cuota se restablezca.


### Sports Resort: traza limitada de SVC y creación de hilos — 2026-11-12

- Una prueba adicional con `NX_TRAZA_SVC=1`, guardado/cachés en `/tmp` y corte automático por memoria mostró que la instrumentación llegó a 6.661 MiB RSS en 2,5 s; el proceso se terminó inmediatamente. En esa ventana los SVC más frecuentes fueron `0x34`, `0x35`, `0x2c`, `0x21` y `0x18`. El orden y las frecuencias están alterados por la instrumentación, por lo que no bastan para afirmar qué llamada causa el crecimiento.
- Otra prueba de hasta 1 s con `NX_TRACE_THREAD_CREATE=1` registró hilos guest 98–104, todos con entry `0xb9515b0`; el hook resuelto por la GOT fue `0x11df7f20`. Esto demuestra creación rápida de varios hilos desde una misma entrada, pero no si es una expansión normal del pool, recursión o fuga. La prueba también se cortó y dejó las partidas intactas.
- No se aplicó un límite artificial de hilos ni se cambió el HLE: faltan datos para distinguir una petición legítima del juego de un defecto en CreateThread/TLS. Próxima instrumentación útil: correlacionar el handle `0x1055` con el nombre y comando de la sesión IPC, y resolver `0xb9515b0` contra los módulos dinámicos cargados; mantener el límite RSS bajo.

## 2026-11-12 — HLE Mii y continuidad del SIGSEGV de Sports Resort

La última captura mostrada por el usuario es código 139/SIGSEGV, pero el archivo local `juegos/04008e001f098000/ultima_partida.txt` no se actualizó con esa captura (mtime 14:24 AST; ejecutable instalado mtime 15:19 AST). `coredumpctl` no registra un core nuevo de Sports Resort. Por tanto, el stack local antiguo que termina en `0x150` durante `_ZdaPv` no se atribuye al crash de la captura actual.

Una traza IPC anterior mostró llamadas a `IDatabaseService` comandos 22, 6 y 3. El contrato público de SwIPC identifica cmd 6 como `BuildRandom(u32 age, u32 gender, u32 race) -> CharInfo`, y NX2Linux contestaba esos comandos mediante éxito genérico con ceros. Se añadió una implementación HLE general en `runtime/nxsvc_otros.c` para comandos 0–4, 6 y 7, con `CharInfo` de 0x58 bytes, seis Miis por defecto, `Get`/`Get1` con buffer limitado y error explícito para comandos no implementados. La forma y valores válidos de los campos se contrastaron con la referencia MIT de nxnative; esta implementación no prueba que Mii sea la causa del SIGSEGV.

Prueba nueva `tests/mii_servicio_test.c`, añadida al objetivo `test-startup`. Verificación: `make build/mii_servicio_test && build/mii_servicio_test` — PASS. Pendiente compilar el ejecutable de Sports Resort en una ruta temporal aislada y correlacionar su nuevo log/core antes de atribuir causa.

Se creó `docs/LLAMA_HANDOFF_20261112.md` con el estado, hipótesis explícitas y próximos pasos para llama.cpp. Claude Code no pudo iniciar una sesión adicional por 429 de cuota; el servicio indicó reinicio a las 16:50 AST. No hay sesión externa trabajando.

## 2026-11-14 — correcciones genéricas (pruebas sintéticas, sin dump real)

- **Fase 2 — `ILibraryAppletCreator` comando 3 (`CreateLibraryApplet`, firmware 20.0.0+).** `runtime/nxsvc_am.c`: el comando 3 reusa el camino del comando 0; el `u64 ThreadId` extra se ignora (nuestros applets no lo necesitan). Antes devolvía `NX_R_UNKNOWN_CMD` y el SDK abortaba (`[RED] ILibraryAppletCreator: comando 3 no implementado`). Referencia: switchbrew AM_services. Prueba: `tests/applet_startup_test.c` crea el applet por el comando 3, lo arranca y verifica su salida (`make test-startup`).
- **Fase 3 — pool físico NVN más grande que la VRAM libre.** `runtime/nvn/vk_memory.c` `alloc_physical` pedía `requiredFlags = DEVICE_LOCAL`; con la VRAM llena VMA devolvía `VK_ERROR_OUT_OF_DEVICE_MEMORY (-2)`, el pool se rechazaba y luego todos los `MapVirtual` fallaban con «is not a physical pool». Ahora `runtime/nvn/vk_phys_mem.h` (`vk_phys_mem_alloc`) pide DEVICE_LOCAL como `preferredFlags`: VMA cae a memoria de sistema cuando la VRAM no alcanza y deja un aviso en el registro. Switch 2 tiene 12 GB unificados, así que esto afecta a cualquier juego grande en una GPU con menos VRAM. Prueba: `tests/vk_pool_fisico_test.c` limita los heaps DEVICE_LOCAL a 16 MiB con `pHeapSizeLimit`, restringe los tipos de memoria a los validos para buffer e imagen de tiling optimo a la vez (como `alloc_physical`; en NVIDIA eso descarta los tipos host-visible, deja VRAM y el tipo de heap de sistema accesible por GPU) y exige que un pool de 64 MiB caiga en ese heap de sistema, y que uno de 4 MiB si quede en VRAM. Verificado que la prueba falla con el codigo anterior (-2) y pasa con el arreglo (`make test`).

Pendiente de Fase 3 y siguientes (necesita un dump propio del usuario o una decisión suya, no se puede verificar con datos sintéticos): resto de la API NVN2 231.x (program builders, imágenes nativas, mesh/task), bajada de los ~1370 opcodes SM86 desconocidos, licencia de `AmpereLowering.cs`/`MeshSpirv.cs` (task/mesh), y la ejecución real de un juego (Fase 5).
