# Casos de prueba de AudioPlan

Esta lista especifica las entradas y el resultado esperado. No presupone que todas las pruebas se ejecutaron en cada entorno. Documentar las pruebas de la computadora de demostración al realizarlas.

| Caso | Entrada o acción | Resultado esperado |
|---|---|---|
| Registro | ID existente, nombre vacío o capacidad fuera de 1 a 64 | Rechaza sin modificar ficha |
| Consulta | Buscar ID válido y desconocido; listar por nombre | Ficha correcta, aviso si no existe, orden alfabético |
| Horarios | Dos eventos en el mismo día con una consola y horas coincidentes | Rechaza segunda reserva |
| Límite horario | Un evento termina a la misma hora que empieza otro | Permite reservar |
| Asignación | Voz 1 canal, teclado 2 canales; consola de 8 | 3 asignados y 5 libres |
| Canal repetido | Intentar usar canal 1 ya asignado | Rechaza sin mover el canal anterior |
| Cambio de consola | Reducir a una capacidad menor al máximo canal ocupado | Rechaza |
| Reserva adicional | Equipo reservado en otra presentación coincidente | Rechaza la reserva |
| Estado | Equipo reservado en FUERA_SERVICIO o inactivo | Reporte muestra conflicto, conserva reserva |
| Archivo | Exportar reporte y reabrir AudioPlan | Archivo y datos persistentes |
| GET válido | Servidor normal y menú de importación | HTTP 200; tres equipos importados |
| GET inválido | Servidor con --csv-invalido | Catálogo anterior intacto |
| GET incompatible | Servidor con --csv-conflicto y consola 70 con canal mayor a 1 ocupado | Importación cancelada completamente |
| POST temporal | Servidor con --fallar-una-vez; enviar reporte | HTTP 503; revisión pendiente |
| Reintentar | Mismo ID luego de la espera | HTTP 200; misma revisión enviada |
| POST sin servidor | Detener servidor y enviar revisión | Transferencia falla; pendiente conservado |
| MQTT publicación | Suscribir a audioplan/montajes y publicar estado del montaje | Mensaje MONTAJE;ID;ESTADO |
| MQTT aviso | Publicar EQUIPO;70;FUERA_SERVICIO con equipo 70 existente | Estado y aviso registrados; montaje informa problema |
| MQTT duplicado | Repetir el aviso anterior | No registra una segunda fila |
| MQTT inválido | ID 0 o inexistente, estado desconocido, tópico incorrecto | No cambia SQLite |
| MQTT reconexión | Detener y recuperar broker durante escucha | Suscripción recuperada |
| MQTT cierre | Ctrl+C en la escucha | Libera cliente y cierra SQLite |

## Resultados documentados durante el desarrollo

- En Windows se comprobó la importación real HTTP (200), el error temporal simulado (503), el reintento con el mismo ID y revisión y la consulta del estado ENVIADO.
- En el entorno de revisión Linux se comprobó el módulo HTTP con libcurl y SQLite, incluidos CSV inválido, conflicto de actualización, servidor ausente y persistencia.
- En Windows se comprobó la comunicación MQTT con un broker Mosquitto real, incluyendo recepción de avisos, publicación de montajes, actualización de estados y reconexión.
- En Ubuntu se comprobó mediante GitHub Actions la compilación sin advertencias, el inicio del programa, la creación de la base de datos SQLite y el cierre correcto.
