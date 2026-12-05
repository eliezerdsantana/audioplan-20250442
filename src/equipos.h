#ifndef EQUIPOS_H
#define EQUIPOS_H

#include <sqlite3.h>

#define MAX_EQUIPOS 100

/* Agrupa los datos de un equipo del catalogo. */
typedef struct {
    int id;
    char nombre[81];
    char categoria[20];
    int canales;
    char estado[20];
    int activo;
} Equipo;

/* Solicita los datos y guarda el equipo en la conexion recibida.
 * Retorno: ninguno; vuelve al menu al terminar.
 */
void registrar_equipo(sqlite3 *db);

#endif