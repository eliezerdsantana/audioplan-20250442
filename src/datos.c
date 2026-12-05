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
