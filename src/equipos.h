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

/* Muestra las fichas guardadas, ordenadas por identificador.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al menu.
 */
void consultar_equipos(sqlite3 *db);

/* Operaciones de consulta y actualizacion del catalogo. */
void editar_equipo(sqlite3 *db);
void cambiar_estado_equipo(sqlite3 *db);
void cambiar_activo_equipo(sqlite3 *db);
void buscar_equipo(sqlite3 *db);
void consultar_equipos_por_nombre(sqlite3 *db);

#endif
