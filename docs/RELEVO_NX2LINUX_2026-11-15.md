# Relevo NX2Linux — 2026-11-15

Frase para reanudar: **«continúa NX2Linux desde el relevo»**. Leer este archivo y el estado actual del repositorio antes de actuar. No declarar jugabilidad por una compilación o un proceso activo; verificar imagen y controles.

## Actualización: Mario Tennis Fever

- Los cuadros negros del partido están corregidos. La captura posterior está en `/tmp/mario-indexed-quads-fixed.png`; el partido respondió a los controles y avanzó hasta 1–0. El defecto nacía en el paso 78: 24 quads indexados se enviaban como listas de triángulos de cuatro índices. `runtime/nvn/vk_exec_draw.c` ahora expande cada quad indexado a seis índices. El binario de Mario se recompiló con el cambio final.
- El traductor instalado ahora incluye `0021-sm86-bindless-tex.patch` (identidad `d3eaae808640f8ae`). El shader `f60` que fallaba ya se traduce; `tests/sm86_tex_bindless_test.py` pasa con el trabajo capturado. La prueba de partido no registró fallos de traducción.
- El usuario considera aceptables los FPS actuales; no son prioridad. Sigue apareciendo una advertencia de canalización de teselación sin traducir, sin relación demostrada con los cuadros. En arranques de diagnóstico hubo fallos intermitentes del decodificador de vídeo y una violación de segmento, aún sin corregir. No declarar todo el juego libre de fallos.
- Pokopia ya registra `nvnCommandBufferFenceSync` y su prueba de comando pasa, pero la ventana sigue negra. Bananza y Legends conservan los bloqueos descritos abajo. `ia-local.service` permanece detenido por pedido del usuario.

## Estado comprobado

- Los cuatro juegos (Pokopia 0400a3a01ee4c000, Bananza 040074a01bf12000, Legends Z-A 0100f43008c44000, Mario Tennis Fever 0400d4201c6ea000) terminaron la reconstrucción completa y NX2Linux los marcó actualizados.
- Pokopia: ventana negra tras reconstrucción; `nvnCommandBufferFenceSync` pendiente. Bananza: mostró menú e introducción, luego SIGSEGV al inicio de partida. Último log del usuario: `~/.local/share/nx2linux/juegos/040074a01bf12000/ultima_partida.txt`; fallo host `f_8940110+0x30b`, instrucción ARM L_89401b0 leyendo puntero cero. El origen del puntero sigue sin probarse. La traza temporal en el C generado fue retirada y Bananza recompilado limpio.
- Legends Z-A: ventana negra; faltan funciones NVN de transform feedback. Mario: menús legibles y control funcional; en partido aparecieron triángulos negros y FPS bajos. La captura se observó en la ventana PID 801393, ya cerrada.
- El registro de Mario repitió ~100000 veces fallos del shader SM86 `LDC.IS` (por ejemplo hash `125703fc...`), y el traductor instalado era anterior al parche 0020. En `/home/optimuxdk/Projects/totk-pc-recomp` se compiló e instaló el traductor con `0020-sm86-ldc-indexed-segment.patch`; `tests/sm86_ldc_is_test.py --xlate build/xlate/totk_xlate` pasa. `tools/build_xlate.py` ahora sustituye el ejecutable de modo atómico para evitar ETXTBSY mientras corre un juego. Identidad del traductor `3164bad781eb4bb5...`. El partido aún no se probó con él.
- `ia-local.service` (llama-server/Gemma, ~5.3 GiB VRAM) fue detenido por pedido expreso del usuario. Antes ocupaba casi toda la RTX 4060 de 8 GiB junto al juego. No reactivarlo sin necesidad.
- Desde ~17:28 la RTX rechaza toda nueva creación de dispositivo Vulkan, incluso `vulkaninfo`, con `VK_ERROR_INITIALIZATION_FAILED`; `journalctl -k` muestra `NVRM NV_ERR_STATE_IN_USE`. La Radeon integrada sí inicia Vulkan, pero el runtime requiere `VK_NV_viewport_swizzle`, por lo que no sirve para esta prueba. El usuario autorizó reiniciar el equipo para recuperar la RTX.

## Al reanudar

1. Verificar `vulkaninfo --summary` con la RTX, `nvidia-smi` y si `ia-local.service` está activo. Si la RTX sigue fallando, diagnosticar antes de lanzar juegos.
2. Probar Mario Tennis con el traductor nuevo en una partida; capturar imagen y FPS (`TOTK_PERF_OVERLAY=fps`), comparar errores de traducción. No tocar su progreso guardado.
3. Reproducir Bananza con GPU disponible y diagnosticar el puntero nulo. El GDB con Vulkan fallaba porque el controlador ya estaba roto; la prueba con `NX_GPU=null` no llegó al punto. Si se instrumenta el C generado, retirar la instrumentación y recompilar al terminar.
4. Retomar Pokopia (prioridad del usuario) y Legends tras los bloqueos gráficos. Ver informe anterior `docs/pokopia-mario-20261115.md`.

Hay numerosos cambios previos y ajenos sin commit en ambos repositorios: conservarlos. En nxrecomp rige AGENTS.md: `graphify query` antes de leer código y `graphify update .` tras editarlo. No usar subagentes ni Claude sin pedido explícito del usuario.
