/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "datos.h"
#include <stdio.h>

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
