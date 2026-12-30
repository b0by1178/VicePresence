# VicePresence 0.10.8 — Personalization & Compatibility Update

Actualización acumulativa desde la 0.9.1. Incluye las mejoras finalizadas durante las revisiones de desarrollo intermedias.

## Discord Rich Presence y personalización

- Integración de la identidad del juego por defecto, con la anterior aplicación personalizada disponible mediante el INI principal y reinicio.
- Tres distribuciones independientes de información: **Equilibrada, Ampliada y Adaptativa** (predeterminada), conservando los estilos Clásico, Compacto, Inmersivo y Neutral.
- Mejor priorización de nombres confirmados de misión y nivel de búsqueda; agrupación y eliminación de datos opcionales duplicados según el espacio disponible.
- Agrupación del clima y la hora después de la ubicación cuando las opciones y el espacio lo permiten. Opción para mostrarlos en todos los estilos, símbolos meteorológicos discretos y formato de 12/24 horas.
- Tres modos de imagen: **Original, Predeterminada y Personalizada**, conservando la integración del juego y las preferencias de imagen existentes.
- Imagen personalizada mediante una URL HTTPS pública directa en el INI principal. Validación al cargar la configuración y fallback ante URL ausente, inválida o rechazada. No se añade descarga de imágenes ni cliente HTTP.
- Conservación de los dos campos de texto principales de Discord y sus límites. La información secundaria puede utilizar tooltips compatibles con la aplicación personalizada; Discord controla los renglones y la ficha del juego.

## Menú e interfaz

- Reorganización de los siete apartados de configuración; extras agrupados en vehículo, entorno y personaje/progreso.
- Escala automática y opciones de tamaño 80%, 100%, 120% y 140% para distintas resoluciones; se conservan el banner, la identidad visual y la navegación por teclado.
- Mejoras en la vista previa de actividad, información emergente compatible, ajuste de textos largos y caché de medidas de texto.
- Descripciones breves traducidas, confirmaciones de impacto de extras, indicadores de dependencias y ayuda contextual para URLs de imagen.
- Selector de imagen y nuevo indicador de detección de Dynamic Weather & Seasons de solo lectura con crédito a su creador.
- Caché de filas visibles y vista previa, actualización solo cuando cambia la información relevante y creación diferida del banner a un fotograma sin interacción.
- Se conserva F5 como tecla predeterminada, navegación configurable Backspace/Escape, preferencias de usuario y los nueve idiomas del menú y la actividad: ES, EN, PT, FR, DE, RU, JP, IT y PL.

## Actividades dinámicas e información del juego

- Nuevo extra independiente, desactivado por defecto, de **actividades dinámicas**: caminar, correr/esprintar, nadar, explorar y conducir, disponible en los cuatro estilos y nueve idiomas.
- Se conservan personaje, nivel de búsqueda, estado de misión, vehículo, tiempo de sesión, dinero opcional y controles de privacidad y spoilers.
- Se conservan velocidad y selector km/h/mph, tipo de vehículo, tiempo conduciendo e indicador de arma equipada opcionales.
- Las prioridades existentes de privacidad, misión y búsqueda prevalecen sobre las actividades dinámicas. La actividad desconocida o no confirmada conserva el texto anterior.
- Detección experimental de nombres de misión mediante un catálogo de scripts de solo lectura, con una referencia reciente de juego libre y coincidencia inequívoca. Las versiones incompatibles, coincidencias inciertas o lecturas fallidas conservan el estado genérico u omiten el título.
- Mejor manejo de referencias de misión durante cinemáticas breves e ininterrumpidas, programación de consultas opcionales de scripts y pausas progresivas ante errores o latencia. Eliminadas las consultas periódicas de flujo de historia y suscripciones a eventos de misión.

## Ubicaciones y geografía

- Catálogo geográfico integrado derivado de ViceMenu con atribución MIT: 1,086 registros de origen, 100 etiquetas y 1,072 puntos de búsqueda.
- Formato Ciudad + Zona, manteniendo zona, ciudad y jerarquía.
- Mejor cobertura aproximada mediante índice espacial generado previamente, caché de posiciones certificadas, correcciones locales limitadas y recuperación de áreas terrestres del mismo condado.
- Restauración de las etiquetas diferenciadas Port Gellhorn y Gellhorn; corrección de otros nombres revisados, jerarquías y alternativas de área general sin inventar límites no verificados.
- Mayor estabilidad de ubicaciones y reducción de actualizaciones duplicadas. Las ubicaciones son aproximadas, no polígonos de distritos verificados.

## Compatibilidad con el clima

- Mejora del reconocimiento de familias meteorológicas estacionales (195 hashes candidatos reconocidos), omisión de valores desconocidos y decodificación solo al cambiar el hash original.
- **Se recomienda [Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) para un mejor funcionamiento de la detección del clima; es necesario para activar la función opcional.**
- Detección del módulo instalado por separado al iniciar y actualización bajo demanda con el menú abierto o el clima activo. El menú informa del estado detectado; si falta la dependencia no permite activar el clima. La hora del juego sigue siendo independiente.
- La detección es aproximada: encontrar el módulo no garantiza que se reconozcan todos los estados meteorológicos. No se incluye temperatura ni detección de interiores.
- Agradecimientos a **lagman (kGierek)**, creador de Dynamic Weather & Seasons. No se incluye código ni recursos de ese mod.

## Rendimiento y estabilidad

- Se conserva el presupuesto cooperativo de muestreo de 500 µs y dos espacios de consultas presupuestadas por tick; no se puede interrumpir una consulta del SDK una vez iniciada.
- Muestreo escalonado de movimiento, misión y entorno; muestreo adaptativo, cachés y pausas independientes tras consultas lentas o inválidas.
- Optimización de búsquedas geográficas, comprobaciones de posición, caché de modelos y planificación de tareas; se evitan lecturas innecesarias con funciones desactivadas u ocultas.
- Eliminación de código obsoleto, comparaciones redundantes, componentes sin uso y asignaciones innecesarias. Se conserva la migración de INI antiguos y las funciones existentes.
- Agrupación de estados intermedios, cancelación de cambios revertidos y supresión de actividades idénticas. Los cambios exclusivamente numéricos de velocidad, reloj y tiempo conduciendo esperan al menos 30 segundos; se mantienen los intervalos normales/prioritarios configurados y el límite de frecuencia.
- Los cambios de menú, muestreo y diagnóstico evitan regeneraciones innecesarias de la actividad cuando procede. Se revalida la privacidad antes del envío y se invalidan actividades pendientes desactualizadas.
- No se añaden hilos de trabajo ni dependencias obligatorias. Extras y diagnósticos siguen desactivados por defecto.

## Diagnósticos

- Mejor creación opcional del log, confirmación del guardado de ajustes, reintentos de escritura y almacenamiento temporal limitado; se mantienen los informes durante las esperas de reconexión.
- La medición de rendimiento puede generar VicePresence.log sin activar el registro detallado de actividades. Primer informe a los 5 segundos; siguientes en ventanas de 30 segundos.
- Informes opcionales de fases y picos por tick, excesos de presupuesto, consultas de teclas, coincidencias de misión, resolución geográfica y categorías de confirmaciones de Discord.
- No se crean archivos de diagnóstico nuevos si ambas opciones están desactivadas. Los campos detallados de partida respetan la privacidad.

## Compilación, auditoría y compatibilidad

- Compilación Release para Windows x64 con Zig 0.15.2, C++17 y -O2; sin errores ni advertencias con -Werror.
- 16/16 suites Release, 12/12 ejecuciones seleccionadas de ASan/UBSan/TSan y 19/19 suites estáticas/SDK aprobadas.
- 25,920 actividades anteriores idénticas byte a byte y 12,960 casos de imágenes personalizadas y fallback validados.
- Dos compilaciones limpias independientes generaron el mismo ASI de 1,852,416 bytes; hash y estructura del binario comprobados.
- SHA-256: `24d2ead1e465a3ef64a4f2cd2cf6d0d62ab437f78869d041f0978cddb2b425f8`.
- Compatibilidad probada en juego según el desarrollador: **ViceHook 0.38.0, Darner y Tequila**. No se han verificado otros launchers.
- Las auditorías y comparaciones son pruebas fuera del juego, no mediciones reales de FPS. La precisión de misiones, transiciones del clima y presentación en Discord dependen de la información disponible.
- Se conservan créditos y licencias de terceros (ViceHook/VISE, ViceMenu, nlohmann/json y Dynamic Weather & Seasons).

**Desarrollado por b0by1178.**

---

# VicePresence 0.9.1 — Precision & Privacy Update

- Backspace sustituye a Escape como tecla predeterminada para volver o cancelar. Escape sigue siendo configurable en General → Tecla para volver o mediante [General] iBackKeyVK=27.
- Las dos asignaciones actualizan las indicaciones del menú y la cancelación al capturar teclas. Se conservan las preferencias anteriores, sin consultas adicionales con el menú cerrado.
