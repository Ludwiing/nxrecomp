# Continuidad local para llama.cpp — Sports Resort SIGSEGV

## ORDEN ACTUAL DEL USUARIO — resolver el conjunto de problemas

No trates este caso como un único SIGSEGV aislado. El objetivo es trabajar sobre el repo local hasta que los juegos Switch 2 instalados puedan arrancar y jugarse; verifica y corrige cada causa demostrada, y entrega resultados reproducibles. No declares éxito por compilar.

Síntomas que hay que cubrir:

- **Mario Tennis Fever:** tras elegir una modalidad, vuelve al launcher con código 1 (`svcBreak` fatal registrado por NX2Linux). En ejecuciones anteriores también aparecieron códigos -11/139/3. Antes llegó a mostrar escena, pero el texto estaba sustituido por bloques blancos y la geometría aparecía fragmentada/negra. La causa exacta del cierre actual no está establecida; correlacionar `ultima_partida.txt` con hora/PID/core de la ejecución actual.
- **Nintendo Switch Sports Resort:** la captura reciente muestra código 139/SIGSEGV. Capturas previas muestran texto ilegible y escena con triángulos negros/fragmentación. El HLE Mii descrito abajo es solo una hipótesis/prueba parcial hasta ejecutarlo en una compilación aislada y correlacionar el resultado.
- **Ocarina of Time:** NX2Linux llegó a mostrarlo funcionando, pero requiere conservar esa regresión positiva y no reintroducir hooks/direcciones específicas de ese build.
- **Futuros títulos Switch 2:** corregir causas generales y reutilizables (servicios Horizon, memoria, shader/NVN2/Vulkan, fuentes/texto, sincronización), no parches silenciosos por juego.

Empieza examinando este handoff, `docs/SWITCH2_PROGRESS.md`, el diff actual y las pruebas existentes. Usa la implementación/documentación pública de nxnative como referencia técnica respetando licencias. Antes de tocar fuentes identifica evidencia por síntoma, formula una hipótesis falsable y prepara una prueba. No sobrescribas los cambios que ya están en el árbol ni uses datos guardados. No ejecutes el juego instalado directamente si puedes aislarlo con copia temporal, directorios temporales y el entorno completo de NX2Linux. Tras cada corrección prueba el componente y, solo cuando corresponda, integración/regresión. Informa qué sí pudiste inspeccionar: el modelo Llama no tiene acceso directo al filesystem ni herramientas de edición en este modo; no inventes que modificaste el repo.

### Evidencia de los síntomas gráficos

- En Sports Resort se ven grandes triángulos negros sobre la pista y texto de diálogo dibujado como rectángulos blancos.
- En Mario Tennis Fever se ve la imagen de carga, pero los caracteres de texto son rectángulos blancos; el usuario informa que al entrar a una modalidad el juego se cierra.
- Esto puede involucrar varios fallos distintos: font/shared font o glyph atlas; traducción SM86→Maxwell/SPIR-V; NVN2 pipelines, descriptor/texture state, sincronización o presentación. No atribuirlo a fuentes ni shaders sin aislar draw/shader y contrastar con registros.

## Objetivo del usuario

Continuar la depuración general de Nintendo Switch 2 en NX2Linux hasta que los títulos instalados puedan entrar y jugarse. La copia de trabajo es el repositorio local `/home/optimuxdk/Projects/nxrecomp`; no reemplazarla por GitHub. Mantener la recompilación estática ARM64 → C → x86_64, preservar Switch 1, no publicar ni hacer commit.

## Estado de este traspaso

- La captura más reciente de Nintendo Switch Sports Resort muestra código 139 / SIGSEGV.
- El archivo local `/home/optimuxdk/.local/share/nx2linux/juegos/04008e001f098000/ultima_partida.txt` no corresponde a esa captura: mtime 14:24 AST. Su registro termina con fallo en `0x150`, la instrucción de host cae durante la ruta de liberación (`_ZdaPv`) y el stack atraviesa `nnMain`; no prueba por sí solo la causa original.
- El ejecutable instalado tiene mtime 15:19 AST. `coredumpctl` no registra un volcado nuevo de Sports Resort. No declarar diagnosticada la captura actual hasta conseguir el log que coincida en hora con ella.
- La última traza IPC aislada había contado muchas llamadas a `IDatabaseService` cmd 6 (SwIPC: `BuildRandom(age, gender, race) -> CharInfo`), además de 3 y 22. NX2Linux respondía con ceros genéricos. Esto es una hipótesis fuerte de una respuesta inválida que termina dañando estado del juego; aún no está demostrado como causa del SIGSEGV.
- Se implementó en `runtime/nxsvc_otros.c` un HLE general para `mii:e/mii:u` / `IDatabaseService`: `IsUpdated`, `IsFullDatabase`, `GetCount`, `Get`, `Get1`, `BuildRandom`, `BuildDefault` y `SetInterfaceVersion`. Emite `CharInfo` de 0x58 bytes y hasta seis Miis por defecto con UUID y campos de rango válido; las llamadas desconocidas reciben `UnknownCommandId`.
- Prueba nueva: `tests/mii_servicio_test.c`; regla Makefile en `test-startup`.
- Verificación ejecutada: `make build/mii_servicio_test && build/mii_servicio_test` — PASS. No se recompiló ni lanzó un juego con este cambio todavía.
- Claude Code fue invocado con `claude-orden` para revisar el mismo caso, pero la API devolvió 429 `usage_limit_reached`; indica reinicio 16:50 AST. No hay sesión de Claude trabajando.
- Ollama está activo con `llama3.2:3b` y `llama3:latest`; `llama-cli` 0.6.0-dev está instalado. No se detectó un agente local capaz de editar el repo, así que llama.cpp puede revisar/proponer y Codex debe validar/aplicar cambios.

## Próximos pasos concretos

1. Revisar técnicamente el HLE Mii frente al ABI de SwIPC y la implementación de referencia en `nxnative` (MIT); no copiar archivos completos. Referencias consultadas: SwIPC `IDatabaseService` y `dm/host/hle_mii.c` de nxnative.
2. Compilar el ejecutable del título a una ruta temporal aislada, sin sobreescribir el instalado. Redirigir SDMC, guardados, cachés, NRO dumps, pistas y TMP a `/tmp`; limitar RAM y terminar solo el proceso de prueba.
3. Si inicia, conservar log, ventana, memoria y llamadas IPC como evidencia. Si vuelve a fallar, correlacionar log/core de ese PID y timestamp; distinguir fallo original del reporter.
4. Si no inicia, investigar el primer fallo real en el log/core y usar ASan/GDB/coredump solo sobre una copia aislada. No atribuir el SIGSEGV a Mii sin evidencia reproducible.
5. Reintentar Claude después de 16:50 AST con la orden ya registrada en el historial de sesión; exigir que examine el nuevo core/log y revise diff/pruebas, sin tocar saves ni recompilar el juego instalado.
6. Tras modificar código, ejecutar prueba específica y `graphify update .`; actualizar `docs/SWITCH2_PROGRESS.md` con evidencia y estado real.

## Restricciones de datos

No leer ni alterar partidas guardadas. No borrar, mover o sobrescribir juegos instalados. No publicar ni hacer commit. Toda ejecución experimental escribe solo en un directorio dedicado dentro de `/tmp`.
