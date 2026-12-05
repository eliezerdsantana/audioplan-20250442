/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "datos.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Abre el archivo de la base y crea la tabla si todavia no existe.
 * Entrada: direccion del puntero de conexion.
 * Retorno: 1 si la preparacion termina correctamente; 0 si falla.
 */
int datos_abrir(sqlite3 **db)
{
    const char *sql =
        "PRAGMA foreign_keys = ON;"
        "CREATE TABLE IF NOT EXISTS equipos ("
        "id INTEGER PRIMARY KEY CHECK (id > 0),"
        "nombre TEXT NOT NULL CHECK (length(CAST(nombre AS BLOB)) BETWEEN 1 AND 80 "
        "AND length(trim(nombre)) > 0),"
        "categoria TEXT NOT NULL CHECK (categoria IN "
        "('CONSOLA','MICROFONO','DI','INSTRUMENTO','OTRO')),"
        "canales INTEGER NOT NULL CHECK (typeof(canales) = 'integer' AND ("
        "(categoria = 'CONSOLA' AND canales BETWEEN 1 AND 64) OR "
        "(categoria <> 'CONSOLA' AND canales = 0))),"
        "estado TEXT NOT NULL CHECK (estado IN "
        "('OPERATIVO','REVISION','FUERA_SERVICIO')),"
        "activo INTEGER NOT NULL DEFAULT 1 CHECK (activo IN (0,1))"
        ");";
    char *error = NULL;
    int codigo;

    *db = NULL;
    codigo = sqlite3_open("audioplan.db", db);
    if (codigo != SQLITE_OK) {
        fprintf(stderr, "No se pudo abrir audioplan.db: %s\n",
                *db != NULL ? sqlite3_errmsg(*db) : sqlite3_errstr(codigo));
        sqlite3_close(*db);
        *db = NULL;
        return 0;
    }

    codigo = sqlite3_busy_timeout(*db, 2000);
    if (codigo == SQLITE_OK) {
        codigo = sqlite3_exec(*db, sql, NULL, NULL, &error);
    }
    if (codigo != SQLITE_OK) {
        fprintf(stderr, "No se pudo preparar el catalogo: %s\n",
                error != NULL ? error : sqlite3_errmsg(*db));
        sqlite3_free(error);
        sqlite3_close(*db);
        *db = NULL;
        return 0;
    }

    sqlite3_free(error);
    return 1;
}

/* Libera la sentencia y cancela el guardado si la transaccion sigue abierta.
 * Entrada: conexion y sentencia en uso, que puede ser NULL.
 * Retorno: ninguno; informa si no consigue cancelar la transaccion.
 */
static void cancelar_guardado(sqlite3 *db, sqlite3_stmt *sentencia)
{
    sqlite3_finalize(sentencia);
    if (!sqlite3_get_autocommit(db) &&
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo cancelar el guardado: %s\n", sqlite3_errmsg(db));
    }
}

/* Informa un error de SQLite antes de liberar los recursos del guardado.
 * Entrada: conexion, sentencia en uso y descripcion de la accion que fallo.
 * Retorno: 0, para comunicar el fallo a la funcion que inicio el registro.
 */
static int error_guardado(sqlite3 *db, sqlite3_stmt *sentencia, const char *accion)
{
    fprintf(stderr, "No se pudo %s: %s\n", accion, sqlite3_errmsg(db));
    cancelar_guardado(db, sentencia);
    return 0;
}

/* Guarda una ficha validada y confirma todos los pasos en una transaccion.
 * Entrada: conexion abierta y direccion del equipo que se quiere registrar.
 * Retorno: 1 si se confirmo; 0 si el registro se rechazo o fallo.
 */
int datos_guardar_equipo(sqlite3 *db, const Equipo *equipo)
{
    const char *consulta =
        "SELECT COUNT(*), EXISTS(SELECT 1 FROM equipos WHERE id = ?1) "
        "FROM equipos;";
    const char *insercion =
        "INSERT INTO equipos (id, nombre, categoria, canales, estado, activo) "
        "VALUES (?1, ?2, ?3, ?4, ?5, 1);";
    sqlite3_stmt *sentencia = NULL;
    sqlite3_int64 cantidad;
    int existe;
    int codigo;

    /* Reserva la escritura antes de comprobar el identificador y el limite. */
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el guardado");
    }

    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar la comprobacion del catalogo");
    }
    if (sqlite3_bind_int(sentencia, 1, equipo->id) != SQLITE_OK) {
        return error_guardado(db, sentencia, "indicar el identificador a comprobar");
    }
    if (sqlite3_step(sentencia) != SQLITE_ROW) {
        return error_guardado(db, sentencia, "comprobar el catalogo");
    }

    cantidad = sqlite3_column_int64(sentencia, 0);
    existe = sqlite3_column_int(sentencia, 1);
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la comprobacion del catalogo");
    }

    if (existe) {
        puts("Ese identificador ya esta registrado.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (cantidad >= MAX_EQUIPOS) {
        printf("Se alcanzo el limite de %d equipos.\n", MAX_EQUIPOS);
        cancelar_guardado(db, NULL);
        return 0;
    }

    if (sqlite3_prepare_v2(db, insercion, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar el registro");
    }

    /* Asocia los datos con parametros, sin mezclarlos con el texto SQL. */
    if (sqlite3_bind_int(sentencia, 1, equipo->id) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 2, equipo->nombre, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 3, equipo->categoria, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, equipo->canales) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 5, equipo->estado, -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar los datos del equipo");
    }
    if (sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "guardar el equipo");
    }

    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar el registro");
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar el guardado");
    }
    return 1;
}

/* Copia el texto de una columna despues de comprobar que cabe completo.
 * Entrada: fila actual de la consulta, columna, destino y capacidad en bytes.
 * Retorno: 1 si se copio; 0 si falta el texto, no cabe o contiene un cero interno.
 */
static int copiar_texto_consulta(sqlite3_stmt *sentencia, int columna,
                                char *destino, size_t capacidad)
{
    const unsigned char *texto = sqlite3_column_text(sentencia, columna);
    int longitud;

    if (texto == NULL) {
        return 0;
    }
    longitud = sqlite3_column_bytes(sentencia, columna);
    if ((size_t)longitud >= capacidad ||
        strlen((const char *)texto) != (size_t)longitud) {
        return 0;
    }

    strcpy(destino, (const char *)texto);
    return 1;
}

/* Lee todas las fichas en un arreglo sin modificar los registros de la base.
 * Entrada: conexion abierta, arreglo, capacidad y direccion de la cantidad.
 * Retorno: 1 si se completo; 0 si falla. No entrega una cantidad parcial.
 */
int datos_cargar_equipos(sqlite3 *db, Equipo equipos[], int capacidad, int *cantidad)
{
    const char *sql =
        "SELECT id, nombre, categoria, canales, estado, activo "
        "FROM equipos ORDER BY id;";
    sqlite3_stmt *sentencia = NULL;
    int leidos = 0;
    int codigo;

    *cantidad = 0;
    if (capacidad <= 0) {
        fputs("No se pudo consultar: la capacidad del arreglo debe ser positiva.\n", stderr);
        return 0;
    }

    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo preparar la consulta de equipos: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }

    while ((codigo = sqlite3_step(sentencia)) == SQLITE_ROW) {
        Equipo *equipo;
        sqlite3_int64 identificador;

        if (leidos >= capacidad) {
            fprintf(stderr, "El catalogo supera la capacidad de %d equipos.\n", capacidad);
            sqlite3_finalize(sentencia);
            return 0;
        }

        equipo = &equipos[leidos];
        identificador = sqlite3_column_int64(sentencia, 0);
        if (identificador < 1 || identificador > INT_MAX ||
            !copiar_texto_consulta(sentencia, 1, equipo->nombre, sizeof equipo->nombre) ||
            !copiar_texto_consulta(sentencia, 2, equipo->categoria, sizeof equipo->categoria) ||
            !copiar_texto_consulta(sentencia, 4, equipo->estado, sizeof equipo->estado)) {
            fputs("No se pudo cargar el catalogo: hay datos fuera del formato admitido.\n", stderr);
            sqlite3_finalize(sentencia);
            return 0;
        }

        equipo->id = (int)identificador;
        equipo->canales = sqlite3_column_int(sentencia, 3);
        equipo->activo = sqlite3_column_int(sentencia, 5);
        leidos++;
    }

    if (codigo != SQLITE_DONE) {
        fprintf(stderr, "No se pudo leer el catalogo: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }
    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        fprintf(stderr, "No se pudo terminar la consulta: %s\n", sqlite3_errmsg(db));
        return 0;
    }

    *cantidad = leidos;
    return 1;
}

/* Cierra la conexion recibida.
 * Retorno: 1 si se cerro correctamente; 0 si ocurre un error.
 */
int datos_cerrar(sqlite3 *db)
{
    int codigo = sqlite3_close(db);
    if (codigo != SQLITE_OK) {
        fprintf(stderr, "No se pudo cerrar la base: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    return 1;
}
