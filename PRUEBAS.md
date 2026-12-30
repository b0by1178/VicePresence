# 0.10.8 — pruebas reproducibles y validación pendiente

Consultar `AUDITORIA.md` (paquete de instalación) o `audit/REVIEW_0.10.8.md` (proyecto completo). El ASI de esta revisión está compilado y comprobado fuera del juego. Los resultados de 0.10.7 en `audit/history/REVIEW_0.10.7.md` son históricos.

## Reproducir auditoría

- Sin compilar: `python tools/audit/run_static.py` y `python tests/check_personalization108.py`.
- En el proyecto completo: `python tools/audit/run_delivery_tests.py` y `python tools/audit/run_delivery_tests.py sanitizers`. Compilar con Zig 0.15.2 y comprobar que el ASI coincide con el manifiesto SHA-256 antes de `python tools/audit/verify_release.py`.

## Pruebas específicas 0.10.8 (después de compilar)

1. Conservar el user.ini antiguo con bImages=0, después con bImages=1 y finalmente con el nuevo iImageMode; confirmar precedencia, selección, guardado y reinicio. No sobrescribir la URL principal con user.ini. Probar alternar los tres modos en los nueve idiomas y ambos sentidos.
2. Editar el INI principal `[Images] sCustomImageURL` con una URL pública HTTPS directa (máximo 256 bytes), reiniciar y seleccionar Personalizada. Verificar imagen, ficha del juego al pulsar, privacidad, texto y estilos. Probar URL ausente, inválida o demasiado larga y confirmar la ayuda de INI y la imagen predeterminada. No introducir secretos en la URL. Probar las dos identidades; la aplicación propia en modo original conserva sus recursos de imagen y tooltips.
3. Si Discord devuelve ERROR coincidente con nonce para cualquiera de las dos imágenes externas, verificar el siguiente envío previsto sin URL y mismo ID/limitador. Un timeout no debe activar fallback. Si Discord acepta pero no muestra la imagen, seleccionar Predeterminada; reintentar cambiando de modo y guardando entre cambios o reiniciando.
4. Abrir Extras → Entorno sin DynamicWeatherSeasons.asi, comprobar No detectado y clima bloqueado para activar. Con el ASI cargado, comprobar Detectado y opción disponible. Si el clima estaba activado, puede apagarse aunque falte el proveedor. Comprobar actualización al cambiar estado de carga, solo con el mismo ciclo de 30 s cuando el menú esté abierto o clima activado. Probar los nueve idiomas y la geometría del menú. Detectado no prueba precisión del clima.
5. Con ambos diagnósticos desactivados no debe crearse VicePresence.log. Confirmar que cambiar imagen no llama apply_runtime; la fila del estado del clima no cambia preferencias ni frecuencia. Medir con y sin extras; no atribuir un coste real a resultados estáticos.

## Nuevas regresiones específicas

- Con velocidad/hora/tiempo de conducción activos, dejar variar solamente estos valores: revisar `Discord ACK tipo=numeric intervalo_ms=30000` (o mayor por INI). Cambiar zona/clima/arma/estado de misión/vehículo: comprobar intervalo normal; cambiar personaje, privacidad o modo: comprobar intervalo prioritario. Probar que volver al valor reconocido antes del vencimiento no genera otro envío. No utilizar varios mods de Discord simultáneamente.
- Entrar en un vehículo: al principio no debe aparecer «0 min»; desde el primer minuto completo, la duración debe aparecer si está activada. Verificar agrupación en Ampliada con las opciones existentes de velocidad y tipo de vehículo, los cuatro estilos y nueve idiomas. Sin esas opciones no aparece información adicional.
- Con bPerf activo, `perf closed_keys` informa número de lecturas y duración total/máxima (grupo de una o dos lecturas); `perf geo paths` informa rutas de caché/índice y `perf geo peak` identifica la ruta del máximo local (0 inválida, 1 misma posición, 2 certificada, 3 índice, 4 fuera del mapa), candidatos y alternativas. No atribuir automáticamente un pico al SDK si solo se midió tiempo transcurrido.
- Con nombre de misión activo, `perf mission results` distingue entrada sin referencia, ausencia de referencia, no coincidencia y ambigüedad. Probar misión desde juego libre y activación a mitad de una misión; el segundo caso no debe inventar un título. No se aumenta la frecuencia de consulta. El diagnóstico no incluye nombres privados ni coordenadas.

## Prueba específica: identidad del juego (después de compilar)

1. Desactivar WAiNK y otros Rich Presence para evitar sobrescrituras.
2. Comprobar que ViceHook.log identifica la aplicación 1445160676522856458 y que Discord acepta la actividad. En el log opcional deben aparecer details/state. La URL del logo se comprueba en el paquete JSON y en las pruebas C++; el log de actividad no registra esa URL. Comprueba visualmente la imagen seleccionada. No se enviarán tooltips personalizados en integración.
3. Abrir la misma vista de perfil en Discord de escritorio; pulsar el icono del juego y verificar si abre su ficha. Capturar los renglones visibles con modo Ampliada y los mismos extras seleccionados.
4. Cerrar el juego, cambiar el ID en VicePresence.ini a 1584830952230625523 y conservar el resto de la configuración; reiniciar y repetir. Comparar ambas capturas y los textos exactos de VicePresence.log. La ficha y el número de renglones dependen del cliente, no se garantizan.
5. Probar privacidad, spoilers, desconexión/reconexión y alternar Imagen de Discord. Discord puede mostrar su arte predeterminado cuando se selecciona Predeterminada; ningún dato de partida debe filtrarse.
6. Confirmar autorización de uso de la identidad antes de distribuir públicamente. La compilación no verifica disponibilidad, propiedad ni permiso del ID.

## Pruebas en el juego
Antes de la prueba, comprobar que las dos claves nuevas se guardan y restauran sin activar extras: [Custom] iDistribution (0/1/2) y [General] iMenuScale (0..4).

- Distribución: alternar los cuatro estilos y los tres modos con todos los extras apagados; luego activar clima/hora, nombre de misión, velocidad y otros datos individualmente. Probar privacidad, spoilers, persecución y misiones, caracteres JP/RU y textos largos. Comparar los campos publicados y textos emergentes con la vista previa. No esperar un número fijo de renglones en Discord.
- Interfaz: probar 1280×720, 1920×1080, 2560×1440, 3840×2160, 2560×1080, 3440×1440 y 5120×1440, además de ventana redimensionable. Comprobar los cinco tamaños, el límite de seguridad, la conservación de proporciones, los nueve idiomas y cambios de DPI/ventana/resolución mientras el menú está abierto. El ajuste se actualiza en la siguiente comprobación de 1 s mientras se dibuja. Probar métricas no disponibles y ventana minimizada. Confirmar que no se pierde texto esencial, que los valores no se superponen y que el banner no se deforma.
- Rendimiento: comparar menú cerrado, apertura en frío, navegación y cambio de resolución/tamaño. No considerar los modelos matemáticos de la auditoría como medidas reales. Los costes de getTextWidth y GetClientRect dependen del host y aún no se han medido.
1. Misiones: activar nombre real ANTES de iniciar la misión, permanecer en juego libre hasta una referencia confirmada. Jugar una misión con cinemáticas continuas menores y mayores de 120 s; verificar que el título no se publica antes de validar la bandera. Probar también activación a mitad de misión (debe conservar texto genérico sin baseline), cambios de personaje, fallos y privacidad. No inventar títulos si no hay coincidencia única.
2. Rendimiento de misiones: con bPerf activado, comprobar perf mission sdk_ns, sdk_max_ns, match_ns, match_max_ns, reads, slow, invalid, baselines y confirmed. Confirmar la cadencia de juego libre y el cooldown 60/120/240 s en caso de fallo repetido.
3. Fronteras: Wild Hog Point ↔ Wild Hog Airfield, orilla cercana a Kelly County y Port Gellhorn/Gellhorn. Cruzar lentamente y permanecer inmóvil tras un cambio. Un hold debe durar solo una muestra ambigua; al confirmar la nueva ubicación, el resultado bruto debe prevalecer. No confundir lugar real con centros aproximados. No se solicita coordenada privada ni se registra la posición exacta.
4. Menú: apertura inicial, banner en siguiente frame sin teclas, los siete apartados, scroll, nueve idiomas, cambio de valores, vista previa, descripciones, confirmación de extras, teclas, guardado y cierre. Verificar que la UI permanece visible sin parpadeo.
5. Diagnósticos: bLog y bPerf desactivados de fábrica. Activar solo bPerf y guardar; comprobar creación y las nuevas líneas perf phases y perf peak. Desactivar ambos y comprobar que no se generan nuevas líneas (salvo escrituras previamente en cola). La primera ventana dura 5 s y las siguientes 30 s.
6. Comparar 0.10.5/0.10.6 con los mismos extras, formatos, escenas, duración y estado de diagnósticos; tres sesiones alternadas. Medir mediana, p99, pico y fases de tick, más perf de ViceHook. El presupuesto es cooperativo; la medición no cancela llamadas SDK ya iniciadas. Las fases son tiempos transcurridos, pueden incluir esperas del sistema y preempciones, no son FPS.
7. Repetir pruebas de clima (especialmente chubascos, tormentas y niebla aún no comprobados), actividades dinámicas, privacidad, policía, reconexión, cierre, migración INI. Mantener Dynamic Weather & Seasons separado.

