# VicePresence — Precision & Privacy Update

**Versión 0.9.1 · Desarrollado por b0by1178**

[English](README.md) · [Historial de cambios](CHANGELOG_ES.md)

VicePresence es un mod ligero y personalizable de Discord Rich Presence para Grand Theft Auto VI que funciona mediante ViceHook. Se centra en el rendimiento, la privacidad y la simplicidad, con una interfaz de configuración dentro del juego sencilla, elegante y fácil de utilizar.

Este es el **repositorio de distribución**. No incluye el código fuente.

## Descarga

Abre **Releases** en el repositorio y descarga el ZIP de la versión deseada. Para la 0.9.1, descarga `VicePresence_0.9.1.zip`.

## Características

- Discord Rich Presence con reconexión automática y contador de sesión.
- Personaje activo, ubicación aproximada, vehículo y nivel de búsqueda.
- Estados compatibles del juego (menús, carga, cinemáticas y misión genérica en versiones compatibles).
- Dinero total opcional e imágenes estáticas del juego y personajes.
- Interfaz de configuración dentro del juego con vista previa, opciones de visibilidad, descripciones y avisos de rendimiento.
- Formatos de ubicación y personaje, con presentación por zona, ciudad o región + zona.
- Cuatro estilos de texto: Clásico, Compacto, Inmersivo y Neutral.
- Reinicio del contador de sesión y restauración de valores predeterminados.
- Idiomas independientes del menú y la actividad de Discord.
- Teclas personalizables para abrir, volver y alternar discreción.

## Extras opcionales

Todos vienen desactivados por defecto. Actívalos individualmente desde Extras y confirma el aviso de posible impacto en el rendimiento.

| Función | Descripción |
| --- | --- |
| Velocidad | Velocidad aproximada de conducción, en km/h o mph. |
| Tipo de vehículo | Categoría reconocida del vehículo. |
| Tiempo conduciendo | Duración de la sesión actual de conducción. |
| Hora del juego | Horas y minutos dentro del juego. |
| Clima | Condiciones meteorológicas base reconocidas. |
| Arma equipada | Indicador genérico de personaje armado/desarmado. |

Los límites de texto de Discord pueden hacer que algunos datos opcionales se omitan.

## Privacidad

- **Modo privacidad:** oculta detalles de la partida y muestra una actividad general.
- **Privacidad automática:** oculta detalles durante cinemáticas compatibles o cuando el juego deja de estar visible. No es un detector exacto de minimización.
- **Modo sin spoilers:** oculta el personaje y el estado genérico de misión. Otros datos pueden seguir visibles si están habilitados.
- **Tecla de discreción:** atajo opcional F1–F12 para alternar privacidad temporal. Sin asignar por defecto; sin consultas adicionales de teclado mientras no esté asignada. El estado temporal no se guarda.
- **Reloj en privacidad:** permite mantener visible el tiempo de sesión en modo privacidad.

La privacidad manual tiene prioridad sobre la tecla de discreción. Los límites de actualización de Discord pueden retrasar los cambios.

## Rendimiento

Tres modos disponibles:

- **Ultraligero (predeterminado):** prioriza el menor consumo.
- **Equilibrado:** ajusta intervalos para actualizaciones más frecuentes.
- **Detallado:** consultas más frecuentes para quienes prefieren actualizaciones rápidas.

Los modos de rendimiento no activan los extras automáticamente.

VicePresence utiliza muestreo y protección adaptativos, datos almacenados en caché, un máximo de dos invocaciones nativas VISE por tick del plugin y un presupuesto cooperativo predeterminado de 500 microsegundos (0,5 ms). El guardado de configuración y la comunicación IPC con Discord se realizan en segundo plano. El muestreo puede suspenderse cuando Discord está desconectado; la interfaz no se dibuja mientras está cerrada.

El presupuesto no es un máximo garantizado: una llamada nativa ya iniciada no puede interrumpirse y la planificación del juego o el sistema puede aumentar el tiempo. Los FPS y el rendimiento reales dependen del entorno y las opciones activas.

## Idiomas

Inglés (EN), español (ES), portugués (PT), francés (FR), alemán (DE), ruso (RU), japonés (JP), italiano (IT) y polaco (PL). El menú y la actividad de Discord pueden configurarse en idiomas independientes.

## Requisitos

- Grand Theft Auto VI, versión compatible.
- Windows x64.
- ViceHook 0.35.0 (SDK 0.35.0 / VISE ABI 1.1+).
- Discord de escritorio.

## Instalación

1. Asegúrate de instalar ViceHook correctamente y cierra el juego.
2. Extrae el ZIP descargado desde Releases.
3. Copia **VicePresence.asi** y **VicePresence.ini** en la carpeta desde la que tu instalación de ViceHook carga mods ASI.
4. Inicia Discord de escritorio y después el juego.
5. Presiona **F5** para abrir la configuración (si no cambiaste la tecla).

La ruta depende del lanzador y la instalación de ViceHook. En una instalación estándar de Darner, el ejemplo es `%LOCALAPPDATA%\darner\mods`. Si usas Tequila, VODKA, LarpCity u otro lanzador, utiliza la carpeta real de mods de ViceHook de esa instalación; no se presupone que todos usen la misma ruta.

El código fuente completo está disponible en este repositorio para garantizar la transparencia y facilitar su revisión.

## Actualización

Cierra el juego y reemplaza el ASI y el INI existentes por los de la nueva versión. Conserva `VicePresence.user.ini` para mantener tus preferencias. El INI de usuario se crea o actualiza al guardar los ajustes.

Para restablecer las preferencias, utiliza la opción de restaurar valores y guarda.

## Controles predeterminados

| Tecla | Acción |
| --- | --- |
| F5 | Abrir o cerrar la configuración |
| Arriba / Abajo | Navegar |
| Izquierda / Derecha | Cambiar selección o ajuste |
| Enter | Seleccionar o confirmar |
| S | Guardar y cerrar |
| Backspace | Volver o cerrar sin guardar |
| Escape | Tecla alternativa para volver |

Backspace es la opción predeterminada desde 0.9.1. Puedes cambiarla en **General → Tecla para volver**. La selección se aplica al instante mientras editas y se conserva al guardar.

## Configuración

La mayoría de las opciones se ajustan desde la interfaz dentro del juego. Los usuarios avanzados pueden editar `VicePresence.ini` con el juego cerrado. Las preferencias guardadas en `VicePresence.user.ini` tienen prioridad.

En `[General]`, `iBackKeyVK=8` selecciona Backspace y `iBackKeyVK=27` selecciona Escape. F5 es la tecla de apertura predeterminada (`iMenuKeyVK=116`).

El dinero, los extras, la privacidad, la tecla de discreción y los diagnósticos son opcionales. Los extras se distribuyen desactivados y la tecla de discreción sin asignar.

## Novedades de 0.9.1

- Tecla para volver configurable entre Backspace y Escape.
- Backspace por defecto.
- Instrucciones de navegación y cancelación de reasignación actualizadas.
- Traducciones de la nueva opción en los nueve idiomas.
- Conservación de preferencias existentes.
- Sin consultas adicionales de teclado con el menú cerrado.

Consulta el [historial completo](CHANGELOG_ES.md).

## Limitaciones conocidas

- La ubicación es aproximada; los puntos existentes se agruparon y estabilizaron, sin sustituirlos por límites de distritos exactos verificados.
- La detección genérica de misión está limitada a la versión compatible 1.0.2.1.
- No están disponibles los títulos reales de misión, los interiores, la temperatura real ni la selección Celsius/Fahrenheit.
- El clima representa una condición base reconocida, no necesariamente la transición actual.
- Las fuentes japonesas y rusas y la interfaz real todavía necesitan validarse dentro del juego.
- El binario Windows y los componentes se verificaron fuera de GTA VI, ViceHook y Discord. No se certifica aún la estabilidad, compatibilidad con lanzadores ni rendimiento reales.

## Solución de problemas

Si no aparece la actividad, verifica que Discord de escritorio esté abierto y que compartir actividad esté habilitado; comprueba que ViceHook carga ambos archivos desde la carpeta correcta; confirma que VicePresence esté activo y que otro mod no esté sobrescribiendo la actividad.

Para minimizar la carga, utiliza Ultraligero, deja desactivados los extras innecesarios y apaga el diagnóstico cuando no lo necesites.

Para reportar un problema, activa el registro de diagnóstico en Avanzado, reproduce el fallo y proporciona `VicePresence.log` y `ViceHook.log`, junto con la versión del juego, el lanzador, la versión de ViceHook y los extras activos. Revisa que los logs no contengan datos personales antes de publicarlos.

## Validación e integridad

La versión 0.9.1 se compiló para Windows x64 con Zig 0.15.2, sin advertencias. Una segunda compilación en otra carpeta produjo el mismo binario (caché de entorno de compilación compartida). Superó 253.937 comprobaciones de componentes y pruebas específicas de menú con ASan/UBSan. Estas pruebas no incluyen ejecución dentro del juego.

SHA-256 (`VicePresence.asi`):

```
644514f65bcf5bb0919dbce656fa30e315509e9a930c19265ff5d6c6e67c049b
```

## Créditos

**Desarrollador:** b0by1178

Gracias a los desarrolladores de ViceHook y a la comunidad de modding. Los avisos de licencia de dependencias se conservan en `VicePresence.ini`; consulta también los [avisos de terceros](THIRD_PARTY_NOTICES.txt).

VicePresence es una modificación no oficial para la comunidad y no está afiliada a Rockstar Games ni a Discord.

**Creado para jugadores que valoran el rendimiento, la privacidad y la personalización.**
