# VicePresence 0.10.6 — auditoría final del código fuente y binario

Autor del proyecto: b0by1178. Base comparada: el checkpoint de integración del juego 0.10.6 posterior a la 0.10.5. Candidato compilado y verificado fuera del juego. El paquete de instalación contiene solamente el ASI/INI necesarios bajo mods, junto a documentación y licencias.

## Evidencia de la versión anterior y prioridades

El log anterior aportado por el usuario (0.10.5) registró 12 662 ticks durante aproximadamente 455 s, media ponderada de 6,81 µs por tick, cinco ticks por encima de 0,5 ms y pico de 903,5 µs. Una resolución geográfica alcanzó 890,3 µs de tiempo transcurrido; hubo un pico de aproximadamente 508 µs en la fase de menú cerrado. La consulta directa de misión en juego libre fue corta en las muestras analizadas (máximo SDK 12,2 µs, tarea 15,8 µs), pero no había una detección de misión activa que demostrara el nombre real. No puede determinarse si los picos proceden de la propia función, paginación, el host, planificación del sistema o interrupción del hilo. No son resultados de 0.10.6 ni una medición de FPS.

El otro mod, WAiNK, registró textos de 98 y 101 bytes en sus dos campos principales durante una sesión real con la identidad del juego. No se añadieron campos de texto inexistentes ni saltos de línea forzados. La integración usa el ID ya seleccionado en el checkpoint y omite recursos gráficos de aplicaciones ajenas. Discord controla cómo presenta el perfil y cómo envuelve el texto. Debe validarse el número de renglones, interacción con el icono y autorización de uso del identificador antes de publicar.

## Hallazgos y correcciones

| Hallazgo | Corrección | Verificación pendiente |
|---|---|---|
| JSON se regeneraba al cambiar muestras aun si el limitador bloqueaba el envío. | Conservar último input filtrado; regenerar solo cuando el limitador permite actualizar. Cancelar si vuelve al input confirmado. Comparar JSON y esperar ACK como antes. | Medir CPU/asignaciones del worker y envíos reales. |
| Hora, velocidad y minutos cambiaban con frecuencia. | Umbral de 30 s exclusivamente para deriva numérica visible; usa el máximo si el intervalo normal configurado es mayor. Cambios estructurales conservan su intervalo normal; los prioritarios conservan 4 s mínimos. Ventana 5/20 intacta. | Comprobar latencia y reconexión en Discord. |
| Duración de conducción podía mostrar 0 min; datos de vehículo podían quedar separados de su frase. | Normalizar duración cero/negativa como oculta; mostrar minutos completos cuando sean positivos. Distribución ampliada intenta anexar los extras existentes junto a la frase del vehículo, dentro de 128 bytes. | Probar todos los estilos/idiomas y vista real. |
| Se repetían validación, cálculo de desplazamiento y distancia de retención en resolución geográfica. | Integrar la comprobación adaptativa dentro de la resolución; reutilizar movimiento y distancia de retención. No modificar índice, coordenadas, jerarquía, etiquetas, correcciones, radios o límites. | Medir rendimiento en rutas y transiciones. |
| Los picos de menú cerrado no tenían desglose de lectura de teclas. | Medir solo con bPerf y registrar lecturas/tiempo total/máximo del grupo. Mantener las mismas teclas y el sondeo por tick para no perder pulsaciones breves. | Medir con ViceHook instalado; no confundir tiempo transcurrido con CPU exclusiva. |
| Los picos de mapa no distinguían la ruta de resolución. | Registrar contadores de ruta y candidatos/alternativas de la resolución más lenta; sin nuevas consultas. | Comparar trayectorias y capturar picos reales. |
| Los nombres de misión no confirmados no tenían motivo diagnóstico suficiente. | Contabilizar entrada sin baseline, referencia no disponible, no coincidencia y ambigüedad en las mismas consultas. No fabricar nombres ni aumentar frecuencia. | Probar misiones activas con un baseline de juego libre válido. |

Se conservan los cuatro estilos base byte a byte, tres distribuciones, nueve idiomas, menú escalable, descripciones, aviso de coste, teclas, configuración, guardado, privacidad, persecución, clima opcional, actividades dinámicas, misiones genéricas, nombres de misión opcionales, ubicaciones y formato ciudad + zona. Exclusiones pedidas: no se introdujo nueva detección de vehículos ni emisoras. Los extras y ambos diagnósticos siguen apagados por defecto. No se añaden callbacks, hilos, dependencias, importaciones del SDK ni consultas nativas. 31 archivos de producción/datos/SDK iguales al checkpoint (manifiesto de hashes). No se elimina ninguna funcionalidad esencial; se elimina el helper de estacionariedad redundante, sustituido por el cálculo integrado.

## Resultados de auditoría estática

- 18/18 suites Python/estáticas/SDK, con logs de cada suite y resumen actual.
- 21/21 guardas adicionales de 0.10.6, incluyendo modelo independiente de 20 combinaciones de intervalos, 61 muestras de coalescencia y 20 028 casos de equivalencia de desplazamiento.
- 34/34 guardas de presentación; 60 casos matemáticos de geometría del menú y 75 de capacidad UTF-8. 27/27 guardas de precisión y rendimiento; 11/11 identidades de integración.
- 88 claves INI coherentes con código y menú; valores activos iguales al checkpoint. Catálogo de 100 etiquetas, 1 072 anclas, máximo 18 candidatos de cuadrícula y 15 candidatos alternativos. Catálogo, generadores, reparaciones, muestras y pruebas del índice conservados.
- El SDK estático comprueba 29 nativas según el log de verify_sdk.py. Los sitios de llamada y exportaciones del menú no cambiaron en la comparación de fuentes.
- Nuevos casos C++ añadidos a las suites de eficiencia, diagnóstico, misiones, geografía y presentación, ejecutados en las suites Release y seleccionados para sanitizers. Los guardas históricos de hashes de los archivos modificados se actualizaron al código revisado; conservamos las huellas de catálogo, estilo base, scheduler, ciclo de vida, assets y 31 archivos intactos. Ver los logs de diferencias y los guardas semánticos específicos para los cambios.

## Compilación y pruebas ejecutadas

- Zig 0.15.2, x86_64-windows-gnu, C++17, -shared -O2 -s -Wall -Wextra -Werror. Dos compilaciones con cachés independientes; la segunda desde el ZIP de fuentes original extraído en una ubicación distinta. Ambas terminaron sin avisos ni errores y coinciden byte a byte. No se modificó el C++ de producción tras la auditoría del borrador.
- VicePresence.asi: 1 842 688 bytes; SHA-256 `57ea36f2cbc428cd9970360afebae7938d1019a54d75fde42302ae020f4b507c`. En 0.10.5 medía 1 832 448 bytes (+10 240 bytes; tamaño en disco, no memoria de ejecución).
- PE32+ x86-64 DLL con ASLR/NX; dos exportaciones vise_plugin_init y vise_plugin_shutdown. Importa KERNEL32 y componentes del CRT universal. Incluye versión 0.10.6, Game Integration Update y autor b0by1178. No se firmó digitalmente.
- 16/16 suites Release C++; 12/12 ejecuciones de sanitizers seleccionadas (10 ASan+UBSan, 2 TSan). 18/18 suites estáticas/SDK incluso después de compilar. Los registros por suite están en audit/tests y audit/sanitizers. ASan se ejecutó con detect_leaks=0 (no LeakSanitizer); los sanitizers prueban los componentes C++ en Linux, no el ASI de Windows.
- La DLL ViceHook 0.38.0 proporcionada por el usuario coincide con su manifiesto de instalación (SHA-256 89b513c2fdaa6e4a1632a5340db2f8309a53c61a458447e35f874f2c0eb50ffa). Las 24 exportaciones consultadas existen en esa DLL y coinciden con los parámetros declarados en el SDK 0.35.0. Verificación estática, no garantiza carga ni ABI de ejecución.
- Comparación diferencial compilada: 81 920 muestras en cinco rutas, salida exacta coincidente (etiqueta, distancia y razón cruda/visible, ancla, indicador de caché, estabilización y estacionariedad). Cubre coordenadas inválidas, fronteras y movimiento, sin usar el juego.

## Microbenchmark geográfico (sintético)

Cinco rondas alternadas, Linux g++ -O2, 1 048 576 consultas por escenario y ronda. Mediana en nanosegundos por consulta. La referencia es la resolución previa a optimizar 0.10.6 (misma lógica geográfica de 0.10.5). Solo se prueba el resolver, no el host ni los ticks del juego.

| Escenario | Antes | 0.10.6 |
|---|---:|---:|
| Posición fija | 6,773 | 5,849 |
| Movimiento local | 15,362 | 17,761 |
| Saltos entre anclas | 35,551 | 34,276 |
| Cuadrícula aleatoria | 43,561 | 38,491 |
| Fronteras/coordenadas inválidas | 20,025 | 17,177 |

Cuatro de cinco escenarios tienen una mediana inferior; el movimiento local aumenta aprox. 2,4 ns. Se conserva la implementación por menor trabajo redundante y equivalencia de resultados, sin afirmar una mejora universal. Los tiempos de nanosegundos están sujetos a variación del entorno y no predicen FPS. Ver CSV y resúmenes en audit/build.

## Limitaciones y siguiente paso
No se ejecutó el ASI ni se abrió GTA VI, ViceHook o Discord. No se afirma un ahorro de FPS ni de tiempo por tick medido dentro del juego. No se ejecutó build.ps1 bajo Windows PowerShell; la línea Zig equivalente se comprobó en Linux. El plazo mínimo adicional para valores puramente numéricos puede mostrar información con más demora que antes, especialmente con intervalos configurados más altos o límites de Discord. La instrumentación opt-in agrega medición y formateo; el estado predeterminado no mide esas etapas. El nombre real de misión sigue siendo experimental y depende de la referencia y correspondencia única. La integración del juego no garantiza más filas ni acceso a ficha del juego; requiere validación real y confirmar permiso de publicación. Mantener el candidato privado para pruebas hasta confirmar el permiso o usar el ID propio. Seguir PRUEBAS.md y comparar 0.10.5/0.10.6 en condiciones idénticas.
