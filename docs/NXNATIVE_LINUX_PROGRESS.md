# NXrecomp ↔ NXnative en Linux: progreso

Plan: «NXrecomp — Plan de compatibilidad con NXnative para Linux». Este archivo registra hallazgos, evidencia,
cambios, pruebas, bloqueos y pendientes. Complementa a `docs/SWITCH2_PROGRESS.md` (fases anteriores) y a
`docs/pendientes.md`.

Referencias usadas en esta sesión (solo lectura; nada se copió al repositorio):
- **NXnative** `seedds/nxnative` @ `1ee02525`, MIT: `dm/host/hle_svc.c`, `dm/host/hle_misc.c`, `dm/host/hle_sdkinit.c`
  y `docs/reference/{threads,memory,services,shaders,rewriter}.md`.
- **Atmosphère** @ `4e3f3703`, GPL-2.0, solo el comportamiento:
  `libraries/libmesosphere/source/svc/kern_svc_exception.cpp` y
  `libraries/libvapours/include/vapours/svc/svc_types_common.hpp` (`BreakReason`).
- **Skyline/Strato** (MPL-2.0) e **Hyjinx**, derivado de Ryujinx (GPL-3.0), solo el comportamiento:
  `IParentalControlService`.

## Sesión 2026-11-11 (Claude)

### Estado inicial

- **Git:** rama `HEAD` en `b9b8a06`, con muchos cambios sin commit de sesiones anteriores (Claude y Codex) en el
  runtime, el recompilador, la app y las pruebas. No se limpió ni se revirtió nada. Esta sesión solo agregó
  archivos o hizo ediciones puntuales, listadas abajo.
- **Herramientas:** clang 23.1.3, Python 3.14.8, GDB 18.1, spirv-val v2026.4, glslangValidator 16.6.0,
  nvdisasm (CUDA), dotnet 10.0.113.
- **Biblioteca** (`~/.local/share/nx2linux/juegos`), ejecutables ya construidos:

  | Título | Plataforma | Ejecutable |
  |---|---|---|
  | TotK | Switch 1 | sí |
  | Super Smash Bros. Ultimate | Switch 1 | no |
  | Ocarina of Time | Switch 2 | sí |
  | Switch Sports Resort | Switch 2 | sí |
  | Mario Tennis Fever | Switch 2 | sí |

- **Pruebas:** `make test` (programas invitados comparados con su referencia, libnx, IPC, kernel, NVN2, SM86,
  ASTC, deswizzle en GPU, generación de cuadros, app). Cubren componentes, no juegos.

### Bloqueo: validación con juegos (fases 1 y 7)

Las copias de los tres títulos de Switch 2 vienen de `~/Downloads`. Según la regla del propio usuario
(memoria «Solo dumps propios», 2026-11-05), tampoco son propias las de TotK y SSBU. Por eso no se ejecutó, depuró
ni inspeccionó ningún juego de la biblioteca, ni sus logs ni sus coredumps. Las correcciones de abajo son
generales y se prueban con programas invitados sintéticos. **Ningún título se declara mejorado:** hace falta
un dump propio para comprobar que pasa el punto donde fallaba.

### Fase 1: qué significa cada código de salida

| Código | Quién lo produce | Línea en el log |
|---|---|---|
| 0 | `nnMain` volvió, `svcExitProcess`, o la ventana se cerró (`nxdisplay.c`, `nxsvc_am.c`) | — |
| 1 | `svcBreak` que no es solo aviso (`nxkern.c`) | `[nxrt] svcBreak(...)` |
| 1 | `fatal:u` (`nxsvc_otros.c`) | `[nxrt] el juego lanzó un error fatal` |
| 1 | SVC no implementada (`nxkern.c`) | `[RED] svc 0x.. no implementado` |
| 1 | Función importada sin implementar (`nxrt.c`) | `[RED] se llamó a ...` |
| 1 | Instrucción sin traducir (`nxrt.c`) | `[RED] instrucción ...` |
| 1 | Función NVN sin implementar (`nxnvn.c`) | — |
| 1 | Reserva o mapeo fallido (`nxkern.c`, `nxrt.c`) | — |
| 3 | `nx_bad_jump` (`nxrt.c`): salto indirecto a una dirección no recompilada; se anota en `NX_PISTAS` | `[RED] salto indirecto a 0x...` |
| 4 | No se pudo crear la ventana (SDL) o el contexto gráfico (EGL/Zink) (`nxdisplay.c`, `nxgl.c`) | — |
| −11 / 139 | SIGSEGV: subprocess da −11 y una terminal 128 + 11; `on_crash` informa el primer fallo | `[nxrt] violación de segmento` |

El otro origen del 3, `_exit(3)` cuando faltaba `nn::init::Start` en `nxmain.c`, ya se reemplazó en la sesión
anterior por el arranque símbolo por símbolo (ver `SWITCH2_PROGRESS.md`).

#### Causa general confirmada: un svcBreak que solo avisa cerraba el proceso (código 1)

- **Evidencia del comportamiento correcto:**
  - Mesosphere (`kern_svc_exception.cpp`, `Break`): si `break_reason & BreakReason_NotificationOnlyFlag`
    (0x80000000) y no hay depurador, vuelve sin cerrar el proceso. En otro caso, `Exit(-1)`.
  - `BreakReason`: 0 Panic, 1 Assert, 2 User, 3 PreLoadDll, 4 PostLoadDll, 5 PreUnloadDll, 6 PostUnloadDll,
    7 CppException.
  - NXnative (`hle_svc.c`, `case 0x26`) hace lo mismo: `if (regs[0] & 0x80000000) return 0;`, sin cambiar
    registros. En el caso fatal sale con 42.
- **NXrecomp antes:** `_exit(1)` siempre. `svcBreak(0x80000003, …, 0x80)` es un aviso PreLoadDll (antes de
  cargar un módulo), así que cualquier título que lo use se cerraba con código 1.
- **Relación con Mario Tennis Fever:** la secuencia del plan (`[stub] IParentalControlService 1` y luego
  `svcBreak(0x80000003, ..., 0x80)`) encaja con esta causa. **No está verificado:** no se ejecutó esa copia.
  El servicio parental no causaba el cierre (ver abajo).
- **Cambio** (`runtime/nxkern.c`, `case 0x26`):
  - Un aviso escribe una línea (razón, argumentos, hilo, lr, sp, fp) y vuelve sin tocar registros, como mesosphere
    y NXnative (`Break` no devuelve `Result`).
  - Un Break fatal escribe la razón con su nombre, el hilo, lr, sp, fp, el resultado de `diagAbortWithResult` y
    la cadena de marcos de la pila del invitado, y termina con 1.
  - No hay PC: el runtime solo lo tiene con `--traza`. El LR del SVC es la dirección siguiente al envoltorio
    `svc #0x26`.
  - Módulo y función de LR: pendiente (NXnative usa `module_of(lr)`).

#### Causa general confirmada: el diagnóstico de svcBreak podía fallar él mismo (código 139)

- **Antes:** con `size == 4`, se hacía `*(uint32_t *)x1` sin validar. Un búfer no mapeado provocaba SIGSEGV
  dentro del manejo del Break y tapaba la causa original. NXnative tiene el mismo patrón sin validar.
- **Cambio:** se lee con `nx_leer_seguro`, que es `leer_seguro` de `nxrt.c` (process_vm_readv) exportado; si
  no se puede leer, se informa «resultado ilegible». También se exportó `nx_pila_invitado`.
- **Comprobación de que la prueba distingue el código viejo:** se compiló con el `case 0x26` anterior en una
  copia temporal.
  - `build/romper` terminó con código 1 en el primer aviso.
  - `build/romper_ilegible` terminó con **139** (`violación de segmento en la dirección 0x10`).
  - Con el código nuevo dan 0 (y la salida esperada) y 1 (sin segundo fallo).

#### IParentalControlService, comando 1

- **Evidencia:** el comando 1 es `Initialize()` (4.0.0+), sin entradas ni salidas.
  - Skyline: devuelve éxito.
  - Ryujinx (Hyjinx): devuelve éxito para una aplicación con título; `PermissionDenied` sin los permisos
    0x8001.
  - NXnative no abre el servicio: reemplaza `nn::pctl::Initialize` por HLE y no hace nada.
- **NXrecomp antes:** el stub de tabla ya respondía OK sin datos, y avisaba `[stub] IParentalControlService 1`.
  La respuesta era correcta; el aviso hacía creer que ahí estaba el fallo.
- **Cambio** (`runtime/nxsvc_otros.c`): `Initialize` es explícito, devuelve OK y ya no avisa. **No corrige un
  fallo:** fija el comportamiento y quita una pista falsa.
- **Prueba:** `guest/servicios.c` abre `pctl`, `CreateService` (con pid) e `Initialize`; la salida esperada
  está en `guest/esperado/servicios.txt` (0x0).

#### Códigos de salida en NX2Linux

- `app/nx2linux/motor.py`: `SALIDAS` y `significado_salida(rc)` traducen el código a texto y distinguen señales
  (−n de subprocess, 128+n de una terminal).
- `app/nx2linux/ventana.py`: el aviso de cierre muestra el significado y agrega
  `[nx2linux] el juego terminó con código N: ...` al final de `ultima_partida.txt`.
- `tests/salidas_test.py`: busca cada `exit(N)` / `_exit(N)` de `runtime/*.c` y falla si `SALIDAS` no lo
  explica. Mutación: cambiar la clave 4 hace fallar la prueba con `nxdisplay.c:208`.

### Fase 2: matriz NXrecomp ↔ NXnative (parcial)

La evidencia de NXnative sale de su código y documentación @ `1ee0252`. «Sin revisar» quiere decir que esta
sesión no lo comparó; no implica que sean iguales.

| Componente | NXrecomp | NXnative (evidencia) | Diferencia propia de Linux | Riesgo | Cambio propuesto | Prueba |
|---|---|---|---|---|---|---|
| svcBreak con aviso | Corregido hoy: vuelve | Vuelve (`hle_svc.c`) | ninguna | — | hecho | `romper` |
| svcBreak fatal | Código 1, diagnóstico seguro | `_exit(42)`, lectura sin validar, `module_of(lr)` y backtrace | `process_vm_readv` | bajo | hecho: módulo+offset y símbolo de LR y de cada marco | `svc_break_test.py`, `describir_test` |
| TLS +0x110 (dueño de mutex, SDK 22) | id de hilo (sesión anterior) | id de hilo (`threads.md`) | — | — | hecho | prueba kernel |
| GetInfo 24 (FreeThreadCount) | Corregido (2.ª parte): límite − vivos; antes un 256 fijo | límite de hilos − vivos; `pm` da 96 a una aplicación (`threads.md`) | — | **alto** para Unity: no crea hilos | hecho | `hilos` |
| Hooks TLS de nnmusl | Derivados de la imagen (sesión anterior) | `nvn_slots_got.py` / perfil por juego | — | medio | hecho | `thread_hooks_test.py` |
| Pila del invitado durante una SVC | Comprobado: no se escribe (el host corre en la pila del pthread) | el kernel no escribe debajo de sp (`threads.md`, «SVCs leave the stack below sp untouched») | NXrecomp corre la SVC en la pila host del hilo | — | nada | `hilos` (patrón debajo de sp) |
| Planificación (traspaso al despertar en el mismo núcleo) | `core_give` / `core_take` por núcleo | traspasos documentados (`threads.md`) | pthreads | medio | sin revisar | — |
| pctl | `Initialize` explícito | HLE de `nn::pctl::*` | — | bajo | hecho | `servicios` |
| Servicios desconocidos | La tabla responde OK con ceros y avisa una vez; `NX_SERVICIOS_ESTRICTOS=1` responde `UnknownCommandId` (0x1ba0a) | HLE por símbolo; lo demás falla con aviso | — | **medio**: un OK genérico puede ocultar fallos (regla 7) | por omisión no cambia (sin juegos para probarlo); con un dump propio, comparar las dos formas | `servicios_estrictos_test.py` |
| SM86 → SPIR-V | Ampere de nxnative en el traductor (por omisión) y bajada propia opcional a Maxwell | decodificador Ampere propio (MIT) | Vulkan en vez de Metal | — | ver `SWITCH2_PROGRESS.md` | `sm86_*` |
| Task/mesh | `AmpereLowering.cs` / `MeshSpirv.cs` de NX2navi | `test_dmsh_meshstage` | — | **licencia** | decidir: permiso del autor o implementación propia | — |
| Memoria (alias, heap, regiones) | sin revisar en esta sesión | 64 GB de alias en Mac (`memory.md`) | — | — | — | — |
| Vulkan (colas, barreras, presentación) | sin revisar | Metal: no aplica tal cual | — | — | — | — |

### Pruebas de esta sesión

| Comando | Resultado | Qué cubre |
|---|---|---|
| `./build/romper` | código 0; salida = `guest/esperado/romper.txt` | avisos PreLoadDll/PostLoadDll de svcBreak |
| `python3 tests/svc_break_test.py build/romper_abort build/romper_ilegible` | OK | Break fatal: código 1, razón, hilo, lr/sp, resultado; búfer ilegible sin 139 |
| Las mismas con el `case 0x26` viejo | `romper` → 1; `romper_ilegible` → 139 | la prueba distingue el fallo |
| `./build/servicios` vs `guest/esperado/servicios.txt` | iguales, sin `[stub]` | pctl `CreateService` + `Initialize` |
| `python3 tests/salidas_test.py` (y su mutación) | OK (mutación: MAL) | códigos de salida del runtime ↔ NX2Linux |
| `make -k test` (`build/tmp/make-test8.log`) | ver la sección siguiente | suite completa |

### Resultado de la suite

`(TMPDIR=$PWD/build/tmp make -k test; echo "MAKE_EXIT=$?") > build/tmp/make-test8.log 2>&1`: la última línea es
**`MAKE_EXIT=0`**, con 82 OK, 0 MAL y 0 trazas. Incluye `romper`, `servicios`, `svc_break_test` y `salidas_test`, que
son nuevos o se ampliaron; el resto son las regresiones de Switch 1 (hola, neon, vm, multi, hilos, libnx, pantalla) y
de componentes. Un `make test` verde no demuestra que un juego funcione.

### Segunda parte de la sesión: los cuatro pendientes que no necesitan juegos

1. **GetInfo 24 (FreeThreadCount)** (`runtime/nxkern.c`):
   - **Evidencia:** mesosphere `kern_svc_info.cpp`: límite de `ThreadCountMax` menos su valor actual; un subtipo
     distinto de 0 da `InvalidCombination`.
   - **Antes:** `GetInfo 24` daba un 256 fijo, `GetResourceLimitCurrentValue(hilos)` un 32 fijo, y un subtipo
     distinto de 0 se aceptaba.
   - **Ahora:**
     - `LIMITE_HILOS` (256, el límite que el runtime ya informaba) menos `hilos_vivos()` (creados y no
       terminados); el valor actual también es `hilos_vivos()`.
     - Diferencia con Horizon: allí la reserva se libera al destruir el KThread (terminado y sin handles); aquí,
       al terminar.
     - pm le da 96 hilos a una aplicación (256 con el aumento): se mantuvo 256 para no cambiar lo que los juegos
       ya veían.
   - **De paso:** `R_INVALID_CMB` valía `0xE001` (112, InvalidPriority) con el comentario «InvalidCombination».
     Ahora es `0xE801` (116, `svc_results.hpp`). Antes no se usaba en ningún lado.
   - **Prueba** (`guest/hilos.c`): con un hilo vivo, los libres bajan 1; al terminar vuelven; el subtipo 1 da
     0xe801.
2. **La pila del invitado durante una SVC** (comprobado; no hubo que cambiar código):
   - El `sp` del invitado es un registro virtual (`c->sp`, región `NX_STACK_BASE`). El código del host, incluido
     `nx_svc`, corre en la pila del pthread (16/64 MiB que reserva glibc aparte). NXnative tuvo que mover su
     compuerta de SVC porque escribía ahí (`threads.md`); NXrecomp no tiene ese problema.
   - **Prueba** (`guest/hilos.c`): 512 bytes debajo de sp con un patrón, SleepThread(0), GetSystemTick, GetInfo y
     SleepThread(1 µs) sin llamadas de por medio, y el patrón intacto.
   - **Mutación:** una escritura en `c->sp - 64` dentro de la SVC 0x0B hace que la prueba diga «no».
3. **Módulo y símbolo de una dirección** (`runtime/nx_describir.h`, `nx_describir_dir` en `nxrt.c`):
   - Con `nx_modules` y `nx_symbols` (ordenado: búsqueda binaria) da «main+0x120 (nnMain+0x20)». Nunca toma un
     símbolo de otro módulo.
   - Se usa en la línea de `svcBreak` (LR) y en cada marco de `[guest stack]`.
   - **Prueba:** `tests/describir_test.c`, con tablas propias (dentro, al borde, antes del primer símbolo, fuera de
     los módulos), y `svc_break_test.py` (`romper_abort+0x…`).
4. **Comandos desconocidos de la tabla de servicios** (`runtime/nxsvc_otros.c`):
   - Con `NX_SERVICIOS_ESTRICTOS=1` responden `sf::cmif::ResultUnknownCommandId` (módulo 10, 221 = 0x1ba0a), lo
     que devuelve Horizon (Atmosphère `sf_results.hpp`, `sf_cmif_service_dispatch.cpp`).
   - Por omisión siguen respondiendo éxito con ceros y avisando: cambiarlo sin poder probar juegos podría romper
     títulos que hoy avanzan. El modo sirve para ver, con un dump propio, si un juego dependía de esa respuesta.
   - **Prueba:** `guest/servicios.c` pide el comando 0x7777 a `IParentalControlService` (0x0 por omisión) y
     `tests/servicios_estrictos_test.py` comprueba 0x1ba0a con el modo estricto.

Aviso de compilación ajeno a esta sesión: `nxkern.c:346`, `%u` con un `uint64_t` en una traza de TLS de otra sesión;
no se tocó.

### Pendientes concretos

1. Con un dump propio: confirmar que un título que se cerraba con `svcBreak(0x80000003)` pasa de ese punto.
   Después del aviso PreLoadDll viene la carga real del módulo (`ldr:ro` / `nn::ro`), que puede fallar por otra
   razón.
2. Con un dump propio: correr con `NX_SERVICIOS_ESTRICTOS=1` y decidir servicio por servicio, con evidencia, qué
   comandos implementar en vez de la respuesta genérica.
3. Liberar la reserva de hilos como Horizon (al destruir el KThread: terminado y sin handles) si algún título lo
   necesita.
4. Task/mesh: resolver la licencia de `AmpereLowering.cs` / `MeshSpirv.cs`.
5. Operaciones de medio float en la bajada SM86 propia (las más frecuentes sin regla en el censo).

### Resultado de la suite, segunda parte

Comando: `(TMPDIR=$PWD/build/tmp make -k test; echo "MAKE_EXIT=$?") > build/tmp/make-test9.log 2>&1`.
- **Resultado:** `MAKE_EXIT=2`, con 83 OK, **2 MAL** y 0 trazas. Pasaron `hilos`, `servicios`, `describir_test`,
  `servicios_estrictos_test`, `svc_break_test` y `salidas_test`.
- **Los dos MAL** (`deswizzle_gpu_test` en el caso de Switch 2 y `deko_astc`): `vkCreateDevice` devolvió −3
  (`VK_ERROR_OUT_OF_DEVICE_MEMORY`). La GPU tenía 7,3 de 8 GB ocupados, 6,3 GB de ellos por un proceso
  `build/hookshot-v210-output/hookshot` ajeno a esta sesión, que no se cerró.
- Esas dos pruebas pasaron en `make-test8` y no dependen de los archivos cambiados aquí. Falta repetirlas con la GPU
  libre.

## Sesión 2026-11-12 (Claude): Mario Tennis Fever y `ldr:ro` comando 0

El usuario autorizó revisar su copia local de Mario Tennis Fever (Switch 2, `0400d4201c6ea000`). Solo se leyeron el
log `ultima_partida.txt` (02:04), el ExeFS, la RomFS (sin modificar) y el C ya traducido. El juego no se ejecutó, no
se escribió en el dump ni en partidas guardadas.

### Línea causal (comprobada)

1. El `main` del ExeFS no es el juego: es un cargador («nxboot», `C:\Subverted\nxe\nxapp\nxboot\MASTER\nxboot.nss`).
   Su `.data` (0xc99a34 bytes, guardado sin comprimir en el NSO) es casi entero un bloque de entropía 8,0 sin marca
   zstd, LZ4 ni `NRO0`: el código del juego viaja empaquetado ahí.
2. `nnMain` (C traducido, `main+0x630..0xcc0`, importaciones resueltas por la GOT): `nn::fs::MountRom`, arma un
   nombre carácter a carácter, `OpenFile`/`GetFileSize`/`ReadFile` en un búfer alineado a 0x1000 y lo pasa a
   `nn::ro::RegisterModuleInfo` (el archivo es un NRR). La RomFS solo tiene un NRR: `/.nrr/nrr.nrr`, 0x1000 bytes,
   formato de Switch 2 (ProgramId `0400d4201c6ea000` en 0x4b0, un hash en 0x4d0:
   `dd35eb9e…b894ead8`). Después crea seis hilos (`main+0xdd8 … main+0x1d64`, código propio sin llamadas a fs) que,
   con una barrera, arman el NRO en memoria; luego `nn::ro::GetBufferSize`, reserva el bss y
   `nn::ro::LoadModule(&módulo, imagen, bss, tamaño_bss, 1)` (`main+0xcbc`).
3. `LoadModule` del SDK (`sdk+0x156680`) comprueba `NRO0` en imagen+0x10, avisa con `svcBreak(PreLoadDll)` (x1 =
   imagen = `0x243e8e9000`, memoria del heap) y llama `IRoInterface` vtable+0x20, es decir **`ldr:ro` comando 0,
   MapManualLoadModuleMemory**, con (pid de relleno 0, dirección del NRO, `tamaño` de la cabecera +0x18, búfer de
   bss, tamaño del bss). `RegisterModuleInfo` llega como comando 2 (vtable+0x30, functor `sdk+0x1587b8`) con
   (pid, dirección del NRR, tamaño).
4. `nx_ldr_ro` respondía `NX_R_UNKNOWN_CMD` = `0x25a0b` (2011-0301) al comando 0. Es exactamente el resultado que
   `LoadModule+0xab4` pasa a `nn::diag::detail::Abort`: `svcBreak(Panic)` y código 1.

### Por qué no se implementa el mapeo

- En Horizon, ro mapea los bytes del NRO como código en otra dirección y el SDK los reubica y ejecuta. NXrecomp
  traduce el código antes de ejecutar: un NRO que solo existe en memoria no tiene traducción, y cualquier salto a él
  terminaría en `nx_bad_jump`. Devolver una dirección sería fingir un módulo.
- Aunque el NRO estuviera traducido, el `Bind` del SDK busca los símbolos de `main` y `sdk` en
  `g_pAutoLoadList`, que NXrecomp no publica (`nx_rtld_publicar_ro`: sin `ModuleObject` de rtld).
- **NXnative** (`~/src/nxnative` @ `5474c6f`, MIT; `dm/host/hle_ro.c`, `dm/tools/nro_collect.py`,
  `docs/reference/services.md` «Loading NROs with `ro::LoadModule`») resuelve los NRO fuera de línea: los busca en la
  RomFS por los SHA-256 que listan los NRR (archivos sueltos, archivos de un índice o tramas zstd), los reescribe
  como cualquier módulo, los mapea al arrancar y sustituye `nn::ro::LoadModule` entero (busca el módulo por el
  SHA-256 de la imagen, reubica, llama `DT_INIT`, rellena `nn::ro::Module`). Con este juego ese recolector no
  encontraría nada: el NRO no es un archivo, lo arma nxboot. Reimplementar fuera de línea el desempaquetado propio
  del cargador no se intentó.
- ABI de `ldr:ro` tomada de Switchbrew («RO services») y confirmada en el C traducido del SDK de este juego.

### Cambio

- `runtime/nxsvc_ldr.c`: el comando 2 lee el NRR (formatos de Switch 1, ProgramId en 0x330, y de Switch 2, en
  0x4b0; se elige el que cuadra con el tamaño pedido) y guarda sus hashes; sigue respondiendo 0. El comando 0
  registra sus argumentos, la cabecera del NRO (segmentos, bss, build id), su SHA-256 y si figura en un NRR
  registrado, y **sigue respondiendo `0x25a0b`** (sin mapear ni escribir en la memoria del invitado). Con
  `NX_VOLCAR_NRO=<carpeta>` guarda una copia `<sha256>.nro` (escritura atómica: temporal y `rename`). Las lecturas
  van por `nx_leer_seguro`. SHA-256 propio (FIPS 180-4).
- `runtime/nxsvc.h`: declaraciones de `nx_ro_registrar_nrr`, `nx_ro_describir_nro`, `nx_sha256` y
  `nx_leer_seguro`.
- `tests/ldr_ro_test.c`: vectores FIPS de SHA-256, NRR sintéticos de Switch 1 y 2, NRR con tamaño o marca
  inválidos, NRO que figura y que no, NRO ilegible, el comando 0 por IPC sin escribir en la memoria del NRO y la
  copia con `NX_VOLCAR_NRO` (contenido exacto, sin temporales).

### Pruebas

- `make test-startup`: todas PASS, entre ellas `Static ldr:ro module registration, NRR/NRO identification and
  unsupported dynamic mapping: PASS`.
- Mutaciones (cada una hace fallar `ldr_ro_test`): desplazamiento del formato de Switch 2 `0x4b0 → 0x4a0`, una
  constante inicial de SHA-256, y «todo NRO figura en el NRR».
- `nx_ro_registrar_nrr` sobre los bytes reales de `/.nrr/nrr.nrr` (programa aparte en `/tmp`, solo lectura):
  `formato Switch 2: programa 0400d4201c6ea000, 1 hash de NRO`.
- `build/servicios` y `build/hilos` recompilados con el runtime nuevo: salida igual a `guest/esperado/`.
- `clang -Wall -Wextra -fsyntax-only runtime/nxsvc_ldr.c`: sin avisos.

### Siguiente cambio comprobable

1. **Con permiso para ejecutar el juego una vez**: `NX_VOLCAR_NRO=<carpeta fuera del dump>`. Resultado esperado:
   `[ro] NRR registrado … 1 hash`, `[ro] MapManualLoadModuleMemory: nro=0x243e8e9000 …`, el NRO0 con sus
   segmentos y `sha256 dd35eb9e…b894ead8: figura en un NRR registrado`, y la copia del módulo. Si el hash no
   coincide, la imagen se tomó antes de terminar el desempaquetado o el NRR no es el que se leyó.
2. Traducir ese NRO como un módulo más en una dirección fija tras `sdk` (`recomp/nso.py` ya lee NRO), enlazado sin
   ejecutar su init al arrancar.
3. Sustituir por símbolo `nn::ro::LoadModule` (ambas formas, con y sin el bool) y `GetBufferSize` como NXnative:
   buscar el módulo por SHA-256 de la imagen, copiar data, poner a cero el bss, reubicar contra los símbolos de
   `main`/`sdk`, llamar `DT_INIT` y rellenar `nn::ro::Module` (+0 módulo, +8 estado 1, +0x10 imagen, +0x18 búfer).
   Prueba: un NRO sintético traducido, cargado por `nn::ro::LoadModule` desde un programa invitado.

## Sesión 2026-11-12, segunda parte (Claude): módulos de `nn::ro` armados en memoria

Con autorización para ejecutar el juego. Todas las salidas fueron a `/tmp/nx2linux-mtf-*` y `build/mtf-ro/`. No se
tocaron la RomFS ni el ExeFS. Efecto colateral en `guardado`: al montar la partida (`fsp-srv 200`), una ejecución
creó los directorios vacíos `guardado/cuenta/6e787265636f6d700123456789abcdef` (02:40:01). No se escribió ningún
archivo y no se borraron. El ejecutable `juego` del juego se volvió a enlazar una vez (paso «Actualizar runtime»,
02:17) para tener `NX_VOLCAR_NRO`.

### Paso 1: el NRO real

- Ejecución: `motor.entorno_juego(j)` + `NX_VOLCAR_NRO=/tmp/nx2linux-mtf-nro-20261112`, `cwd` en la carpeta del
  juego y sin argumentos, igual que `motor.jugar()`. Límite de 60 s, cerró en 0,28 s con el fallo esperado.
- `[ro] MapManualLoadModuleMemory: nro=0x243e8e9000 tam=0x1717000 bss=0x243bb89000 tam_bss=0x2d60000`. Cabecera:
  text 0x0+0x1272000, ro 0x1272000+0x3a2000, data 0x1614000+0x103000, bss 0x2d60000, build id `74f24734…`.
- `sha256sum` del volcado: `dd35eb9e…b894ead8`. Es el único hash de `/.nrr/nrr.nrr`, leído aparte de la RomFS.
  El archivo mide 0x1717000 bytes, lo mismo que el campo de tamaño de su cabecera, y empieza por `NRO0`.

### Paso 2: qué es ese NRO (análisis con `recomp/program.py`, sin ejecutar)

- **No es estático:** tiene MOD0 y su dinámica. Exporta un solo símbolo, `_Z6Abort_v` (`+0x1186b90`), que es la
  entrada real del juego: el `nnMain` del cargador vuelve a `nn::init::Start` y este entra ahí. Importa 1205
  símbolos; todos están en `main`/`sdk` salvo 14 débiles (`glslc*`, `grpc` TLS, `ZSTD_trace`).
- **Reubicaciones:** RELATIVE 75 253, ABS64 3745, JUMP_SLOT 1124, GLOB_DAT 59 y TLSDESC 10 (locales).
- **Inicialización:** `DT_INIT=0x1000` llama `__nnmusl_init_dso` (registra el TLS del módulo),
  `nn::ro::ProtectRelro` y los 197 constructores. `DT_FINI=0x1180`.
- **`ModuleObject`:** el `RoModule` del NRO vive al principio de su bss (MOD0). El `LoadModule` del SDK reubica él
  mismo: RELR, RELA y TLSDESC en su código inline, `LoadModule+0x5f0..0x8f0`. Para cada importación llama
  `*g_pLookupGlobalAutoFunctionPointer(nombre)` y espera una dirección absoluta o 0. Si no la obtiene, prueba
  `LookupGlobalManual` y luego la regla de los símbolos débiles. Al final recorre `*g_pAutoLoadList` y
  `*g_pManualLoadList` para volver a enlazar los módulos anteriores. NXrecomp dejaba ambos punteros en 0.
- **NXnative** (MIT, solo técnica y ABI): busca los NRO fuera de línea por el SHA-256 del NRR y sustituye
  `LoadModule` entero. Aquí no hace falta sustituirlo: el SDK sabe reubicar si recibe código traducido en una
  dirección fija y una función de búsqueda.

### Paso 3: el cambio (general; sin Title ID, direcciones ni hashes fijos)

- **`recomp/program.py`:**
  - `modulos_ro_de(carpeta)` toma `<sha256>.nro` (nombre = SHA-256 del contenido, NRO válido). Lo demás se ignora
    con aviso.
  - `Program(..., modulos_ro)` los pone detrás de los módulos del arranque y los marca `dinamico`. Su init no corre
    al arrancar, pero su código se traduce desde el init, las exportaciones y `.eh_frame_hdr`.
  - `globales`: los símbolos globales de los módulos del arranque, lo que ve la búsqueda de rtld.
- **`recomp/nxrecomp.py --modulos-ro <carpeta>`:** emite `nx_modulos_ro[]` (índice + SHA-256) y
  `nx_simbolos_globales[]`, en orden de `strcmp` y solo si hay módulos. La imagen del módulo son los bytes
  originales.
- **`runtime/nxsvc_ldr.c`:**
  - El comando 0 calcula el SHA-256 del NRO que arma el juego. Si coincide con un módulo traducido (y con su tamaño
    y su bss), copia los bytes a su base fija, pone el bss en cero y devuelve la base. Si no, identifica y vuelca
    como antes, y rechaza con `0x25a0b`.
  - Rechaza una segunda carga sin descargar (Horizon la pondría en otra dirección, sin código traducido). El
    comando 1 libera el módulo.
  - `NX_VOLCAR_NRO` crea la carpeta si no existe.
- **`runtime/nxmain.c`:** si hay módulos traducidos, los registra y publica la lista del arranque (vacía y
  circular) y la búsqueda global (`nx_ro_buscar_global`, `bsearch` sobre `nx_simbolos_globales`, servida por
  `nx_guest_host_call`). Sin módulos no se publica nada nuevo.
- **App:** `entorno_juego` pone `NX_VOLCAR_NRO=<juego>/nro`; `_recompilar` pasa `--modulos-ro <juego>/nro` y
  guarda `modulos_ro_usados`; la ventana pide recompilar si `modulos_ro_nuevos(j) > 0`, como con las pistas.
- Diagnóstico: `trace_guest_stack` (`nxrt.c`) también sigue pilas fuera de la región de pilas (hilos con la pila
  en el heap). Solo lee, con `leer_seguro`.

### Resultado con el juego (recompilado en `build/mtf-ro`: 4 min 11 s de traducción y 9 min 10 s de clang)

`ldr:ro` entrega `ro_dd35eb9ebc3b0539` en `0x9d80000` con código traducido. El SDK reubica y enlaza (27 944
símbolos globales) y corre `DT_INIT` y los constructores. El juego entra por `_Z6Abort_v`, crea sus hilos, inicia
audio, HID y Vulkan, y monta la RomFS y la partida. Los siguientes cierres, uno por uno:

| Cierre | Causa | Cambio |
|---|---|---|
| `hid` 1004 | `nn::hid::InitializeTouchScreen()` → `(1920, 1080)`, sin salida | aceptado (`nxsvc_hid.c`, prueba) |
| `hid` 214 | `nn::hid::detail::FlushEnqueuedVibrationValues`, el lote de `SendVibrationValue` | aceptado sin vibrar (prueba) |
| `friend:u` | nombre de Switch 2 de `friends:u` (mismas tres interfaces en `nn::friends::detail::ipc`) | alias en la tabla |
| `nvnQueueWaitSync` | sin implementar | todas las colas van al mismo backend en orden: no hay que insertar nada; una sync sin cercar se anota |
| **`pl:u` 2010** | `nn::pl::GetBuiltInFontData(Ounce)`, usada también por `GetSharedFontLoadState` | **pendiente**: ver abajo |

**Bloqueo actual (`pl:u` 2010):** el pedido llega con 12 bytes de entrada (tipo 0) y sin búferes. Probé dos
disposiciones de salida: `u64`, `u32` y `bool` en +12, y luego `bool` en +16. Con las dos, el juego volvió a
preguntar en bucle (192 veces en 20 s con `NX_TRAZA_IPC`) y no pidió mapear la memoria de fuentes: el SDK lee
«no cargada». Sin el formato verificado, el comando se dejó sin implementar, con el cierre claro de antes.
**Siguiente paso comprobable:** encontrar el proxy de `IPlatformServiceManager` (vtable +0x60 = 2010, +0x58 = el
pedido de la memoria compartida de fuentes) en el SDK traducido y leer en qué desplazamientos copia la respuesta.
Luego implementar 2010 y ese segundo comando con la memoria de `cargar_fuentes`. Se verifica cuando
`NX_TRAZA_IPC` muestra un solo 2010 por tipo seguido del comando de mapeo.

### Pruebas

- `tests/ldr_ro_test.c`: carpeta de volcado nueva; módulo traducido (copia exacta, bss en cero, base como
  respuesta); otro SHA-256 o un bss menor, rechazados sin tocar la base; segunda carga rechazada; `Unmap` libera;
  publicación de la lista y de la búsqueda. Mutaciones (seis, todas detectadas): sin comparar el SHA-256, sin
  limpiar el bss, sin control de carga doble, sin control del bss, `Unmap` sin efecto y sin publicar la búsqueda.
- `tests/modulos_ro_test.py` (en `make test`): NRO sintéticos byte a byte; `modulos_ro_de` ignora nombres que no
  son su SHA-256 y archivos que no son NRO; dirección fija; sin init al arrancar; init y exportaciones
  traducidos; `globales` sin los dinámicos; `nxrecomp.py` de punta a punta con y sin `--modulos-ro` (tablas,
  orden de `strcmp`, imagen original).
- `tests/app_entradas_test.py`: `NX_VOLCAR_NRO` y aviso de recompilación por NRO nuevo.
- `tests/hid_startup_test.c`: 1004 y 214.
- `nvnQueueWaitSync` no tiene prueba unitaria: no hay arnés para la API NVN. Se comprobó solo con el juego.
- Suite completa: `(TMPDIR=$PWD/build/tmp make -k test; echo "MAKE_EXIT=$?")` → `MAKE_EXIT=0`, 93 `OK` y 10 `PASS`,
  sin `MAL`, en 2 min 28 s. Una primera pasada falló en `tests/program_boot_test.py`: sus módulos falsos
  (`SimpleNamespace`) no tienen `dinamico`. `Program.boot()` ahora usa `getattr(m, "dinamico", False)`.

## Sesión 2026-11-12, tercera parte (Claude): `pl:u` 2000/2010 y el tamaño de grupo de cómputo NVN2

Todas las ejecuciones usaron `/tmp/nx2linux-mtf-run/lanzar4.py`: el entorno de `motor.entorno_juego(j)`, `cwd` en la
carpeta del juego, y `NX_GUARDADO`, `NX_SDMC`, `NX_VOLCAR_NRO`, `NX_PISTAS` y `TOTK_SHADER_CACHE` en un directorio
nuevo bajo `/tmp/nx2linux-mtf-r3/`. Antes de dejar seguir al juego se lee su `/proc/<pid>/environ`; si apunta fuera
del temporal, se mata. La carpeta original, `guardado` incluido, quedó igual: el listado con fechas antes y después
no cambió.

### Formato de `pl:u` 2010 y 2000, sacado del SDK y no deducido

- **Proxy encontrado con GDB:** parada en el manejador `pl` del runtime cuando `cmd == 2010`. La pila del
  anfitrión da `f_92b264c` (`sdk+0x52264c`), llamado desde `GetBuiltInFontData` y `GetSharedFontLoadState`. El
  método vecino de `IPlatformServiceManager` (vtable +0x58) es `f_92b2114` → 2000 → `f_92b251c`.
- **2010** (CMIF): la entrada es `u8 tipo`, `u8 bandera`. La respuesta es `+0 u8 cargada`, `+4 u32` (tipo en el
  byte 0, bandera en el bit 8), `+8 u32 desplazamiento`, `+12 u32 tamaño`. Los dos intentos anteriores ponían el
  `bool` en +12 y en +16: por eso el SDK leía «no cargada».
- **2000:** sin entrada. La respuesta es un `u32` con el tamaño de la memoria compartida y un handle copiado. El
  SDK la mapea una vez y luego suma el desplazamiento de cada fuente.
- **Formato de la fuente:** comprobado bajo GDB, con paradas en `ScalableFontEngine::LoadFont` y en
  `ScalableFontEngineHelper::Decode`. El juego pasa la dirección de la fuente directamente a `LoadFont`, sin
  `Decode`, que solo usa con sus BFTTF propias.
  - Con la dirección de la cabecera (primera palabra `0x18029a7f`), `LoadFont` fallaba y el caché de glifos
    quedaba vacío: SIGSEGV leyendo 0x30.
  - Con la dirección del TTF (primera palabra `0x100`) todo funciona. Es la convención del `pl:u` de Switch 1 (los
    desplazamientos apuntan detrás de la cabecera BFTTF de 8 bytes) que NXnative documenta en «Shared font address:
    BFTTF header or bare TTF».
  - `Decode` del SDK (`sdk+0x39d380`): si ve la marca, devuelve `ptr+8` sin tocar nada.
- **NXnative** (`5474c6f`, MIT; solo documentación): no menciona `GetBuiltInFontData` ni los comandos 2000/2010. Se
  usó su descripción de BFTTF y de los consumidores de la dirección.

### Cambios

- **`runtime/nx_pl.h`** (nuevo): `nx_pl_fuente_integrada`, la respuesta exacta de 2010. Solo da «cargada» si el
  tipo es 0–5, hay fuente, cabe en la memoria compartida y tiene la cabecera BFTTF delante. Si no, responde
  `cargada = 0` con todo a cero, que el SDK traduce en `GetBuiltInFontData` = false.
- **`runtime/nxsvc_otros.c`:** `pl:u` 2000 (tamaño + handle de la memoria de `cargar_fuentes`) y 2010, con la
  traza `NX_TRAZA_PL=1` (bytes de entrada y de salida).
- **`runtime/nxsvc_vi.c`:** `nx2:vi2` 106, `QueryBufferMaxResolution(u64 pantalla)` → `{u32 1920, u32 1080}`, la
  misma resolución de las demás consultas de pantalla. El llamador se sacó con GDB:
  `nn::vi::detail::DefaultDisplay::QueryBufferMaxResolution`, proxy TIPC `sdk+0x562270`.
- **`runtime/nvn/nvn2_program.h` + `gfx_shader.c`:** `nvn2_cs_local`. **Error del código existente:**
  `memcpy(l, a->local, sizeof l)` copiaba el `uint16_t local[3]` de las respuestas en un `uint32_t[3]`. Un shader
  NVN2 de 16×16×1 llegaba al traductor como `LocalSize 1048592 1 1024` (o `… 1 0`); `spirv-val` lo rechaza y la GPU
  se perdía en su despacho (`VK_ERROR_DEVICE_LOST` en `cs c27c3fb7…`, envío 19). Solo afecta a cómputo de Switch 2:
  en Maxwell las respuestas van a cero y se lee el control en +0x748.

### Pruebas

- `tests/pl_fuentes_test.c` (nueva, en `make test-startup`): bytes exactos para los tipos 0–5 y las dos banderas;
  desplazamiento y tamaño del TTF; el camino del juego (base + desplazamiento = TTF, con la cabecera delante); tipo
  4 sin fuente, tipo 6, entrada corta, cabecera sin marca, fuente que no cabe y desplazamiento menor que la
  cabecera, todos «no cargada». Seis mutaciones, todas detectadas.
- `tests/vi2_session_test.c`: 106 con 8 bytes → 1920×1080; con 4 bytes → `0xE401`.
- `tests/nvn2_program_test.c`: `nvn2_cs_local` (16×16×1, 1024×1×1, Maxwell, Ampere sin respuestas, nada). La
  mutación que reproduce la copia de bytes la hace fallar.
- `make -k test` → `MAKE_EXIT=0`, 93 `OK`, 11 `PASS`, 4 min 16 s.

### Resultado con el juego (`build/mtf-ro`, relink de unos 15 s por cambio)

`pl:u` pasa: 2010 responde «cargada» para las fuentes 0 y 5, el SDK pide 2000 una vez y mapea la memoria, y
`LoadFont` recibe el TTF. Pasan `vi2` 106 y los compute de Switch 2 (ya no hay pérdida de GPU). Se crea la
swapchain (767×880) y la ventana del juego recibe el foco.

**Siguiente cierre:** `nx2:gsv` comando 901, llamado desde `nn::codec::video::detail::ipc::Initialize` ←
`nn::codec::video::Initialize` ← `movie::VideoDecoder::Initialize` (`main+0x88328`) ← el juego (`ro+0xcceb54`), es
decir, el decodificador de vídeo de la película de inicio. Antes de ese cierre no hubo ningún cuadro presentado (la
traza `TOTK_TRACE=present` no registró ninguno).

**Pendientes en el checkpoint anterior (la inicialización 901/902 ya se superó; estado actual abajo):**
- Tres SPIR-V de cómputo usan `OpImageRead` sin `StorageImageReadWithoutFormat` (`spirv-val` los rechaza; el driver
  NVIDIA los acepta).
- La `QueueWaitSync` sobre una sync sin cercar que se ve en cada ejecución.

### Investigación posterior: Mario Tennis Fever llega a inicializar gráficos, no presenta cuadros

El 12 de noviembre se reintentó el ejecutable recompilado de Mario Tennis Fever con `NX_GUARDADO`, `NX_SDMC`,
`NX_VOLCAR_NRO` y caché de shaders dentro de un directorio nuevo de `/tmp`; el proceso se verificó en `/proc` antes
de continuar. La partida guardada original no se usó para escritura. La ventana Vulkan se crea (767×880), pero no se
observa ningún cuadro presentado.

El cierre actual es una terminación deliberada del juego (código 1): `svcBreak Panic`, resultado `0x25a0b`
(2011-0301), no un SIGSEGV. El backtrace coloca el fallo en `movie::VideoFrame::GetEndOfStreamState` durante
`movie::VideoDecoder::Configure`. La causa inmediata es que `nx2:gsv` devuelve `UnknownCommand` para el comando 991.

La traza opcional `NX_TRAZA_IPC_DATOS=1` capturó 68 bytes de entrada para GSV 991, sin handles ni descriptores; la
traza de syncpoint 22 capturó cuatro bytes `00000000`, también sin handles ni descriptores. Se añadió a `nxipc.c`
una captura de hasta 64 bytes limitada a GSV 991, syncpoint 22 y los comandos 0/101/115/200 de `nx2:viddec`.
`build/ipc_tipc_test` pasó después del cambio.

El C generado conserva evidencia para mapear el origen del 991: la función SDK `0x906abc0`, símbolo
`nn::codec::InitializeDecoderImagePool`, serializa la solicitud y llama a IPC; el llamador de `main` prepara una
`VideoDecoderImagePreference` y termina abortando al propagarse el resultado de esa inicialización. La referencia
pública de GSV lista `InitializeDecoderImagePool` como comando 911, pero no documenta 991; no se debe asumir que sus
contratos son intercambiables. La implementación local tampoco tiene decodificador VP9 ni administración de pools,
por lo que contestar éxito sin manejar la imagen solo ocultaría el siguiente fallo.

La corrección reutilizable requiere atender el codec en la capa HLE `nn::codec` (estrategia de NXnative), con
decodificación VP9, pools de imágenes, buffers, eventos de disponibilidad y fin de flujo. Mientras ese trabajo no
esté implementado, Mario Tennis Fever no está jugable. El comando 22 de syncpoint permanece sin identificar, pero no
es el resultado que hace abortar esta ejecución.

Un sondeo separado, habilitado solo con `NX_PROBAR_GSV_991=1` y retirado del código al terminar, permitió seguir la
secuencia sin aparentar soporte normal. Después de 991 el SDK solicita `nx2:viddec` comando 200 con un handle y 20
bytes; tras aceptarlo en el sondeo solicita comando 101 (`Configure`, 32 bytes y un descriptor A), luego comando 3
(`GetInputEvent`). El siguiente error conduce a otra llamada GSV 991 y después a `svc 0x80` no implementada; esa
respuesta de prueba termina en una violación de segmento en `0xa0`. Esto demuestra que contestar éxito sin estado,
eventos ni decoder produce un camino inválido y no es una solución.

El comportamiento por defecto sigue devolviendo `UnknownCommand` para 991 y para los comandos no implementados de
`nx2:viddec`. Se conserva únicamente la traza optativa y acotada para reproducir su ABI. El último sondeo no produjo
ningún cuadro y no cuenta como arranque funcional.

### Integración HLE del codec: ABI confirmado en la build local

Se confirmó en `build/mtf-ro/c/programa.c` que esta build contiene la familia de API del SDK 20.5 para VP9; no es
necesario inferirla desde el servicio TIPC. Los símbolos presentes incluyen:

- `CalculateVp9DecoderWorkBuffer`, las dos sobrecargas `InitializeVp9Decoder`, `FinalizeVp9Decoder`.
- `RegisterVp9DecoderBuffer`, `UnregisterVp9DecoderBuffer`, `StartVp9Decoder`, `StopVp9Decoder`,
  `FlushVp9Decoder`.
- `GetVp9DecoderSubmissionReadyEvent`, `SubmitVp9DecoderInputBuffer`, `AcquireVp9DecoderOutputBuffer`,
  `ReleaseVp9DecoderOutputBuffer` y `GetVp9DecoderOutputBufferProperties`.
- La familia de pool: `MakeDecodeImagePreference`, `CalculateDecoderImagePoolBuffer`,
  `InitializeDecoderImagePool`, `FinalizeDecoderImagePool`, `GetDecoderImagePoolNativeImageHandle` y las funciones
  `ReadDecoderOutputImage*`.

El código C generado es la fuente local para los prototipos ARM64: argumentos en `x0`–`x7`, argumentos restantes
en slots de 8 bytes de la pila del invitado y retorno de estructuras grandes mediante `x8`. En particular,
`GetVp9DecoderSubmissionReadyEvent` devuelve el subobjeto en `decoder + 8` en esta build. No debe aplicarse sin
verificación el desplazamiento de evento `+0x100` usado por variantes más nuevas del SDK.

La referencia nxnative `dm/host/hle_codec_video.c` documenta la implementación host de VP9 con libvpx, el orden
de los buffers, el fin de flujo y los eventos de disponibilidad. Su licencia raíz actual es MIT; cualquier código
adaptado debe conservar el aviso de copyright y la licencia. En esta laptop `libvpx` 1.17.0 está instalado. La
integración debe entrar por sustituciones de símbolos `nn::codec`, enlazar libvpx en `tools/compilar.py` y en los
targets locales que necesiten runtime, y añadir pruebas de ABI/codec. La ruta de servicio no debe responder éxito
genérico mientras no gestione de verdad imágenes, handles y eventos.

Estado al 12 nov 2026: auditoría ABI completada y backend VP9 genérico añadido en `runtime/nxcodec.c/.h`.
`make test-codec` pasa con dos frames VP9 consecutivos generados en memoria; valida continuidad de referencias,
timestamp, planos I420 y parámetros inválidos. `tools/compilar.py` incluye el módulo y enlaza `-lvpx`. Esto todavía no es HLE
de la ABI `nn::codec`: faltan sustituciones de Initialize/Submit/Acquire/Release, gestión del pool de imágenes,
eventos y la conexión de los cuadros decodificados al formato/memoria que consume NVN. La aceptación sigue siendo
recompilar en una salida separada y comprobar que la película de Mario Tennis produce imágenes y presenta cuadros;
después hacer regresión de Switch 1 y los otros títulos Switch 2.

### Revalidación aislada de Mario Tennis: GSV 991 superado, falta el decoder HLE

En una recompilación aislada (`build/tmp/mario-gsv991`) se implementó y probó una respuesta NV12 block-linear para
`nx2:gsv` comando 991. El ejecutable llegó a llamar `nx2:gsv 991` con 68 bytes, sin handles, y recibió éxito. Esto
contradice el diagnóstico anterior que decía que 991 seguía siendo el bloqueo; ese párrafo describe la ejecución
anterior a este cambio. La fórmula está respaldada por ejemplos externos de 640×360 y 1920×1080, pero el contrato
completo de 991 aún no está documentado por Nintendo ni confirmado en más de una build.

La ejecución no se volvió jugable. El siguiente paso fue `nx2:viddec` comando 200 con una entrada de 20 bytes y un
handle. El runtime lo rechazó como `UnknownCommand` (`0x25a0b`); el SDK acabó en `svcBreak Panic` dentro de
`movie::VideoFrame::GetEndOfStreamState` / `movie::VideoDecoder::Configure`, código de proceso 1. No hubo SIGSEGV en
esta prueba. El registro acotado está en `/tmp/nx2linux-mtf-r3/gsv991-run.log`.

No se añadió una respuesta genérica a `viddec` 200: un sondeo anterior que aceptaba el comando solo avanzó a la
configuración y lectura de eventos sin estado coherente y acabó en una violación de segmento. La vía reutilizable
sigue siendo la sustitución HLE de la familia `nn::codec` VP9 con su cola de paquetes, buffers, eventos, pool de
imágenes y lectura de cuadros, siguiendo la arquitectura documentada en nxnative. El backend libvpx genérico que ya
existe no implementa esa ABI. Próximo trabajo: mapear el flujo real `InitializeVp9Decoder` → registro de buffers →
submit/acquire/release a funciones host y probar cada transición antes de relanzar Mario Tennis.


### 2026-11-12 — puente genérico de eventos SDK para HLE de vídeo

El siguiente bloqueo de Mario Tennis Fever sigue siendo `nx2:viddec` comando 200, que responde `UnknownCommand`; el runtime aún no sustituye la ruta completa de `nn::codec`, así que el título todavía no está verificado como jugable. NXnative implementa esa ruta HLE y usa un `SystemEventType` del SDK recompilado para crear el evento, conservando el handle de escritura en el HLE.

Cambios locales de preparación:
- `nx_guest_call` invoca una función del SDK recompilado en una copia de `Ctx`, carga hasta ocho argumentos AAPCS64 y conserva intacto el contexto del HLE.
- `nx_hle_event_create` solicita al SDK `CreateSystemEvent` y `GetWritableHandleOfSystemEvent`; no inventa el layout de `SystemEventType`. La estructura debe pertenecer a memoria guest válida y respetar el tamaño/alineación de la versión del SDK.
- `nx_event_signal_handle` y `nx_event_clear_handle` operan por el handle de escritura y despiertan el kernel al señalizar.
- `Makefile` añade estos fuentes al runtime y agrega pruebas focalizadas.

Verificación ejecutada: `make build/nxguest_test build/nxhle_event_test build/nxkern_event_handle_test` y los tres ejecutables finalizaron con `OK`. Son pruebas de helper/kernel con dispatcher SDK simulado; no prueban la ABI real del juego, la implementación completa de `nn::codec`, ni el arranque de Mario Tennis.

Pendiente prioritario: portar a Linux la familia VP9 de `nn::codec` que evita la IPC de `nx2:viddec` (decoder, pool de imágenes, cola asíncrona, eventos de disponibilidad y lectura de cuadros), conectarla mediante sustituciones por símbolo y probarla con la compilación local del título sin tocar partidas guardadas.
