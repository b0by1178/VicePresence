# VicePresence 0.10.8 — Personalization & Compatibility Update

**Autor:** b0by1178. **Estado:** candidato compilado y auditado fuera del juego. Base: 0.10.7, que el usuario informó que funciona. El informe de fuentes previo está en `audit/history/REVIEW_0.10.8_DRAFT.md`. El código de producción y el INI se conservan byte a byte respecto del ZIP 0.10.8 aprobado.

## Imagen personalizada

- Selector de tres posiciones: Anterior/Original, Predeterminada y Personalizada. Utiliza la preferencia numérica existente sin agregar cadenas al mailbox del juego. `[Images] iImageMode`: 0 original, 1 predeterminada, 2 URL. Respeta `bImages` antiguo y el bit 9 de iCustomMask. La preferencia guardada por el usuario prevalece sobre el INI principal. Conserva el modo original predeterminado y el ID de integración `1445160676522856458`.
- Configurar la URL pública en `sCustomImageURL` del INI principal, reiniciar y seleccionar Personalizada en el menú. Se valida sintácticamente al cargar el INI (HTTPS, máximo 256 bytes ASCII, host DNS sin credenciales, puertos explícitos ni IP literales, sin nombres locales y fragmentos). No verifica DNS, propiedad, redirecciones, contenido/MIME, caducidad ni accesibilidad; el cliente Discord resuelve la imagen. Usar enlaces públicos autorizados y sin información sensible o credenciales. URL inválida o vacía: se omiten assets personalizados y se muestra la ayuda del menú. No se agrega la URL al archivo de preferencias ni al log.
- Solo `assets.large_image` para ambas imágenes externas, conservando la identidad y sin añadir enlaces de clic, retratos o tooltips de partida. La imagen estática elegida permanece en privacidad; seleccionar un recurso no sensible. La aplicación propia sigue utilizando los recursos y tooltips originales cuando se elige Original. La URL verificada de la imagen anterior está presente en el ASI.
- Una respuesta ERROR asociada al nonce de una actividad que lleva el recurso externo seleccionado suprime ese recurso en el siguiente envío permitido (misma sesión/identidad, estado y privacidad más recientes, limitador anterior). El timeout o desconexión no suprime el logo. No se reintenta inmediatamente. Para recuperar la URL, seleccionar Predeterminada, guardar, esperar su aplicación, volver al modo anterior y guardar, o reiniciar. Un ERROR genérico no prueba que la imagen sea su causa. Si Discord responde ACK pero no muestra la imagen, no puede detectarse automáticamente; seleccionar Predeterminada manualmente.

## Indicador de Dynamic Weather & Seasons

- Fila de solo lectura en Extras → Entorno contigua a Clima, Detectado/No detectado y ayuda localizada en los nueve idiomas, compatible con el menú adaptativo. Estado positivo con atribución a lagman (kGierek), estado ausente con indicación de instalación. El clima sigue apagado de fábrica; si falta el módulo, no puede activarse, pero puede apagarse cuando la opción estaba previamente activada. Ninguna activación automática.
- Reutiliza el booleano y la detección anterior de `DynamicWeatherSeasons.asi`; el estado solo invalida el caché visible al cambiar. Comprobación inicial y como máximo cada 30 s mientras esté abierto el menú o esté activo el clima; ninguna consulta periódica adicional. No se modifica ni se carga el otro mod. El indicador demuestra que se detecta el módulo nominal, no que esté activo o que todos los hashes del clima se interpreten correctamente.

## Optimización y comparación de fuentes

- La revisión de 39 archivos (producción, datos, dependencias, arte e INI) respecto del ZIP aprobado acredita identidad byte a byte. Comparación con 0.10.7: 34 archivos de producción/datos/SDK/dependencias intactos y cuatro fuentes modificadas en el borrador (`core.hpp`, `settings.hpp`, `menu.hpp`, `plugin.cpp`). Los cuatro segmentos completos `on_tick`, `apply_runtime`, `activity_text` y `ActivityFilter` son idénticos entre versiones. 87 valores INI comunes iguales; la clave heredada se sustituye por dos nuevas, 89 claves activas y 0 discrepancias. Ambos diagnósticos y todos los extras conservan sus valores de fábrica apagados.
- No se añaden nativas, callbacks, hilos, temporizadores, clientes HTTP, descargas o scans al muestreador. La validación se hace al leer el INI, el recurso se utiliza en el worker después del mismo limitador y el indicador usa texto cacheado solo dentro del menú. El ASI aumenta 7 168 bytes (+0,39 % frente a los 1 845 248 bytes de 0.10.7). No es una medida de RAM ni rendimiento real; no se afirma un ahorro o igualdad exacta de FPS.
- Además de conservar los tests del borrador, se añadió exclusivamente un harness de comparación diferencial (`tests/artwork_compare108.cpp`) y se actualizaron documentación y auditoría. No fue necesario corregir código de producción ni INI para compilar.

## Compilación

Zig 0.15.2, Windows x86-64 GNU, C++17, Release:

```sh
zig c++ -target x86_64-windows-gnu -std=c++17 -shared -O2 -s -Wall -Wextra -Werror -Ithird_party -Isrc src/plugin.cpp -o dist/VicePresence.asi
```

- ASI: **1 852 416 bytes**. SHA-256 `24d2ead1e465a3ef64a4f2cd2cf6d0d62ab437f78869d041f0978cddb2b425f8`.
- INI: **9 502 bytes**. SHA-256 `21b09dde70eb9ddebcb0e4346966b6634272d74b09f124f4c22cb6a8a259a9e8`.
- PE32+ x86-64 DLL, ASLR y NX, dos exportaciones `vise_plugin_init` y `vise_plugin_shutdown`. Importaciones KERNEL32 y componentes del CRT universal, sin nueva dependencia. Contiene nombre de actualización, versión, autor e identidad de juego y referencia del logo anterior. Sin firma digital.
- Dos compilaciones limpias con cachés global y local independientes; la segunda desde el ZIP previo extraído en otra ubicación. Ambas finalizaron sin errores ni avisos y produjeron archivos idénticos byte a byte, con el mismo SHA-256. Ver `audit/build/reproducibility.log`.

## Pruebas realizadas

| Comprobación | Resultado |
|---|---|
| C++ Release (g++ 14.2.0, -O2, -Wall -Wextra -Werror) | 16/16 suites |
| ASan + UBSan | 10/10 ejecuciones |
| TSan | 2/2 ejecuciones |
| Estáticas Python/SDK (antes y después de compilar) | 19/19 suites |
| Guardas específicas de imagen y proveedor | 22/22 (modelos independientes 10 migraciones y 72 combinaciones) |
| Menú | 242 066/242 066 |
| Presentación y geometría | 1 153/1 153 |
| Comparación diferencial de actividad completa 0.10.7/0.10.8 | 25 920/25 920 casos idénticos, incluido el logo original |
| Imagen personalizada, fallback y URL inválida | 12 960/12 960 combinaciones verificadas |

Los sanitizers se ejecutaron sobre los componentes portables de C++ en Linux (ASan con detect_leaks=0; no LeakSanitizer), no sobre la DLL de Windows. La comparación diferencial ejecuta el mismo harness contra las fuentes de cada versión, con `-DVP_ARTWORK108` exclusivamente al compilar la nueva. Cubre 9 idiomas, 4 estilos, 3 distribuciones, 10 modos, ambas identidades, ambos modos anteriores de imagen y seis variantes de privacidad/actividad/extras. Para cada combinación con imagen predeterminada, verifica adicionalmente el JSON de una URL válida, suprime solo `large_image` y exige igualdad con Predeterminada; también comprueba el fallback explícito y el de URL inválida. Huella de las 25 920 líneas de actividad previas: `c43ce0c187a043ce895c24825fb22814b671080551d4d9fdf3feee5aa0bab004`. No ejecuta el juego ni RPC real. Los logs actuales están en `audit/tests`, `audit/sanitizers`, `audit/build` y los restantes logs de auditoría. Los checks de fuentes cuentan modelos independientes, no pruebas adicionales de ejecución C++.

## SDK, límites y validación pendiente

Se verificaron 24 exportaciones y 29 llamadas nativas frente al SDK 0.35.0 incluido; las 24 exportaciones están presentes en la DLL 0.36.0 local. La verificación de 0.38.0 aportada por el usuario se hizo en 0.10.6 (reporte histórico); no se dispone del binario 0.38.0 en este turno. Las declaraciones y consultas del SDK no cambian. No garantiza carga, ABI efectiva ni rendimiento en ejecución. No se ejecutaron los scripts PowerShell en Windows; se ejecutaron los comandos equivalentes en Linux. Tampoco se ha ejecutado la DLL en Windows.

Queda probar GTA VI, ViceHook y Discord reales. La 0.10.7 funciona según el usuario; la 0.10.8 necesita comprobar los tres modos, las URL de distintos alojamientos, reintento tras rechazo, clic en la ficha, indicador de clima con y sin módulo, precisión climática, ajuste del menú y rendimiento real. No se promete que Discord muestre una URL externa aceptada ni una cantidad fija de líneas. Confirmar autorización de publicación usando el ID del juego antes de publicar, o usar la identidad de la aplicación propia. Conservar una copia de 0.10.7 y `VicePresence.user.ini`. Para probar, copiar solo el ASI y el INI de `mods` con el juego cerrado. Ver PRUEBAS.md para procedimiento de prueba y diagnóstico opcional.
