#ifndef MQTT_H
#define MQTT_H
#include <sqlite3.h>
#include <stddef.h>

/* Escucha cambios de equipo hasta Ctrl+C; vuelve a conectarse si pierde el broker. */
int mqtt_escuchar(sqlite3 *db);
/* Publica el resultado del reporte actual, con QoS 0. */
void mqtt_publicar_montaje(sqlite3 *db);
/* Interpreta exactamente EQUIPO;ID;ESTADO, sin depender de un cero final. */
int mqtt_interpretar_aviso(const void *mensaje, size_t longitud, int *id, char estado[20]);

#endif
