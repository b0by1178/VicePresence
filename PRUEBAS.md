# VicePresence 0.10.8 — Guía de pruebas

## Verificación del proyecto
- Instala Zig 0.15.2 y Python 3. En PowerShell, desde la raíz del repositorio, ejecuta `powershell -ExecutionPolicy Bypass -File build.ps1` para generar el ASI.
- Ejecuta `powershell -ExecutionPolicy Bypass -File run_tests.ps1` en un entorno con las herramientas que requiere el script. Los sanitizadores dependen de Linux/WSL y compiladores compatibles.
- Para comprobar los catálogos sin compilar: `python tools/import_locations.py --check` y `python tools/generate_missions.py --check`.
- El [informe de auditoría](audit/REVIEW_0.10.8.md) resume las pruebas originales de compilación y los límites de las comprobaciones.

## Pruebas dentro del juego
1. Cierra el juego, haz una copia de seguridad de tus ASI/INI y copia los dos archivos de `mods` en la carpeta real de ViceHook. Abre Discord e inicia el juego. Evita otros plugins de Rich Presence.
2. Abre F5; revisa idiomas, escala, navegación, descripciones, vista previa y guardado. Comprueba el retorno configurable y las preferencias tras reiniciar.
3. Prueba los tres modos de imagen, los tres diseños de actividad, los cuatro estilos y los formatos de ubicación. Comprueba qué muestra Discord realmente y el enlace a la ficha del juego.
4. Alterna juego libre, conducción, búsqueda policial, cambio de personaje, misiones, pausa y privacidad. Prueba las actividades dinámicas opcionales; el nombre de misión es experimental y requiere una referencia de juego libre.
5. Activa el clima con Dynamic Weather & Seasons instalado por separado; comprueba indicador, hora y transiciones. Desactiva o retira la dependencia con el juego cerrado y comprueba que el extra se gestiona correctamente.
6. Confirma la reconexión con Discord y el cierre del juego.

## Rendimiento y logs
- En el menú activa los diagnósticos solo para pruebas, o establece `[Diagnostics] bPerf = 1` para medir tiempos y/o `bLog = 1` para registro detallado. Guarda y espera al menos 5 segundos; los informes posteriores abarcan 30 segundos. Busca `VicePresence.log` en la carpeta del plugin.
- Ambos ajustes están desactivados por defecto. No se crea un log nuevo cuando ambos están desactivados. Desactívalos al terminar; no publiques registros que contengan información privada.
- Mide sesiones comparables de juego libre, vehículo, persecuciones, misión, menú abierto y reconexión. Anota launcher, ViceHook, extras y perfil. Repite cada escena en iguales condiciones y registra FPS, tiempos por tick, picos y exceso de presupuesto cuando esté disponible.
- El presupuesto cooperativo no interrumpe una consulta ya iniciada. Las pruebas offline no sustituyen mediciones de FPS reales.
