# VicePresence — Discord Rich Presence avanzado y ligero
### v0.10.8 · Personalization & Compatibility Update

**Por b0by1178** · Windows x64 · ViceHook / VISE

VicePresence es un plugin ligero y personalizable de Discord Rich Presence para GTA VI. Muestra tu personaje, actividad y ubicación en Discord con una interfaz sencilla, elegante y fácil de usar dentro del juego. Los extras están desactivados por defecto para que cada usuario decida qué información compartir.

El código fuente completo del plugin está disponible en este repositorio para transparencia y revisión. Descarga el paquete compilado desde **Releases**.

[English](README.md) · [Changelog ES](CHANGELOG_ES.md) · [Changelog EN](CHANGELOG.md) · [Referencia técnica](TECHNICAL_REFERENCE.md) · [Auditoría](audit/REVIEW_0.10.8.md)

## Características

- Personaje, ubicación, nivel de búsqueda, estado de misión, vehículo y tiempo de sesión.
- Estilos Clásico, Compacto, Inmersivo y Neutral; distribuciones Equilibrada, Ampliada y Adaptativa.
- Ubicación en formato zona, ciudad, jerarquía o ciudad + zona.
- Imagen original, predeterminada de Discord o personalizada mediante URL HTTPS pública.
- Extras opcionales: actividades dinámicas, velocidad y unidades, tipo de vehículo, tiempo conduciendo, hora del juego, símbolos de clima, indicador de arma y nombre experimental de misión.
- Integración opcional de clima con Dynamic Weather & Seasons, con indicador de detección del mod independiente.
- Privacidad, privacidad automática, protección de spoilers, tecla opcional de discreción y reinicio del contador.
- Nueve idiomas: ES, EN, PT, FR, DE, RU, JP, IT y PL.
- Menú adaptativo con vista previa, descripciones breves, tamaño configurable y aviso de rendimiento para extras.

Los extras y diagnósticos están desactivados de fábrica. Discord decide cómo muestra las líneas, imágenes y ficha del juego. Las ubicaciones son aproximadas y el nombre de misión y clima dependen de la información disponible. No incluye temperatura ni detección de interiores.

## Compatibilidad probada

Probado en el juego por el desarrollador con **ViceHook 0.38.0** en **Darner y Tequila**. No se han verificado otras configuraciones, incluidos Vodka y Larp City.

## Instalación

1. Instala una versión compatible de ViceHook en tu launcher y cierra el juego.
2. Descarga el ZIP del release y copia **VicePresence.asi** y **VicePresence.ini**, desde su carpeta `mods`, al directorio donde ViceHook carga tus ASI. Ejemplo de Darner: `%LOCALAPPDATA%\darner\mods`. Tequila, Vodka y Larp City pueden utilizar rutas diferentes; usa la carpeta real de mods de tu instalación.
3. Conserva `VicePresence.user.ini` si quieres mantener tus preferencias. Haz una copia de seguridad de los archivos antiguos.
4. Abre Discord e inicia el juego. F5 abre el menú por defecto, flechas navegan, Enter confirma, S guarda y Backspace vuelve (Escape es configurable).

Evita usar dos plugins de Rich Presence al mismo tiempo. Se recomienda [Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons), de **lagman (kGierek)**, para mejorar la detección del clima; solo es necesario para activar esa función opcional. Instálalo por separado. El menú indica si se detecta.

## Imagen personalizada

En el INI principal, configura `[Images] sCustomImageURL` con una URL HTTPS pública directa de una imagen que tengas permiso para utilizar. Reinicia el juego y selecciona **Presencia de Discord → Imagen de Discord → Personalizada**. Guarda los cambios. Si la URL es inválida, está vacía o es rechazada, se recurre a la imagen predeterminada; Discord puede decidir no mostrar una URL válida. VicePresence no descarga la imagen.

## Compilación y auditoría

Usa Zig 0.15.2 para Windows x64 y ejecuta:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

El resultado es `dist/VicePresence.asi`. Consulta [PRUEBAS.md](PRUEBAS.md), [la auditoría](audit/REVIEW_0.10.8.md) y [la referencia técnica](TECHNICAL_REFERENCE.md).

- 16/16 suites Release.
- 12/12 ejecuciones de sanitizadores seleccionadas.
- 19/19 suites estáticas/SDK.
- 25,920 casos de actividad idénticos y 12,960 casos de imagen personalizada y fallback.
- Dos compilaciones limpias idénticas.

Verificaciones fuera del juego, no mediciones reales de FPS ni garantías de compatibilidad con todos los launchers. SDK de ViceHook 0.35.0 y comprobación adicional de exportaciones de la DLL 0.36.0.

## Créditos

VicePresence por **b0by1178**. Agradecimientos a ViceHook/VISE, a los datos geográficos y de historia de ViceMenu, a nlohmann/json y a lagman (kGierek), creador de Dynamic Weather & Seasons. Consulta [third_party](third_party/), [sdk](sdk/) y [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Proyecto comunitario no oficial, sin afiliación con Rockstar Games, Discord ni los launchers.
