# Diagnóstico de cierres — 2026-11-10

Objetivo pendiente: conseguir que los juegos arranquen y revisar la regresión de biblioteca. No se ha verificado un arranque completo.

## Evidencia de ejecución

Título probado: `04008e001f098000`. Se mantiene intacto su ejecutable `juego` y su `ultima_partida.txt`. El ejecutable de diagnóstico se enlaza en `/tmp/nx2linux-sports-diagnostico`; su salida está en `/tmp/nx2linux-sports-diagnostico.log`. Se ejecuta con `motor.entorno_juego` y la carpeta del título como cwd. El archivo de configuración se busca junto al ejecutable, en `/tmp/totk.ini`; no existe, igual que el `totk.ini` original del título.

Fallos consecutivos verificados con ejecutables reconstruidos:

1. `nx2:syncpt:21` devuelve comando desconocido y el SDK aborta con `svcBreak`, resultado `0x25a0b` (2011-0301).
2. Con respuesta de compatibilidad vacía a 21, avanza a `nx2:gsv:115`.
3. Con 115 devolviendo la máscara u64 de permisos solicitados, avanza a `nx2:gsv:1101`.
4. Con las comprobaciones de permisos 1101/1102 aceptadas, alcanza `nx2:gsv:497` y `401`; ambos faltaban.
5. Implementados 497, 401/402 y la sesión GPU básica (handshake, eventos 11/12/21, subsesión 22, dispositivos 41/42, consultas 33/201/202/203). La prueba real reconstruida supera esa etapa y termina por `nx2:gsv:301`, con el mismo resultado 2011-0301. Las operaciones de memoria del worker GPU aún devuelven comando desconocido; no se han sustituido por éxitos vacíos.
6. Implementados contexto 301 y apertura 305 hacia VI2. VI2 atiende handshake, consultas 1/3/5, evento 11, slots 31/32 y vínculo/desvínculo vsync 261/262. El reloj compartido de VI a 60 Hz señala exclusivamente los slots vinculados. La prueba reconstruida registra `nx2:vi2:101` desconocido y después termina con código 139 (acceso a 0x20). `addr2line -f -e /tmp/nx2linux-sports-diagnostico 0x12c24251` identifica `f_835ce40`; su C está en `c/funciones_0003_002.c:57620`. Allí se lee un puntero global y después `ld64(x9 + 32)` con x9=0. Aún no se ha probado causalidad entre la llamada 101 rechazada y el puntero nulo. Este es el punto actual pendiente.

La sesión GPU tiene eventos persistentes compartidos con sus subsesiones y registro de dispositivos. Los servicios viven lo que el proceso según `nx_session_close`, por lo que el estado compartido no se libera al cerrar una subsesión. Faltan sus operaciones de memoria, aún no alcanzadas en el arranque probado. Consultar el grafo antes de explorar el código y relacionar las operaciones GPU y VI2 con el runtime nativo existente.

## Investigación del acceso nulo

GDB no puede ejecutar el diagnóstico: `ptrace: Operation not permitted`. Se obtuvo una pila mediante una copia instrumentada del C generado, compilada y enlazada exclusivamente en `/tmp`; no se modificaron fuentes generadas ni ejecutables de la biblioteca.

- Script reproducible: `/tmp/nx2linux-stack-probe.py`; ejecutable `/tmp/nx2linux-sports-stack`; registro `/tmp/nx2linux-sports-stack.log`.
- La pila simbolizada es `guest_main -> f_81ecf10 -> f_8b321e0 -> f_835cdc0 -> f_835ce40`. El LR invitado de entrada en la última función es `0x835cde0`.
- Las posiciones GOT leídas en `f_835ce40` (`0xd16c828` y `0xd1625c8`) tienen relocaciones AArch64 `R_AARCH64_RELATIVE` (1027) en `main`, sin símbolo asociado. La variable nula apuntada en `0xe78e7e8` tampoco tiene símbolo exportado. Esto descarta que esas dos entradas sean importaciones con nombre sin resolver; queda por localizar quién inicializa la variable. La cadena `sead::MethodTreeMgr` aparece en la función superior `f_8b321e0`, pero aún no identifica por sí sola la variable nula.
- Investigación de constructores: `NX_TRACE_BOOT=1` confirma que el runtime despacha los ocho DT_INIT y llega a `nnMain`. El módulo `main` tiene un DT_INIT y 4678 entradas `init_array`; no se debe concluir que esas entradas se omiten porque `Program.boot()` solo agrega DT_INIT. El C generado de `f_8d4be80` recorre `[0xce41000, 0xce4a230)` en pasos de ocho y despacha cada entrada a través de `f_8d4bff0`: el rango contiene exactamente 4678 entradas. Esto es evidencia estática de que DT_INIT ejecuta esa tabla; no demuestra qué constructor inicializa la variable nula ni que todos hayan tenido el efecto esperado.
- Causa concreta de la variable nula en este título: `f_81ed750` se ejecuta, consulta `nvnDeviceGetInteger` con los índices 0 y 1, y exige versión 231 con minor >= 41. `nvn_device_info_switch2` devuelve 231.39. Al recibir 39, toma la rama que omite la escritura del objeto global en `0xe78e7e8`; más tarde `f_835ce40` lo desreferencia. Una copia aislada que informa 231.41 escribe un puntero no nulo en esa dirección y supera ese fallo. No se cambió la versión de producción: anunciar 231.41 requiere verificar la compatibilidad de sus funciones, y el registro del experimento muestra numerosas funciones NVN desconocidas.
- Experimentos `/tmp/nx2linux-version41.py` y `/tmp/nx2linux-version41-headless.py` usan la versión modificada solo en un objeto temporal y también aceptan 111/51 con respuestas experimentales. El proceso avanza a la inicialización de GPU, pero falla al crear Vulkan (`vkCreateInstance -9`, sin dispositivo de video en el sandbox); incluso con `TOTK_GPU=null` y `NX_SIN_VENTANA=1`, llega a ese mismo fallo. No demuestra que el juego pueda jugarse ni justifica elevar la versión anunciada sin verificar compatibilidad y soporte de presentación.
- La traza IPC normal (`/tmp/nx2linux-sports-ipc.log`) muestra llamadas correctas de cuentas de usuario y parámetros de lanzamiento después del rechazo de VI2 101, antes del fallo.
- Experimento separado: `python3 /tmp/nx2linux-stack-probe.py --vi101` compila una copia de `nxsvc_vi.c` en `/tmp` que acepta temporalmente 101 y captura sus parámetros. Solicitud observada: 12 bytes, `64656661756c740001000000` (nombre `default` y u32 1), sin handles ni buffers.
- Aceptar 101 permite alcanzar nuevas llamadas VI2 201 y 301 (ambas aún desconocidas), además de 31/261/32, que devuelven éxito. El acceso nulo en la misma pila persiste. Esto no prueba independencia del subsistema de pantalla: podría ser una ruta de limpieza ante los siguientes errores. El experimento no se incorporó al runtime.
- El directorio obj contiene 802 objetos de builds previos; el script determina los 665 activos desde la lista actual de `compilar.py`, no enlaza todo el directorio.

## Estado posterior: capa VI2

El árbol actual implementa 101, 201, 202 y 212 con registro de capas por sesión. La última ejecución reconstruida supera esas llamadas y registra `nx2:vi2 251 → 0x25a0b`, seguida de una eliminación de capa 202 satisfactoria. El proceso seguía vivo a los 15 segundos y el diagnóstico lo terminó; esto no demuestra que el juego haya arrancado ni que esté respondiendo. El registro completo está en `/tmp/nx2linux-sports-diagnostico.log`.

Siguiente trabajo: identificar el contrato de VI2 251 y la espera que sigue a la eliminación de la capa. Relacionar la implementación de imágenes, buffers y presentación con el runtime existente antes de declarar éxito. Las pruebas de capa aisladas no demuestran que el juego muestre cuadros.

## Actualización: vínculo de capa

La captura de VI2 251 contiene 16 bytes: el token de la capa y el nombre `default`; el código recompilado del SDK `f_12324870` solo lee el resultado. Se agregó el vínculo de capa por sesión, con validación de token y pantalla. Las pruebas de VI2 y ventana nativa pasan; el grafo se actualizó.

El ejecutable de diagnóstico reconstruido supera 251. La siguiente ejecución devuelve código 1 tras encontrar VI2 111 y 51 sin implementar; el último `svcBreak` indica resultado 2011-0301. Las llamadas de presentación y memoria GPU siguen incompletas. El siguiente trabajo es identificar los contratos de 111 y 51 y su relación con la capa; no se ha verificado presentación de cuadros.

Captura adicional en `/tmp/nx2linux-probe111.log`: 111 recibe 24 bytes, dos nombres `default` de ocho bytes y el token de la capa; 51 recibe un u32 con valor 7, después de que la consulta 5 reporta siete slots. Ambas llegan desde la ruta `nn::vi::CreateLayer`. El wrapper recompilado de 51 (`f_123259c0`) solo lee el resultado de la llamada; aún falta determinar el efecto que debe tener sobre los siete slots antes de implementarla. La captura se hizo con una copia instrumentada en `/tmp`, sin aceptar las llamadas ni modificar el runtime.

Experimento de contraste: `/tmp/nx2linux-probe111-accept.py --vi101` hace que una copia temporal responda éxito vacío a 111 y 51. El proceso vuelve a fallar con SIGSEGV en `f_835ce40`, dirección 0x20. Por tanto, esas respuestas vacías por sí solas no completan la inicialización; el experimento no modificó el runtime. El registro está en `/tmp/nx2linux-probe111-accept.log`.

Referencia de protocolo consultada: [implementación de Eglantine](https://raw.githubusercontent.com/Eglantine-Community/Eglantine/nx2/src/core/hle/service/nx2_gsv.h). La llamada 115 consulta permisos, no capacidades físicas de GPU. La llamada syncpt 21 sigue sin semántica documentada; la respuesta actual es provisional.

## Biblioteca

Se protegieron los callbacks de agregar/quitar frente a una construcción activa, incluida una construcción iniciada mientras estaba abierto el diálogo de confirmación. Agregar un título ya en construcción no reinicia su metadata. Quitar ya no oculta errores de borrado y la ventana muestra esos errores. Estas medidas no prueban que todos los síntomas reportados por el usuario estén resueltos.

## Revisión actual: exclusivas AArch64 y código 3

La compilación OOT de las 18:32 se ejecutó con `NX_GPU=null` y terminó de forma reproducible con código 3. `nx_bad_jump` registró `LR=0x8c51484`, destino `x8=0`, y el BLR en `0x8c51480`; ese código lo devuelve el runtime al intentar despachar una llamada indirecta nula. No es el mismo error que `svcBreak`/código 1.

Hallazgo de implementación en el recompilador: `LDXR/LDAXR` generaban una lectura normal (`ld32/ld64`, basada en `memcpy`) y el `STXR/STLXR` correspondiente modificaba la misma palabra con `__atomic_compare_exchange_n`. Cuando varios hilos invitados comparten esa ubicación, mezclar acceso C atómico y no atómico es una carrera de datos, aunque la instrucción host cargue una palabra alineada. La traducción ahora usa cargas secuencialmente consistentes para LDXR y cargas indivisibles de 64/128 bits para LDXP, emparejadas con los CAS existentes.

La rutina de compilación de NX2Linux tampoco comprobaba cambios en `recomp/a64.py` ni en sus sustituciones: podía enlazar un runtime nuevo con el C generado por el decodificador antiguo y marcar el juego como listo. Ahora la etapa de recompilación considera esas fuentes y la etapa de enlace depende de que el C generado siga vigente. Aún se requiere reconstruir Sports Resort, OOT y Mario Tennis y confirmar en el host con GPU que los cierres desaparezcan; la sonda actual sin pantalla no valida jugabilidad ni confirma que la carrera fuera la única causa de los punteros nulos.

## Verificación realizada

- `make build/applet_startup_test` y `build/applet_startup_test`: PASS, incluidas 21, 115 (máscara de 64 bits y petición incompleta) y 1101/1102.
- `build/ipc_tipc_test`: PASS en la primera ronda; no hubo cambios posteriores en IPC.
- `py_compile` de motor y ventana: PASS.
- Prueba aislada de borrado, repetición y propagación de PermissionError: PASS.
- Callbacks reales extraídos mediante AST y ejecutados con dobles de diálogo/motor: PASS para importación duplicada, quitar durante construcción, carrera de confirmación y PermissionError; sin prueba visual de GTK.
- Pruebas de sesión GPU: apertura, rango de eventos, evento previo al arranque, señalización, rechazo de ID inválido, estado compartido de subsesión, creación/destrucción de dispositivo y tamaño de respuesta VA: PASS.
- Apertura GSV 305 y rechazo de solicitud incompleta: PASS.
- `make build/vi2_session_test && build/vi2_session_test`: PASS (reloj manual, slots independientes por sesión, adquisición/duplicación, vínculo/desvínculo vsync, entrada incompleta e índice fuera de rango). Incluida en `test-startup`.
- `build/native_window_test`: PASS (ventana nativa y 4096 registros nvmap conservados).
- Compilación del ejecutable de diagnóstico: 665 archivos, salida correcta. Última ejecución: llamada VI2 251 pendiente; proceso aún vivo al detenerlo a los 15 segundos; objetivo incompleto.
- `graphify update .` ejecutado tras las modificaciones de código.

La revisión de Claude se intentó en la sesión `86e56bb9-852f-43bd-894a-641f85e26b95`; terminó por `connection_failed` / `EAI_AGAIN`, sin revisar código ni consumir tokens ($0). No hay una revisión delegada válida.

## Seguimiento de OOT: backend real y origen del código 3

Se repitió el arranque desde NX2Linux después de vaciar las variables de diagnóstico del juego y restaurar el ejecutable original. `juego.json` vuelve a tener `ajustes.variables` vacío. El runtime selecciona Vulkan y abre la RTX 4060 Laptop (`NVIDIA 615.78.08`, Vulkan 1.4.351), prepara el decodificador ASTC y sigue hasta la misma salida 3. Por tanto, el cierre no depende de `NX_GPU=null`.

Se confirmó con un `nx_dispatch` temporal que el destino que provoca el código 3 es cero, con `LR=0x8c51484`; su `BLR` está en `main+0x8c51480`. El PC que queda en `Ctx` es cero en la ejecución normal, así que el LR es la evidencia fiable del sitio de llamada. En el C generado, `f_8c51190` carga dos veces una entrada que parte de `0xccad000 + 3496` y termina invocando ese puntero nulo cuando el bit 2 del campo en `x28+96` está activo. Es una llamada indirecta de un objeto/tabla del juego, no un destino de código que falte en `pistas.txt`. El adaptador válido `0x89df950` observado en una ejecución anterior no era la causa inmediata.

Se generaron cuatro ejecutables de sondeo temporales, se probaron copias mediante reemplazo reversible y se restauró el `juego` original tras cada prueba. Se eliminaron los ejecutables temporales para liberar cuota; las fuentes C generadas y el ejecutable instalado están restaurados. También se vació el campo de variables del juego en la interfaz. No se aplicó un parche especulativo al callback nulo.

La ficha pública upstream de OOT identifica SDK 22.2.8, el motor Owl/sead/agl/gsys y NVN2; su estado reportado es probado solo en Mac. Esto concuerda con que la ruta de gráficos/proveedores aún no esté completa en Linux, pero no demuestra que el puntero concreto sea una función NVN2. El runtime Linux sí llega a inicializar Vulkan; queda rastrear quién debe poblar la entrada en `0xccad000+3496` y qué contrato de juego/SDK implementa.

## Inventario de cierres locales

- OOT (`0400486024dec000`): salida 3 por llamada indirecta nula en `0x8c51480`, confirmada tanto con Vulkan/RTX real como en los sondeos anteriores.
- Sports Resort (`04008e001f098000`): el registro instalado termina en SIGSEGV sobre dirección cero. El diagnóstico anterior del documento aún apunta a una lectura nula en `f_835ce40`; no hay evidencia de que el código 3 de OOT y el SIGSEGV sean la misma causa.
- Mario Tennis Fever (`0400d4201c6ea000`): el registro instalado termina también en SIGSEGV sobre dirección cero; el diagnóstico anterior identifica un primer acceso de escritura nulo cerca de `0x8ee6050`. No se ha probado una causa compartida con Sports u OOT.

La biblioteca contiene cambios para reconocer snapshots extraídos de actualizaciones `.nup`, evitar borrar durante una construcción y propagar errores de borrado. La revisión estática no revela todavía una causa concreta para el síntoma visual de no poder agregar o quitar; hace falta reproducirlo en la interfaz. No se deben presentar esos cambios como una reparación confirmada de ese síntoma.

La revisión del error de compilación anterior sí encontró una condición concreta: NX2Linux confiaba únicamente en la marca `pasos.recompilar` de `juego.json`. Si esa marca sobrevivía a una carpeta C parcial sin `nxgame.h`, el paso de enlace podía quedar habilitado y `tools/compilar.py` terminaba en `FileNotFoundError`. `Juego.paso_hecho()` ahora exige `c/nxgame.h` y `c/programa.c` antes de considerar hecha la recompilación, y exige que exista el ejecutable antes de marcar hecho el enlace. No se eliminan datos ni juegos; se fuerza una recompilación cuando falten esos productos.

## Actualización posterior: Sports Resort supera la inicialización NVN

- La prueba anterior con `TOTK_GPU=null` **no** había activado el backend nulo: el runtime de NX2Linux selecciona ese backend con `NX_GPU=null`. Se corrigió el diagnóstico y se repitió usando el nombre de ajuste correcto.
- Con el runtime actual, VI2 111 (24 bytes), 51 (u32) y 301 llegaban sin implementar. Se agregaron respuestas TIPC vacías para 111/51, con validación de sus tamaños observados, y para 301, siguiendo la implementación pública de referencia que responde éxito vacío a esos comandos aún desconocidos.
- El juego consulta `nvnDeviceGetInteger` (0 y 1) y no crea su objeto NVN si la versión anunciada es menor que 231.41. Se actualizó el minor de Switch 2 a 41. Esto identifica el mínimo que exige el título; no demuestra cobertura total de la API NVN2 ni garantiza que otros títulos requieran ese valor.
- Con `NX_GPU=null`, la reconstrucción diagnóstica supera las llamadas VI2 indicadas, inicializa NVN, crea pools, texturas y ventana, y ejecuta decenas de llamadas NVN. Luego aún termina en `svcBreak` con `0xe401` (2001-0114). El fallo ya no es el comando desconocido 111/51/301 ni la lectura de versión inicial, pero la causa posterior de `0xe401` sigue pendiente. El log está en `/tmp/nx2linux-sports-current2.log`; el ejecutable diagnóstico en `/tmp/nx2linux-sports-stack`.
- `build/vi2_session_test` pasó con los casos 51/111/301 añadidos. `tests/nvn_device_info_test.c` pasó compilado y ejecutado directamente con `clang -O2 -Iruntime/nvn`; su objetivo aún no está integrado en Makefile.
- Referencia consultada: Eglantine registra VI2 51, 111 y 301 entre los comandos Switch 2 aún desconocidos y responde con éxito TIPC vacío. Véase [`nx2_gsv.h`](https://raw.githubusercontent.com/Eglantine-Community/Eglantine/nx2/src/core/hle/service/nx2_gsv.h), líneas de registro 1589–1618.

El objetivo permanece pendiente: el juego todavía aborta y la prueba sin GPU no verifica presentación ni jugabilidad.

## Corrección confirmada: se omitían los constructores `DT_INIT_ARRAY`

La revisión directa del ExeFS del título corrigió una conclusión anterior de esta nota: `Program.boot()` ejecutaba `DT_INIT_ARRAY` solo cuando el módulo no tenía `DT_INIT`. El `main` de Sports Resort tiene ambos: `DT_INIT` en `0x8d4be80` y 4678 entradas en `init_array`; por eso el ejecutable previo solo publicaba ocho inicializadores (uno por módulo), omitiendo los constructores de `main`.

Una dirección de función global (`0xd17ac38`) sí se reubicaba correctamente a `0xe08ceb8`, dentro del BSS de `main`, pero el juego la usaba antes de que el constructor correspondiente preparara el objeto. Se cambió `Program.boot()` para añadir primero `DT_INIT` y luego todas las entradas no nulas de `DT_INIT_ARRAY`, y se añadió `tests/program_boot_test.py` al objetivo de pruebas.

La sonda temporal se reconstruyó con el array completo: el juego pasó la llamada indirecta nula anterior y avanzó hasta servicios de sistema. Después todavía terminó con SIGSEGV en una lectura desde cero, durante el constructor `0x89d2130` (entrada 1208 de 4678), dentro de una rutina de espera atómica del juego (`f_84089c0`, llamada por `f_8408d30`). La última observación muestra un nodo en `0xe721980` cuyo campo `+16` es cero, seguido por una lectura de ese puntero nulo. Aún no se ha demostrado por qué ese estado llega a la rutina ni si el causante es la sincronización del runtime o un dato del constructor.

Verificación: `python3 tests/program_boot_test.py` pasó. La sonda completa solo llegó hasta el nuevo SIGSEGV; no equivale a un arranque exitoso. El objetivo permanece pendiente.

## 10 de noviembre: corrección del diagnóstico de constructores duplicados

Los registros más recientes de hoy confirman código 139 en los tres títulos Switch 2 instalados: Mario Tennis (`0400d4201c6ea000`, acceso a 0x0, host ELF `0x3d51bbe` → `f_8ee5ff0`), OOT (`0400486024dec000`, acceso a 0x8, `0xe54691a` → `f_868ace0`) y Sports Resort (`04008e001f098000`, acceso a 0x0, `0x130c859a` → `f_84089c0`). Los tres PCs caen en rutas de sincronización/atómicas del código invitado. No hay core dump de NX2Linux disponible para una pila adicional.

Se detectó un error en la conclusión anterior sobre `DT_INIT_ARRAY`: `f_8d4be80`, el `DT_INIT` de Sports Resort, contiene un bucle que recorre `[0xce41000, 0xce4a230)` en pasos de ocho y despacha cada entrada mediante `f_8d4bff0`. Son las mismas 4678 entradas del `init_array` de `main`. Por tanto, aunque la lista generada desde `Program.boot()` mostraba que el runtime enumeraba las entradas, el propio `DT_INIT` ya las ejecutaba; añadirlas también después las ejecutaba por segunda vez. La lista de ocho `DT_INIT` observada anteriormente no demostraba que faltaran constructores.

Se corrigió `Program.boot()`: por módulo ejecuta `DT_INIT` cuando existe; solo usa `DT_INIT_ARRAY` como entrada de respaldo cuando no hay `DT_INIT`. La prueba `tests/program_boot_test.py` ahora cubre ambos caminos y pasa. Esto corrige la duplicación confirmada en el binario generado de Sports Resort; todavía no está demostrado que explique por sí sola los fallos de Mario Tennis y OOT ni que los tres arranquen tras reconstruirlos. Los ejecutables instalados aún deben recompilarse y probarse.

## Verificación temporal con los ejecutables ya instalados

Para evitar repetir la recompilación completa de los juegos, se parcheó solo la lista `nx_inits` del C generado y se reutilizaron los objetos disponibles para crear ejecutables temporales en `/tmp`. No se reemplazaron los ejecutables instalados ni se escribieron sus partidas.

- Sports Resort: con 8 llamadas de inicialización de módulo alcanza `nnMain` sin el SIGSEGV original. En modo diagnóstico `NX_GPU=null` acaba después en un salto nulo; este resultado no prueba jugabilidad.
- OOT (instalado desde `.nup`): con 4 llamadas alcanza `nnMain`; se añadió e incorporó en un ejecutable temporal una respuesta IPC explícita “no montado” para `aoc:u` comando 50 (`CheckAddOnContentMountStatus`, Horizon 13.0+). La llamada deja de aparecer como stub, pero el juego todavía termina con SIGSEGV leyendo `0x30` en la misma ruta. Por tanto, implementar el comando era necesario para corregir el servicio ausente, pero no resolvió por sí solo el cierre de OOT.
- Mario Tennis Fever: con 3 llamadas alcanza `nnMain` y sigue cayendo en `f_8ee5ff0`. El registro y el desensamblado localizan una escritura a través de un puntero nulo en una ruta de sincronización; todavía no se ha demostrado qué objeto debió inicializar ese puntero. No atribuir el fallo al `.nup` de OOT ni dar Mario por corregido.

La corrección de `aoc:u` solo cambia NX2Linux. NXNative/NX2Apple no está clonado en este equipo (los checkouts locales son Hookshot, LOZOT, nxrecomp, ssbu-recomp y totk-pc-recomp), por lo que no se ha modificado su fuente. El comando 50 está documentado por [Switchbrew](https://switchbrew.org/wiki/NS_services) como `CheckAddOnContentMountStatus`.

## 10 de noviembre: memoria Switch 2 y comparación con NXNative

La referencia de NXNative para OOT (`dm/games/0400486024DEC000/README.md`) especifica un pool de aplicación de 9 GiB y un heap solicitado de `0x18ce00000`; NX2Linux rechazaba cualquier `SetHeapSize` por encima de 6 GiB (`NX_HEAP_MAX`). El runtime ahora mantiene el límite de Switch 1 en 6 GiB y permite 9 GiB para Switch 2, tanto al reservar el heap como al responder `GetInfo`. La reserva usa `MAP_NORESERVE`, así que no asigna 9 GiB de RAM física al arrancar.

Recompilado temporal de OOT con el runtime actualizado: ya no aparece SIGSEGV en `f_bb728f0` leyendo `0x30`, ni el stub de `aoc:u` comando 50; llega a `nnMain` y se detiene en un salto indirecto a `0x0` (LR `0x8c51484`). Es progreso confirmado, pero no un arranque jugable. Sports Resort también pasa su SIGSEGV en el arranque temporal y llega al salto nulo esperado al usar `NX_GPU=null`.

Mario Tennis Fever mantiene SIGSEGV en `f_8ee5ff0`, instrucción ARM `0x8ee6050`: almacena en la dirección nula un puntero obtenido de la lista global SDK `0x9b6e000+0xc10`. El límite mayor de heap no lo cambia. La referencia de NXNative explica que Fever descifra módulos en tiempo de ejecución y llama `nn::ro::LoadModule`; el runtime de NX2Linux declara en `runtime/nxsvc_ldr.c` que solo enlaza módulos estáticos y no asigna módulos NRO dinámicos. Esa es una brecha de compatibilidad que debe investigarse/portarse; todavía no se ha probado que sea exactamente la causa de ese puntero nulo.

NXNative también lista OOT, Mario Tennis Fever y Sports Resort con builds Switch 2 probados en Mac. La comparación sirve como referencia de alcance; la fuente NXNative no está incorporada aquí. Véanse [la referencia de OOT](https://github.com/seedds/nxnative/blob/main/dm/games/0400486024DEC000/README.md), [los servicios y el cargador dinámico](https://github.com/seedds/nxnative/blob/main/docs/reference/services.md) y [la ficha de Mario Tennis Fever](https://nxnative.net/games/mario-tennis-fever).

Verificación de esta ronda: `clang -fsyntax-only -Iruntime runtime/nxkern.c runtime/nxsvc_otros.c`, `python3 tests/program_boot_test.py` y `git diff --check` pasan. Los ejecutables temporales se guardaron en `/tmp`; los binarios instalados y las partidas permanecen intactos. Todavía no hay prueba con GPU real ni gameplay exitoso.

## 10 de noviembre: OOT tras la recompilación incremental

Tras aceptar «Recompilar ahora», la ejecución llegó más lejos: inicializó Vulkan con la RTX 4060 y el backend `runtime/nvn`, y luego terminó con código 3 por un salto indirecto a `0x0`. Eso es un puntero de función nulo, no una dirección de código nueva. El runtime anterior escribió `0x0` dos veces en `pistas.txt`, lo que podía provocar una nueva oferta de recompilación sin utilidad.

Se ajustó `nx_bad_jump()` para no guardar destinos nulos y registrar PC/LR, registros ARM y la pila host en ese caso. NX2Linux ahora ignora pistas nulas o desalineadas al decidir si hace falta recompilar. También se corrigió el mensaje de compilación de Switch 2 que afirmaba incorrectamente que no había GPU: el registro de esta ejecución confirma Vulkan y la RTX 4060. La causa del callback nulo sigue pendiente; hace falta reconstruir el runtime, repetir el arranque y usar el nuevo LR/registros para localizar quién debía inicializarlo.

La inspección del `DT_INIT` de OOT confirma que recorre todo su `DT_INIT_ARRAY`: `[0xc86d000, 0xc8801b8)` en pasos de ocho, exactamente `0x131b8` bytes. No es la causa del callback nulo. `SetHostArgc/SetHostArgv` se añadieron antes de `nninitStartup`, como hace NXNative, pero la sonda de OOT todavía llega al salto nulo; este cambio de arranque, por sí solo, no lo resuelve.

También se corrigió la detección de ejecutables nativos obsoletos: ahora considera `runtime/**/*.cpp` y `runtime/**/*.inc`, además de C/C++, encabezados y `tools/compilar.py`/`Makefile`. El compilador enlaza `runtime/nvn/vk_vma.cpp` y las tablas incluidas desde `.inc`; si esos archivos cambian, la interfaz debe volver a solicitar una compilación. La revisión de los registros instalados confirma que los dos juegos con datos actuales de lanzamiento (Sports Resort y Mario Tennis Fever) también tuvieron fallos de dirección cero; el core accesible es de un antiguo proceso Hookshot y no sirve para simbolizar estas últimas ejecuciones. El único registro actual de OOT termina en `nx_bad_jump` con código 3, no en SIGSEGV del host.

## 10 de noviembre: reconstrucción de los tres títulos y nuevo diagnóstico

Tras recompilar los ejecutables instalados con el runtime actual, los tres quedan vigentes según `Juego.runtime_desactualizado`. OOT (527 archivos) y Sports Resort (665) terminan de nuevo en llamada indirecta a cero, pero ahora el registro identifica el sitio real: `0x8c51480` y `0x89254e0`, respectivamente. El error compartido ocurre después de muchas lecturas `IStorage (RomFS)` en OOT; la traza IPC no mostró un comando de servicio fallido antes del cierre. Se confirmó en el C generado de ambos juegos la secuencia: un indicador del objeto habilita una llamada cuyo puntero global sigue nulo. Aún no se sabe qué inicializador debía poblar ese puntero.

Mario Tennis Fever (148 archivos) continúa con código 139 en `f_8ee5ff0`, store en `0x8ee6050` hacia el puntero nulo. La traza IPC con este runtime llega a applet, `fsp-srv` y lecturas de `IStorage`, pero no muestra una petición a `ldr:ro` antes del crash. Por tanto, el cargador dinámico que NXNative documenta para el código descifrado en tiempo de ejecución es una carencia real posterior de Fever, pero no explica por sí sola este primer cierre observado.

Se ajustó `nx_bad_jump()` para derivar el sitio de una llamada indirecta sin `--traza` desde `LR-4` cuando `nx_buscar()` no tiene PC. Esto reemplaza el engañoso `desde 0x0` por el BLR que falló; el objetivo nulo sigue sin resolverse y no se añade a pistas. Los tres binarios instalados se reconstruyeron otra vez y la app los reconoce listos. Las sondas usaron `NX_GPU=null` y rutas temporales para guardado, SDMC, shaders y pistas; no abrieron ni modificaron las partidas del usuario. No se ha validado todavía juego con la GPU real.

## 12 de noviembre: Mario Tennis Fever, código 1 al elegir modalidad (2202-0710)

Registro: `ultima_partida.txt` del 2026-11-12 14:12:44. El juego ya presenta con Vulkan; al elegir modalidad termina en `svcBreak(0x0 Panic)` con resultado `0x58cca` (módulo 202 hid, descripción 710) y pila `nn::hid::GetNpadJoyHoldType` ← `nn::hid::ShowControllerSupport` ← módulo `ro_dd35eb9ebc3b0539`.

El resultado no sale de una respuesta IPC: el registro no muestra ningún comando de hid sin implementar, y el comando 121 ya respondía. En el C traducido del SDK del juego:

- `nn::hid::GetNpadJoyHoldType` (`0x93dda00`) llama a `nn::hid::detail::GetNpadJoyHoldType` (`0x93d0160`) y aborta si no devuelve 0.
- `detail::GetNpadJoyHoldType` toma `NpadSharedMemoryAccessor::GetNpadCondition()` (`0x93cf6e0`, lee el puntero de accessor+0x68) y devuelve el `u32` de +8 si el byte de +12 no es cero; si es cero devuelve `0x58cca` sin hablar con el servicio.
- `NpadSharedMemoryAccessor::Attach` (`0x93cfd14`) fija ese puntero en memoria compartida de hid + `0x3E200` (y los npad en `+0x9A00 + n·0x5000`, que nxinput ya escribe).
- `detail::GetLastActiveNpadController` (`0x93d2c70`) usa la misma estructura: `u32` en +0, válido si el byte de +4 no es cero; si no, `0x5deca` (2202-0751).

Lo que faltaba era estado que publica el servidor hid de Horizon: la NpadCondition. `runtime/nxsvc_hid.c` guarda el modo vertical por defecto y, con `NX_PLATAFORMA=switch2`, publica el modo en `+0x3E208`/`+0x3E20C`. También publica `HidNpadIdType_No1` (`0`, jugador 1) en `+0x3E200`/`+0x3E204`, porque `nxinput` presenta ese mando como conectado desde el arranque. Con otra plataforma no escribe en esa zona: el desplazamiento solo está medido en el SDK de Switch 2, y Switch 1 pide el modo por el comando 121. `SetNpadJoyHoldType` (comando 120) acepta vertical (0) y horizontal (1); el comando 121 lee el mismo estado en las dos plataformas. La regresión `tests/hid_npad_condition_test.c` cubre los getters del SDK, memoria publicada, No1, comandos IPC, modo inválido y que Switch 1 no toca esa región.

Limitación: un modo distinto de 0/1 queda fuera de la compatibilidad. No hay evidencia local del resultado que devuelve Horizon (`nn::hid::detail::SetNpadJoyHoldType`, `0x93ce9e0`, no lo valida antes del IPC), así que el runtime no inventa uno ni lo da por bueno ni lo presenta como comando desconocido: escribe `[nxrt] hid: SetNpadJoyHoldType con modo … el resultado de Horizon no está medido` y termina con código 1.

Pendiente: no se ha lanzado el juego tras estos cambios; falta confirmar en el host que el selector de modalidad pase de `ShowControllerSupport` y revisar si el applet de controles (`0x0C` en `nxsvc_am.c`) requiere más HLE.

## 12 de noviembre: Switch Sports Resort, SIGSEGV en 0x150 (archivos `.listing` de FTP en la RomFS)

Registro: `ultima_partida.txt` del 2026-11-12 14:24:33 (`04008e001f098000`, compilado a las 14:22:47). `[nxrt] violación de segmento en la dirección 0x150`, desplazamiento ELF `0x15071ade`, código 139.

- `0x15071ade` cae en `f_89f7950` (`nm` del ejecutable). La instrucción host es `mov 0x150(%rcx),%rcx` con `rcx = c->x[23]`; en el C traducido es `L_89f7c60: ldr x2, [x23, #0x150]` (`f940aae2`), y el registro muestra `x23 = 0`. La traducción es fiel: el ARM original también lee `[x23+0x150]` aunque x23 sea nulo (en `0x89f7c0c` solo salta el incremento del contador de referencias).
- `x23` sale de `[fp-0x10]`, que rellena `f_8555940` (carga de recurso por ruta y tipo; tipo `anna__AnnaPlayerEquipmentBodyHumanParam` en `0xc18cc73`). Devuelve nulo cuando la carga falla.
- `f_89f7950` recorre el directorio `Parameter/AnnaPlayerEquipmentBodyHumanParam` (`0xc199de1`), corta cada nombre en el primer `.` y carga `<directorio>/<nombre>`. En la imagen DMROMFS1 ese directorio tiene `.listing` (97 bytes) y `BodyHuman00.anna__AnnaPlayerEquipmentBodyHumanParam.bgyml`. Para `.listing` el nombre queda vacío, la carga falla y el juego desreferencia el nulo.
- El volcado se copió por FTP con wget: la imagen tiene 530 `.listing` (uno por directorio, de 49 636 entradas) y los 530 son respuestas `LIST` (`dr-xr-xr-x 1 ftp ftp 0 Jan 01  1970 AI`). No son datos del juego.

No es fallo del asignador ni del `delete` HLE: los nombres `_ZdaPv+…`/`aligned_alloc+…`/`_Znwm+…` de la pila son solo el símbolo exportado más cercano en un binario sin símbolos. Tampoco es el fallo de hid de Mario Tennis.

Arreglo: `tools/romfs_native.py` deja fuera de la RomFS convertida los archivos `.listing` cuyo contenido entero son líneas `LIST` de FTP (un `.listing` con otro contenido se conserva). El sello `.native.source` lleva ahora un tercer campo de formato (`FORMAT = 2`), así que una imagen `.native` creada antes se reconstruye; el runtime (`open_romfs_image`) sigue leyendo solo los dos primeros números. Prueba: `tests/romfs_native_test.py` (`test_ftp_listing_left_out`, `test_old_format_stamp_rebuilds`); sin el arreglo fallan las dos.

Para que el juego lo tome no hace falta recompilar el código: basta regenerar `RomFS.img.native` (`python3 tools/romfs_native.py <juego>/RomFS.img`, o el paso «compilar» de NX2Linux, que ya lo llama). No se ha regenerado la imagen ni lanzado el juego; falta confirmar que pasa de este punto. `ExeFS/` también trae un `.listing`, sin efecto conocido.
