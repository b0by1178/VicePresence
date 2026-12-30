# VicePresence 0.10.7 — Game Artwork Update

**Autor:** b0by1178. **Estado:** candidato compilado y auditado fuera del juego. La última revisión de fuentes sin compilar se conserva en `audit/ARTWORK_REVIEW.md` como registro histórico; este informe sustituye su estado de validación. No se modifica ningún archivo de producción respecto del borrador aprobado.

## Cambios comprobados

- Se conserva el ID integrado del juego `1445160676522856458`. La opción **Presencia de Discord → Imagen de Discord** utiliza el ajuste existente `bImages`; Anterior solicita el logo anterior de nuestra aplicación con su URL fija y Predeterminada omite los recursos de imagen. Se conservan opciones previas de `user.ini` y las imágenes/ayudas de la aplicación propia. Los identificadores verificados del recurso anterior son `1584830952230625523` (aplicación) y `1584832279912644658` (imagen `logo_gta6_discord_1024`), según la evidencia previa de CDN. La URL exacta está en el ASI. No se adjunta ni se descarga el logo en el plugin.
- El modo integrado no agrega imágenes pequeñas, ayudas de partida ni una URL de clic. Discord decide si el cliente muestra el logo, el vínculo a la ficha y cuántos renglones envuelve. El plugin no solicita otra identidad al recibir un rechazo.
- Un ERROR asociado al nonce de actividad con logo permite un único fallback sin el URL, con la información más reciente y el mismo limitador (4 s prioritario, intervalo normal configurado, 30 s como mínimo para cambios numéricos y 5 envíos por 20 s). No se supone que un ERROR genérico demuestre que la imagen era su causa. Desconexiones y timeouts no cuentan como rechazo de imagen. Alternar la preferencia y guardar, esperar su aplicación y volver a Anterior, o reiniciar, permite reintentar. Si hay ACK pero el cliente ignora la imagen, se debe cambiar manualmente a Predeterminada.
- El selector modifica solo los datos del worker de Discord, no la configuración del muestreador. No hay nuevas consultas nativas, hilos, tareas periódicas, archivos de imagen, bibliotecas de red o trabajo de imagen por tick. El payload con logo añade una referencia corta; no se ha medido impacto en FPS ni latencia en el juego. El aumento de tamaño del ASI es 2 560 bytes (aprox. 0,14 % frente a 0.10.6), no una medida de RAM ni CPU.
- Se conservan las 88 claves y valores activos del INI, incluidos extras y diagnósticos apagados por defecto. Se conservan mapa, misiones, clima, privacidad, todos los estilos, las tres distribuciones, los nueve idiomas y el menú adaptativo. Los archivos fuente de producción y los datos se verificaron byte a byte (39 archivos, incluye INI) frente al ZIP aprobado. Las 34 huellas de archivos no modificados frente a 0.10.6 y los ocho segmentos relevantes (incluye `on_tick`, `apply_runtime` y `activity_text`) siguen válidos.

## Compilación

Zig 0.15.2, `x86_64-windows-gnu`, C++17, Release:

```sh
zig c++ -target x86_64-windows-gnu -std=c++17 -shared -O2 -s -Wall -Wextra -Werror -Ithird_party -Isrc src/plugin.cpp -o dist/VicePresence.asi
```

- Dos compilaciones limpias, caches globales/locales nuevas, la segunda desde el ZIP previo extraído en otra ruta. Ambas terminan sin avisos ni errores y producen el mismo archivo byte a byte. `-O2` conserva el método reproducible de la versión anterior; no se presupone beneficio de -O3/LTO sin mediciones.
- ASI: **1 845 248 bytes**. SHA-256 `4a85e1f566aef4080e8824c79d3ee702a7008a23217cf304fd3940d5ebb3c460`.
- INI: **9 295 bytes**. SHA-256 `4b989e74df3376081bfa3e764e0be1efd1d818eac8adb62eda2fee99aff4f197`.
- DLL PE32+ x86-64, ASLR y NX presentes. Solo dos exportaciones: `vise_plugin_init` y `vise_plugin_shutdown`. Importa KERNEL32 y componentes del CRT universal, igual que 0.10.6. Se incluyen versión 0.10.7, nombre Game Artwork Update, autor b0by1178 y el URL verificado. No tiene firma digital.

## Pruebas ejecutadas

| Comprobación | Resultado |
|---|---|
| C++ Release (`g++` 14.2.0, -O2, -Wall -Wextra -Werror) | 16/16 suites |
| ASan + UBSan | 10/10 ejecuciones |
| TSan | 2/2 ejecuciones |
| Estáticas Python y SDK | 19/19 suites |
| Guardas de imagen específicas | 16/16 (24 combinaciones del modelo y 8 transiciones) |
| Menú | 242 057/242 057 comprobaciones |
| Presentación y geometría | 1 112/1 112 |
| Comparación diferencial de actividad frente a 0.10.6 | 25 920/25 920 casos idénticos salvo logo opcional |
| Reproducibilidad del ASI | 2/2 compilaciones con el mismo SHA-256 |

ASan se ejecutó con `detect_leaks=0` (no LeakSanitizer); los sanitizers prueban componentes portables en Linux, no ejecutan la DLL de Windows. Los resultados C++ y estáticos están en `audit/tests`, `audit/sanitizers`, `audit/build` y los logs individuales de `audit`. La prueba diferencial adicional compila el mismo `tests/artwork_differential.cpp` contra las fuentes de ambas versiones. Contrasta el JSON completo (9 idiomas, 4 estilos, 3 distribuciones, 10 modos, ambas identidades, ambos valores de imagen y seis variantes de privacidad/actividad/extras). Para la versión nueva comprueba primero la referencia de imagen exacta, retira únicamente ese campo nuevo y verifica que el resultado también sea igual al fallback; después compara ambas salidas byte a byte. SHA-256 de las 25 920 líneas normalizadas: `be22ebcc92b1a61a88786ded67e93154671a0d6f9e58c9acf47c8fa84cfa61c5`.

La primera auditoría estática posterior a compilar se lanzó antes de generar el manifiesto SHA-256 y falló únicamente la guarda que exige el manifiesto para aceptar un ASI. Se conserva ese log (`static_before_manifest.log`). Tras registrar el ASI y verificarlo, la auditoría completa pasa sin cambiar esa guarda ni el código de producción. Se corrigió además el runner general para descubrir automáticamente todas las comprobaciones estáticas, incluidas las nuevas, en lugar de usar una lista antigua. `run_delivery_tests.py` reproduce exactamente las suites Release y sanitizers seleccionadas. Reproducir la comparación diferencial con las fuentes 0.10.6 disponibles y `-DVP_ARTWORK107` únicamente para 0.10.7.

## SDK y compatibilidad

- 24 exportaciones y 29 llamadas nativas comprobadas contra SDK incluido 0.35.0; las exportaciones también están presentes en la DLL 0.36.0 disponible localmente. La comprobación directa de la DLL 0.38.0 del usuario se hizo en 0.10.6 (ver informe histórico). No estaba disponible su archivo para repetir la comprobación de exportaciones en este turno; las declaraciones, sitios de invocación y resultados de auditoría del SDK son iguales. No se ha probado la ABI de ejecución de ninguna versión dentro de GTA VI.
- No se ejecutó `build.ps1` o `run_tests.ps1` en Windows PowerShell: se ejecutaron los comandos equivalentes mediante Zig/Python/Linux. La herramienta `verify_release.py` y los manifiestos comprueban el archivo entregado.

## Límites y siguiente paso

No se ejecutó GTA VI, ViceHook ni Discord. El ASI se ha compilado e inspeccionado, pero no cargado en Windows. No se promete que el cliente Discord acepte imágenes URL en esta identidad por RPC, ni que el aspecto, ficha al hacer clic, cantidad de líneas, misiones o clima se comporten como se espera. La prueba estática demuestra el cableado del fallback, las pruebas portables prueban la construcción del JSON y reconocimiento de ERROR, no una conexión IPC real. No se ha confirmado la autorización para publicar con el ID integrado del juego: probar en privado y confirmar permiso antes de publicar, o usar el ID de la aplicación propia. Instalar solo el ASI y el INI de `mods`, con el juego cerrado; respaldar la versión anterior y conservar `VicePresence.user.ini`. Probar las dos imágenes, guardar, comprobar el clic y activar opcionalmente diagnósticos para entregar `VicePresence.log`. Ver PRUEBAS.md.
