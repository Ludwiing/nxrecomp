# Pokopia y Mario: verificación 2026-11-15

Trabajo incompleto: no se ha demostrado que ambos sean jugables.

Correcciones realizadas:
- recomp/jumptable.py: las tablas con cota conocida ya no se cortan en 1024 entradas. Reproducción sintética 1561 -> 1024 antes, 1561 después. tests/jumptable_test.py incluido en Makefile.
- Pokopia: dos tablas grandes truncadas; regeneradas ocho funciones en funciones_0025.c y funciones_0052_001.c, conservando las restantes. Binario enlazado correctamente. Copias previas en /tmp/pokopia-before-all-tables-*.c y /tmp/pokopia-funciones_0025-before-jumptable.c. Se usaron entradas seguras de EH y destinos BL, excluyendo las pistas que eran etiquetas locales.
- runtime/nxsvc_am.c: comando 90 de ILibraryAppletAccessor acepta cuatro u64 nulos; rechaza datos cortos y opciones desconocidas. Prueba de regresión en applet_startup_test.c. Binario de Mario actualizado.

Verificación: jumptable_test.py, branch_local_test.py, program_boot_test.py, thread_hooks_test.py y make test-startup pasan. git diff --check pasa. graphify update ejecutado; el watcher mantiene el grafo.

Pokopia superó los saltos ausentes y creó ventana negra. Prueba posterior bajo GDB encontró aborto por servicio stpl:u ausente (streamplay, GetRequiredMemorySize). Registro /tmp/pokopia-black-gdb.log. También falta nvnCommandBufferFenceSync; no se implementó ni se probó que explique la pantalla negra. No simular éxito arbitrario de servicios.

Mario mostró vídeo de introducción real, confirmado por captura; falta verificar menú, mandos y partido. Registro en su carpeta ultima_partida.txt. Proceso de prueba PID 640612 al escribir este informe.

Los marcadores de juego.json conservan las fechas originales; no declarar reconstrucción completa mediante sellos falsos. Hay cambios previos ajenos en el árbol: no revertirlos. No se hicieron commits.

Actualización tras la corrección de depósitos NVN: Mario Tennis Fever mostró texto legible en menú principal, reglas y selección de cancha; se navegó con el mando simulado. `runtime/nvn/nvn_descriptor_pool.c` aísla los índices de texturas/muestreadores de cada depósito, y `tests/nvn_descriptor_pool_test.c` verifica la colisión real del índice 257. Bananza, con `stpl:u` disponible, mostró el menú «Modo normal / Modo ayuda» y respondió al botón, pero luego falló en una lectura de memoria inválida (`/tmp/bananza-stream-test.log`). Pokopia con el mismo servicio mantuvo ventana negra incluso tras entrada (`/tmp/pokopia-stream-trace.log`); sin imagen de juego ni prueba de jugabilidad. Legends Z-A seguía con ventana negra en la verificación anterior y se recompila para descartar el efecto de los depósitos NVN. Los registros de `stpl:u` en Bananza muestran factoría 0 con versión 3 y comandos 300 y 1. La respuesta sin transmisión se limita al arranque; no hay función de streaming.
Legends Z-A recompilado con el cambio de depósitos: 60 presentaciones a 30 FPS, pero captura completamente negra. Faltan `nvnCommandBufferBindTransformFeedbackBuffer`, `BeginTransformFeedback` y `EndTransformFeedback`; también hay draws sin programa vinculado. Registro `/tmp/legends-pool-test.log`. Proceso diagnóstico cerrado.
