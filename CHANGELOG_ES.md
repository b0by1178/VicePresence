# VicePresence — Historial de cambios

**Desarrollador: b0by1178** · [English](CHANGELOG.md)

## 0.9.1 — Precision & Privacy Update

### Nuevas funciones y mejoras
- Tecla de retorno y cancelación configurable entre Backspace y Escape (Backspace por defecto).
- Instrucciones de navegación y cancelación al reasignar teclas actualizadas según la opción seleccionada.
- Traducciones de la nueva opción en los nueve idiomas.
- Validación de valores de teclas y compatibilidad con preferencias anteriores.
- Sin consultas adicionales de teclado mientras el menú está cerrado.

### Validación
- Compilación Windows x64 con Zig 0.15.2, cero advertencias y binario reproducible.
- 253.937 comprobaciones de componentes superadas; ASan/UBSan del menú superados.
- Sigue pendiente la validación dentro del juego, Discord y los lanzadores.

## 0.9.0 — Precision & Privacy Update

### Funciones
- Añadidos francés, alemán, ruso, japonés, italiano y polaco; se conservan inglés, español y portugués.
- Idiomas independientes del menú y la actividad de Discord.
- Formatos de ubicación por zona, ciudad y región + zona, puntos aproximados agrupados en una jerarquía e histéresis de salida para reducir cambios de zona.
- Velocidad en km/h o mph.
- Estilos de texto Clásico, Compacto, Inmersivo y Neutral.
- Modos de rendimiento Ultraligero (predeterminado), Equilibrado y Detallado.
- Modo sin spoilers para ocultar personaje/misión, tiempo de sesión opcional en privacidad y tecla de discreción sin asignar por defecto.
- Avisos de impacto en el rendimiento, confirmaciones, estado de confirmación de Discord y textos de menú traducidos y cacheados.

### Rendimiento y compatibilidad
- Conservados los intervalos y hashes nativos predeterminados de 0.8.0.
- Sin llamadas nativas adicionales para formato, idiomas, tecla de discreción o jerarquía de ubicación.
- Los extras permanecen desactivados por defecto; los modos no los activan automáticamente.
- Compatibilidad con preferencias anteriores del INI de usuario.
- Se mantiene el conjunto de ubicaciones aproximadas; no se afirman coordenadas exactas nuevas o temperaturas sin verificar.
- Windows x64 compilado con Zig 0.15.2. Pruebas de componentes, cabeceras SDK y simulaciones fuera del juego.

### Pendiente
- Temperatura real verificada y selector Celsius/Fahrenheit.
- Límites exactos de nuevas zonas, títulos reales de misión e interiores.
- Visualización de japonés y ruso en el overlay y validación real con Discord y el juego.

## 0.8.0 — Extended Experience Update

### Funciones
- Siete categorías de menú, descripciones ES/EN/PT y avisos de extras; se conservan diseño y banner originales.
- Formatos de ubicación/personaje, reinicio de tiempo al guardar, restauración de opciones y privacidad automática.
- Vista previa de actividad e idiomas independientes de interfaz/actividad.
- Seis extras optativos: velocidad/tipo de vehículo, tiempo conduciendo, hora, clima base reconocido e indicador genérico de arma equipada.
- Los nombres reales de misión permanecen desactivados por falta de proveedor fiable documentado en SDK 0.35.0; se conserva el estado genérico en el build compatible.

### Rendimiento y limpieza
- Ruta rápida por vencimientos, sin barrido de tareas ni comparación de snapshots en ticks inactivos.
- Máximo de dos invocaciones nativas por tick, presupuesto cooperativo y consultas compuestas por etapas.
- Caché compartida de identidad/modelo de vehículo, reintentos y comprobación de asiento de conductor.
- Protección adaptativa gradual y suspensión de consultas de misión incompatibles.
- Valores de menú cacheados, menos comprobaciones al abrir, liberación del recurso de banner decodificado al descargar.
- Guardado, serialización y aplicación de preferencias en segundo plano; sin escritura cuando no hay cambios; aviso de fallo.
- UTF-8 estricto, recuperación de IPC y límites de envío preservados, prioridad de limpieza/privacidad.
- Diagnósticos por tarea, P95/P99, ticks activos/inactivos, pérdidas por contención y reportes en segundo plano.
- Tablas de páginas estáticas, buffer de limitación de frecuencia fijo e INI limitado antes de analizarse.
- Retirados restos de tiendas/teléfono/actividades dinámicas y opciones obsoletas; se conserva compatibilidad de migración.

### Compatibilidad
- Sección Extras independiente; los ajustes de velocidad antiguos no habilitan los extras.
- Los campos opcionales completos pueden omitirse si se alcanza el límite de texto de Discord.
- Clima base e indicador genérico de personaje armado/desarmado; sin nombres de arma no verificados.
- Compilado y comprobado fuera del juego; no es una versión estable certificada en GTA VI.

---

**Nota:** El rendimiento y compatibilidad reales dependen del build del juego, lanzador, versión de ViceHook y opciones habilitadas. Las pruebas de componentes y simulaciones no son mediciones de FPS dentro del juego.
