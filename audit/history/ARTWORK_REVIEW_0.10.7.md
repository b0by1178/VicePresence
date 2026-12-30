# VicePresence 0.10.7 — Game Artwork Update / Auditoría de fuentes previa a compilar

**Registro histórico del borrador.** Los resultados posteriores de la compilación y las pruebas están en `REVIEW_0.10.7.md`.

Autor del proyecto: b0by1178. Base: 0.10.6 compilada y auditada. El código de producción de la nueva versión no se ha compilado ni se han ejecutado pruebas C++.

## Imagen exacta

Se consultaron los metadatos públicos de la aplicación anterior de VicePresence (1584830952230625523). La respuesta identifica el recurso logo_gta6_discord_1024, ID 1584832279912644658. La URL PNG verificada del CDN de Discord es:

https://cdn.discordapp.com/app-assets/1584830952230625523/1584832279912644658.png

HTTP/2 200, image/png, 43762 bytes. No se descarga la imagen al juego ni se copia a este proyecto. Ver previous_logo_metadata.json y artwork_cdn_verification.log. Discord documenta imágenes referenciadas por URL en Rich Presence (Social SDK); esto no demuestra que nuestro SET_ACTIVITY directo acepte o renderice la URL. Hay que validarlo con el cliente del usuario.

## Cambios y límites

- Se conserva el ID integrado del juego 1445160676522856458 y su alternativa manual propia. No se añade large_url, state_url, details_url ni un enlace que cambie la acción al pulsar la imagen. La ficha y el número de líneas siguen dependiendo del cliente de Discord.
- Presencia de Discord → Imagen de Discord reutiliza RImages/ShowImages: Anterior o Predeterminada en modo integrado; Personalizada o Predeterminada en la aplicación propia. Nueve idiomas, descripciones breves, misma lógica de guardado. bImages=1 por defecto; bImages=0 existente prevalece.
- En integración se emite solamente assets.large_image con la URL fija si la opción está activa. No se envían claves pertenecientes a otra aplicación ni retratos ni información de partida en tooltips. El logotipo estático no contiene datos de la sesión, ni en privacidad. Con opción apagada, no se envía assets. La representación de Discord predeterminada sigue dependiendo del cliente.
- El camino normal de la aplicación propia conserva sLarge, imágenes de personaje y tooltips existentes.
- Si el RPC recibe ERROR asociado al nonce de una actualización que llevaba el URL, el worker marca rechazo una vez, invalida el resultado a renderizar y vuelve al ciclo normal. El siguiente intento usa el snapshot/configuración actuales, mantiene revisión/privacidad y el limitador (4 s urgente, 15 s normal, 30 s numérico, cinco cada 20 s). No se reintenta inmediatamente ni cambia el ID. Fallos de conexión o tiempos de espera normales no activan esta supresión. El siguiente ERROR sin logo seguirá la reconexión anterior.
- Supresión persistente durante reconexiones ordinarias; el usuario puede guardar Predeterminada, esperar a que se aplique y volver a guardar Anterior. Reiniciar el mod también la reinicia. Una excepción que recree toda la sesión del worker restablece el indicador. Si Discord devuelve ACK pero no dibuja la imagen, el plugin no puede detectar el resultado visual: elegir Predeterminada manualmente. Una devolución ERROR no siempre demuestra que el problema sea específicamente la imagen.
- Excluir ShowImages de la comparación de ajustes del muestreador: guardar el selector modifica únicamente la configuración visual. Se reutilizan las comparaciones, debounce, rate limiter, mailbox y caché existentes. Sin nuevos archivos descargados, consultas nativas, dependencias HTTP, hilos, temporizadores de consulta ni trabajo periódico de imagen en el tick del juego. La etiqueta del menú se calcula en el refresco interactivo existente. El coste esperado por actualización elegible es una referencia breve en JSON y su tratamiento por Discord, no una medición de CPU/FPS.

## Auditoría estática completada

- 19/19 suites estáticas/SDK, incluidas 16/16 comprobaciones específicas de imagen (24 casos de modelo de identidad/imagen/privacidad y ocho transiciones de fallback).
- 88 claves y todos los valores activos del INI anteriores intactos; 0 inconsistencias. Se actualizan comentarios y versión. Todos los extras y diagnósticos apagados por defecto, como en 0.10.6.
- 34 archivos de producción/datos/SDK/art/dependencias byte a byte idénticos a 0.10.6 (manifiesto). Solo core.hpp, plugin.cpp, settings.hpp y menu.hpp cambian. Los ocho segmentos verificados incluyen on_tick, apply_runtime, activity_text, ActivityFilter, preferencias/serialización/migración y páginas. Ubicaciones, misión, actividades dinámicas, clima, prioridades, formatos, límites y menú adaptativo intactos.
- Se preparan regresiones C++ actualizadas para actualizaciones rechazadas, imagen activa/desactivada, privacidad, identidad propia, 9 idiomas × 4 estilos × 3 distribuciones, y selección del menú. No se ejecutaron.
- Los resultados compilados históricos de 0.10.6 se conservan como referencia únicamente en REVIEW_0.10.6.md. No corresponden a esta versión.

Pendiente: compilar 0.10.7, ejecutar Release y sanitizers, probar logotipo y ficha con Discord real y verificar el funcionamiento en el juego. No se ha confirmado permiso para publicar usando la identidad del juego; conservar el borrador para prueba privada hasta aclararlo. No se incluye ASI ni binario de versiones anteriores.
