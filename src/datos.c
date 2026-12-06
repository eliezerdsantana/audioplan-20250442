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
#include <stdlib.h>
#include <string.h>

/* Abre el archivo de la base y prepara las tablas en una transaccion.
 * Entrada: direccion del puntero de conexion.
 * Retorno: 1 si la preparacion termina correctamente; 0 si falla.
 */
int datos_abrir(sqlite3 **db)
{
    const char *sql =
        "PRAGMA foreign_keys = ON;"
        "BEGIN IMMEDIATE;"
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
        ");"
        "CREATE TABLE IF NOT EXISTS eventos ("
        "id INTEGER PRIMARY KEY CHECK (id > 0),"
        "nombre TEXT NOT NULL CHECK (length(CAST(nombre AS BLOB)) BETWEEN 1 AND 80 "
        "AND length(trim(nombre)) > 0),"
        "fecha TEXT NOT NULL CHECK (length(fecha) = 10 AND "
        "fecha GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]'),"
        "inicio_min INTEGER NOT NULL CHECK (typeof(inicio_min) = 'integer' "
        "AND inicio_min BETWEEN 0 AND 1439),"
        "fin_min INTEGER NOT NULL CHECK (typeof(fin_min) = 'integer' "
        "AND fin_min > inicio_min AND fin_min <= 1439),"
        "consola_id INTEGER NOT NULL REFERENCES equipos(id)"
        ");"
        "CREATE TABLE IF NOT EXISTS reservas ("
        "evento_id INTEGER NOT NULL REFERENCES eventos(id),"
        "equipo_id INTEGER NOT NULL REFERENCES equipos(id),"
        "PRIMARY KEY (evento_id, equipo_id)"
        ");"
        "CREATE TABLE IF NOT EXISTS fuentes ("
        "id INTEGER PRIMARY KEY CHECK (id > 0),"
        "evento_id INTEGER NOT NULL REFERENCES eventos(id),"
        "nombre TEXT NOT NULL CHECK (length(CAST(nombre AS BLOB)) BETWEEN 1 AND 80 "
        "AND length(trim(nombre)) > 0),"
        "requeridos INTEGER NOT NULL CHECK (typeof(requeridos) = 'integer' "
        "AND requeridos BETWEEN 1 AND 64),"
        "UNIQUE (evento_id, id)"
        ");"
        "CREATE TABLE IF NOT EXISTS asignaciones ("
        "evento_id INTEGER NOT NULL,"
        "fuente_id INTEGER NOT NULL,"
        "canal INTEGER NOT NULL CHECK (typeof(canal) = 'integer' AND canal BETWEEN 1 AND 64),"
        "PRIMARY KEY (evento_id, canal),"
        "FOREIGN KEY (evento_id, fuente_id) REFERENCES fuentes(evento_id, id)"
        ");"
        "COMMIT;";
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
        if (!sqlite3_get_autocommit(*db) &&
            sqlite3_exec(*db, "ROLLBACK;", NULL, NULL, NULL) != SQLITE_OK) {
            fprintf(stderr, "No se pudo cancelar la preparacion: %s\n", sqlite3_errmsg(*db));
        }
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

/* Comprueba las reglas y guarda una presentacion con la reserva de su consola.
 * Entrada: conexion abierta y ficha validada.
 * Retorno: 1 despues del COMMIT; 0 si se rechazo o fallo el guardado.
 */
int datos_guardar_evento(sqlite3 *db, const Evento *evento)
{
    const char *consulta =
        "SELECT (SELECT COUNT(*) FROM eventos),"
        "EXISTS(SELECT 1 FROM eventos WHERE id = ?1),"
        "EXISTS(SELECT 1 FROM equipos WHERE id = ?2),"
        "EXISTS(SELECT 1 FROM equipos WHERE id = ?2 AND categoria = 'CONSOLA'),"
        "EXISTS(SELECT 1 FROM equipos WHERE id = ?2 AND activo = 1),"
        "EXISTS(SELECT 1 FROM equipos WHERE id = ?2 AND estado = 'OPERATIVO'),"
        "EXISTS(SELECT 1 FROM reservas r JOIN eventos e ON e.id = r.evento_id "
        "WHERE r.equipo_id = ?2 AND e.fecha = ?3 "
        "AND e.inicio_min < ?5 AND e.fin_min > ?4);";
    const char *insercion =
        "INSERT INTO eventos (id, nombre, fecha, inicio_min, fin_min, consola_id) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6);";
    sqlite3_stmt *sentencia = NULL;
    sqlite3_int64 cantidad;
    int repetido;
    int consola_existe;
    int categoria_correcta;
    int activa;
    int operativa;
    int cruce;
    int codigo;
    const char *motivo = NULL;

    if (evento->id < 1 || evento->consola_id < 1 ||
        !evento_fecha_valida(evento->fecha) || evento->inicio_min < 0 ||
        evento->fin_min <= evento->inicio_min || evento->fin_min > 1439) {
        puts("Los datos de la presentacion no son validos.");
        return 0;
    }

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el guardado de la presentacion");
    }
    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar la comprobacion de la presentacion");
    }
    if (sqlite3_bind_int(sentencia, 1, evento->id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, evento->consola_id) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 3, evento->fecha, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, evento->inicio_min) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 5, evento->fin_min) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar los datos de comprobacion");
    }
    if (sqlite3_step(sentencia) != SQLITE_ROW) {
        return error_guardado(db, sentencia, "comprobar la presentacion");
    }

    cantidad = sqlite3_column_int64(sentencia, 0);
    repetido = sqlite3_column_int(sentencia, 1);
    consola_existe = sqlite3_column_int(sentencia, 2);
    categoria_correcta = sqlite3_column_int(sentencia, 3);
    activa = sqlite3_column_int(sentencia, 4);
    operativa = sqlite3_column_int(sentencia, 5);
    cruce = sqlite3_column_int(sentencia, 6);
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la comprobacion de la presentacion");
    }

    if (repetido) {
        puts("Ese identificador de presentacion ya esta registrado.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (cantidad >= MAX_EVENTOS) {
        printf("Se alcanzo el limite de %d presentaciones.\n", MAX_EVENTOS);
        cancelar_guardado(db, NULL);
        return 0;
    }

    if (!consola_existe) {
        motivo = "No existe un equipo con ese identificador de consola.";
    } else if (!categoria_correcta) {
        motivo = "El equipo elegido no pertenece a la categoria CONSOLA.";
    } else if (!activa) {
        motivo = "La consola elegida esta inactiva.";
    } else if (!operativa) {
        motivo = "La consola elegida no esta en estado OPERATIVO.";
    } else if (cruce) {
        motivo = "La consola ya esta reservada durante ese horario.";
    }
    if (motivo != NULL) {
        puts(motivo);
        cancelar_guardado(db, NULL);
        return 0;
    }

    if (sqlite3_prepare_v2(db, insercion, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar el registro de la presentacion");
    }
    if (sqlite3_bind_int(sentencia, 1, evento->id) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 2, evento->nombre, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 3, evento->fecha, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, evento->inicio_min) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 5, evento->fin_min) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 6, evento->consola_id) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar los datos de la presentacion");
    }
    if (sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "guardar la presentacion");
    }
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar el registro de la presentacion");
    }

    if (sqlite3_prepare_v2(db, "INSERT INTO reservas (evento_id, equipo_id) VALUES (?1, ?2);",
                           -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar la reserva de la consola");
    }
    if (sqlite3_bind_int(sentencia, 1, evento->id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, evento->consola_id) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar los datos de la reserva");
    }
    if (sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "reservar la consola");
    }
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la reserva de la consola");
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar la presentacion y su reserva");
    }
    return 1;
}

/* Lee las presentaciones y el nombre actual de su consola, sin modificar la base.
 * Entrada: conexion, arreglo, capacidad y direccion de la cantidad.
 * Retorno: 1 si se completo; 0 si falla, sin entregar una cantidad parcial.
 */
int datos_cargar_eventos(sqlite3 *db, Evento eventos[], int capacidad, int *cantidad)
{
    const char *sql =
        "SELECT e.id, e.nombre, e.fecha, e.inicio_min, e.fin_min, e.consola_id, c.nombre "
        "FROM eventos e LEFT JOIN equipos c ON c.id = e.consola_id "
        "ORDER BY e.fecha, e.inicio_min, e.id;";
    sqlite3_stmt *sentencia = NULL;
    int leidos = 0;
    int codigo;

    *cantidad = 0;
    if (capacidad <= 0) {
        fputs("No se pudo consultar: la capacidad del arreglo debe ser positiva.\n", stderr);
        return 0;
    }
    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo preparar la consulta de presentaciones: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }

    while ((codigo = sqlite3_step(sentencia)) == SQLITE_ROW) {
        Evento *evento;
        sqlite3_int64 identificador;
        sqlite3_int64 consola;
        sqlite3_int64 inicio;
        sqlite3_int64 fin;

        if (leidos >= capacidad) {
            fprintf(stderr, "El listado supera la capacidad de %d presentaciones.\n", capacidad);
            sqlite3_finalize(sentencia);
            return 0;
        }
        evento = &eventos[leidos];
        identificador = sqlite3_column_int64(sentencia, 0);
        inicio = sqlite3_column_int64(sentencia, 3);
        fin = sqlite3_column_int64(sentencia, 4);
        consola = sqlite3_column_int64(sentencia, 5);
        if (identificador < 1 || identificador > INT_MAX || consola < 1 || consola > INT_MAX ||
            inicio < 0 || fin <= inicio || fin > 1439 ||
            !copiar_texto_consulta(sentencia, 1, evento->nombre, sizeof evento->nombre) ||
            !copiar_texto_consulta(sentencia, 2, evento->fecha, sizeof evento->fecha) ||
            !copiar_texto_consulta(sentencia, 6, evento->consola_nombre, sizeof evento->consola_nombre) ||
            !evento_fecha_valida(evento->fecha)) {
            fputs("No se pudieron cargar las presentaciones: hay datos fuera del formato admitido.\n", stderr);
            sqlite3_finalize(sentencia);
            return 0;
        }

        evento->id = (int)identificador;
        evento->inicio_min = (int)inicio;
        evento->fin_min = (int)fin;
        evento->consola_id = (int)consola;
        leidos++;
    }

    if (codigo != SQLITE_DONE) {
        fprintf(stderr, "No se pudieron leer las presentaciones: %s\n", sqlite3_errmsg(db));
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

/* Valida la presentacion, el identificador y el limite antes de insertar.
 * Entrada: conexion y fuente validada. Retorno: 1 al confirmar; 0 al fallar.
 */
int datos_guardar_fuente(sqlite3 *db, const Fuente *fuente)
{
    const char *consulta =
        "SELECT EXISTS(SELECT 1 FROM eventos WHERE id = ?2),"
        "EXISTS(SELECT 1 FROM fuentes WHERE id = ?1), COUNT(*) "
        "FROM fuentes WHERE evento_id = ?2;";
    const char *insercion =
        "INSERT INTO fuentes (id, evento_id, nombre, requeridos) VALUES (?1, ?2, ?3, ?4);";
    sqlite3_stmt *sentencia = NULL;
    sqlite3_int64 cantidad;
    int existe_evento;
    int repetido;
    int codigo;

    if (fuente->id < 1 || fuente->evento_id < 1 ||
        fuente->requeridos < 1 || fuente->requeridos > 64) {
        puts("Los datos de la fuente no son validos.");
        return 0;
    }
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el registro de la fuente");
    }
    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar la comprobacion de la fuente");
    }
    if (sqlite3_bind_int(sentencia, 1, fuente->id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, fuente->evento_id) != SQLITE_OK) {
        return error_guardado(db, sentencia, "indicar la fuente y su presentacion");
    }
    if (sqlite3_step(sentencia) != SQLITE_ROW) {
        return error_guardado(db, sentencia, "comprobar la fuente");
    }
    existe_evento = sqlite3_column_int(sentencia, 0);
    repetido = sqlite3_column_int(sentencia, 1);
    cantidad = sqlite3_column_int64(sentencia, 2);
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la comprobacion de la fuente");
    }

    if (!existe_evento) {
        puts("No existe una presentacion con ese identificador.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (repetido) {
        puts("Ese identificador de fuente ya esta registrado.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (cantidad >= MAX_FUENTES) {
        printf("Se alcanzo el limite de %d fuentes en esta presentacion.\n", MAX_FUENTES);
        cancelar_guardado(db, NULL);
        return 0;
    }

    if (sqlite3_prepare_v2(db, insercion, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar el registro de la fuente");
    }
    if (sqlite3_bind_int(sentencia, 1, fuente->id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, fuente->evento_id) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 3, fuente->nombre, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, fuente->requeridos) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar los datos de la fuente");
    }
    if (sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "guardar la fuente");
    }
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar el registro de la fuente");
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar el registro de la fuente");
    }
    return 1;
}

/* Consulta primero en un arreglo acotado y entrega solo una copia completa.
 * Una sola sentencia mantiene coherente la lectura de fuentes y asignaciones.
 * Retorno: 1 al terminar; 0 al fallar, sin entregar un resultado parcial.
 */
int datos_cargar_fuentes(sqlite3 *db, int evento_id, Fuente **fuentes, int *cantidad)
{
    const char *sql =
        "SELECT f.id, f.nombre, f.requeridos,"
        "(SELECT COUNT(*) FROM asignaciones a "
        "WHERE a.evento_id = e.id AND a.fuente_id = f.id) "
        "FROM eventos e LEFT JOIN fuentes f ON f.evento_id = e.id "
        "WHERE e.id = ?1;";
    Fuente temporal[MAX_FUENTES];
    sqlite3_stmt *sentencia = NULL;
    int leidos = 0;
    int encontrada = 0;
    int codigo;

    *fuentes = NULL;
    *cantidad = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo preparar la consulta de fuentes: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }
    if (sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK) {
        fprintf(stderr, "No se pudo indicar la presentacion: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }

    while ((codigo = sqlite3_step(sentencia)) == SQLITE_ROW) {
        Fuente *fuente;
        sqlite3_int64 identificador;
        sqlite3_int64 requeridos;
        sqlite3_int64 asignados;

        encontrada = 1;
        if (sqlite3_column_type(sentencia, 0) == SQLITE_NULL) {
            continue;
        }
        if (leidos >= MAX_FUENTES) {
            fputs("El listado supera el limite de fuentes de la presentacion.\n", stderr);
            sqlite3_finalize(sentencia);
            return 0;
        }
        fuente = &temporal[leidos];
        identificador = sqlite3_column_int64(sentencia, 0);
        requeridos = sqlite3_column_int64(sentencia, 2);
        asignados = sqlite3_column_int64(sentencia, 3);
        if (identificador < 1 || identificador > INT_MAX ||
            requeridos < 1 || requeridos > 64 || asignados < 0 || asignados > requeridos ||
            !copiar_texto_consulta(sentencia, 1, fuente->nombre, sizeof fuente->nombre)) {
            fputs("No se pudieron cargar las fuentes: hay datos fuera del formato admitido.\n", stderr);
            sqlite3_finalize(sentencia);
            return 0;
        }
        fuente->id = (int)identificador;
        fuente->evento_id = evento_id;
        fuente->requeridos = (int)requeridos;
        fuente->asignados = (int)asignados;
        leidos++;
    }

    if (codigo != SQLITE_DONE) {
        fprintf(stderr, "No se pudieron leer las fuentes: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(sentencia);
        return 0;
    }
    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        fprintf(stderr, "No se pudo terminar la consulta de fuentes: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    if (!encontrada) {
        puts("No existe una presentacion con ese identificador.");
        return 0;
    }
    if (leidos > 0) {
        *fuentes = malloc((size_t)leidos * sizeof **fuentes);
        if (*fuentes == NULL) {
            fputs("No hay memoria suficiente para consultar las fuentes.\n", stderr);
            return 0;
        }
        memcpy(*fuentes, temporal, (size_t)leidos * sizeof **fuentes);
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
