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
        "CREATE TABLE IF NOT EXISTS envios_http ("
        "id INTEGER PRIMARY KEY, evento_id INTEGER NOT NULL REFERENCES eventos(id),"
        "revision INTEGER NOT NULL, requeridos INTEGER NOT NULL, asignados INTEGER NOT NULL,"
        "capacidad INTEGER NOT NULL, conflictos INTEGER NOT NULL, completo INTEGER NOT NULL,"
        "confirmado INTEGER NOT NULL DEFAULT 0 CHECK(confirmado IN (0,1)),"
        "reintento_en INTEGER NOT NULL DEFAULT 0,"
        "creado TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, UNIQUE(evento_id,revision)"
        ");"
        "CREATE TABLE IF NOT EXISTS avisos_mqtt ("
        "id INTEGER PRIMARY KEY, equipo_id INTEGER NOT NULL REFERENCES equipos(id),"
        "anterior TEXT NOT NULL, estado TEXT NOT NULL,"
        "recibido TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP"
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

/* Finaliza una actualizacion y confirma solo si se encontro el equipo. */
static int confirmar_actualizacion_equipo(sqlite3 *db, sqlite3_stmt *sentencia)
{
    int modificados = sqlite3_changes(db);

    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la actualizacion del equipo");
    }
    if (modificados != 1) {
        puts("No existe un equipo con ese identificador.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar la actualizacion del equipo");
    }
    return 1;
}

/* Comprueba el efecto de los cambios sobre las reservas y canales existentes. */
int datos_editar_equipo(sqlite3 *db, const Equipo *equipo)
{
    const char *consulta =
        "SELECT categoria, EXISTS(SELECT 1 FROM reservas WHERE equipo_id=?1),"
        "COALESCE((SELECT MAX(a.canal) FROM asignaciones a "
        "JOIN eventos e ON e.id=a.evento_id WHERE e.consola_id=?1),0) "
        "FROM equipos WHERE id=?1;";
    const char *actualizacion =
        "UPDATE equipos SET nombre=?1, categoria=?2, canales=?3 WHERE id=?4;";
    sqlite3_stmt *sentencia = NULL;
    char categoria[20];
    int reservado;
    int ultimo_canal;
    int codigo;

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar la edicion del equipo");
    }
    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, equipo->id) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar la comprobacion del equipo");
    }
    codigo = sqlite3_step(sentencia);
    if (codigo == SQLITE_DONE) {
        puts("No existe un equipo con ese identificador.");
        cancelar_guardado(db, sentencia);
        return 0;
    }
    if (codigo != SQLITE_ROW ||
        !copiar_texto_consulta(sentencia, 0, categoria, sizeof categoria)) {
        return error_guardado(db, sentencia, "comprobar la ficha del equipo");
    }
    reservado = sqlite3_column_int(sentencia, 1);
    ultimo_canal = sqlite3_column_int(sentencia, 2);
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la comprobacion del equipo");
    }

    if (reservado && strcmp(categoria, equipo->categoria) != 0) {
        puts("No se puede cambiar la categoria de un equipo con reservas.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (equipo->canales < ultimo_canal) {
        printf("No se puede reducir la capacidad: el canal %d esta asignado.\n", ultimo_canal);
        cancelar_guardado(db, NULL);
        return 0;
    }

    if (sqlite3_prepare_v2(db, actualizacion, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 1, equipo->nombre, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 2, equipo->categoria, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 3, equipo->canales) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, equipo->id) != SQLITE_OK ||
        sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "actualizar la ficha del equipo");
    }
    return confirmar_actualizacion_equipo(db, sentencia);
}

/* Cambia un solo campo de disponibilidad; los demas datos no se modifican.
 * Un estado NULL indica que se cambiara la marca de activo.
 */
static int actualizar_disponibilidad(sqlite3 *db, int id, const char *estado, int activo)
{
    const char *sql = estado != NULL
        ? "UPDATE equipos SET estado=?1 WHERE id=?2;"
        : "UPDATE equipos SET activo=?1 WHERE id=?2;";
    sqlite3_stmt *sentencia = NULL;
    int codigo;

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el cambio de disponibilidad");
    }
    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK) {
        return error_guardado(db, sentencia, "preparar el cambio de disponibilidad");
    }
    codigo = estado != NULL
        ? sqlite3_bind_text(sentencia, 1, estado, -1, SQLITE_TRANSIENT)
        : sqlite3_bind_int(sentencia, 1, activo);
    if (codigo != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, id) != SQLITE_OK ||
        sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "cambiar la disponibilidad");
    }
    return confirmar_actualizacion_equipo(db, sentencia);
}

int datos_cambiar_estado_equipo(sqlite3 *db, int id, const char *estado)
{
    if (estado == NULL || (strcmp(estado, "OPERATIVO") != 0 &&
        strcmp(estado, "REVISION") != 0 && strcmp(estado, "FUERA_SERVICIO") != 0)) {
        puts("Estado no valido.");
        return 0;
    }
    return actualizar_disponibilidad(db, id, estado, 0);
}

int datos_cambiar_activo_equipo(sqlite3 *db, int id, int activo)
{
    if (activo != 0 && activo != 1) {
        puts("Marca de activo no valida.");
        return 0;
    }
    return actualizar_disponibilidad(db, id, NULL, activo);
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

/* Busca un equipo por ID en el arreglo ordenado que entrega la consulta. */
static int buscar_equipo_ordenado(const Equipo equipos[], int cantidad, int id)
{
    int izquierda = 0;
    int derecha = cantidad - 1;

    while (izquierda <= derecha) {
        int medio = izquierda + (derecha - izquierda) / 2;

        if (equipos[medio].id == id) {
            return medio;
        }
        if (equipos[medio].id < id) {
            izquierda = medio + 1;
        } else {
            derecha = medio - 1;
        }
    }
    return -1;
}

/* Reutiliza la busqueda binaria sobre el catalogo ordenado por ID. */
int datos_buscar_equipo(sqlite3 *db, int id, Equipo *equipo)
{
    Equipo equipos[MAX_EQUIPOS];
    int cantidad = 0;
    int posicion;

    if (!datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        return 0;
    }
    posicion = buscar_equipo_ordenado(equipos, cantidad, id);
    if (posicion < 0) {
        puts("No existe un equipo con ese identificador.");
        return 0;
    }
    *equipo = equipos[posicion];
    return 1;
}

/* Descarta una carga incompleta y cancela solo la transaccion que ella inicio. */
static int descartar_carga_montaje(sqlite3 *db, sqlite3_stmt *sentencia,
                                 Montaje *montaje, int propia, const char *motivo)
{
    if (motivo != NULL) {
        fprintf(stderr, "%s\n", motivo);
    }
    sqlite3_finalize(sentencia);
    if (propia && !sqlite3_get_autocommit(db) &&
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo cancelar la consulta del montaje: %s\n", sqlite3_errmsg(db));
    }
    montaje_liberar(montaje);
    return 0;
}

/* Lee una instantanea de presentacion, consola, fuentes y asignaciones.
 * Reutiliza la transaccion del llamador si ya hay una; nunca inicia otra dentro.
 */
int datos_cargar_montaje(sqlite3 *db, int evento_id, Montaje *montaje)
{
    Evento eventos[MAX_EVENTOS];
    Equipo equipos[MAX_EQUIPOS];
    sqlite3_stmt *sentencia = NULL;
    int propia = sqlite3_get_autocommit(db);
    int cantidad = 0;
    int encontrada = 0;
    int posicion;
    int codigo;

    *montaje = (Montaje){0};
    if (propia && sqlite3_exec(db, "BEGIN;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo iniciar la consulta del montaje: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    if (!datos_cargar_eventos(db, eventos, MAX_EVENTOS, &cantidad)) {
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    for (int i = 0; i < cantidad; i++) {
        if (eventos[i].id == evento_id) {
            montaje->evento = eventos[i];
            encontrada = 1;
            break;
        }
    }
    if (!encontrada) {
        puts("No existe una presentacion con ese identificador.");
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    if (!datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    posicion = buscar_equipo_ordenado(equipos, cantidad, montaje->evento.consola_id);
    if (posicion < 0 || strcmp(equipos[posicion].categoria, "CONSOLA") != 0 ||
        equipos[posicion].canales < 1 || equipos[posicion].canales > MAX_CANALES) {
        return descartar_carga_montaje(db, NULL, montaje, propia,
                                     "La consola del montaje no tiene datos validos.");
    }
    montaje->consola = equipos[posicion];
    if (!datos_cargar_fuentes(db, evento_id, &montaje->fuentes, &montaje->cantidad)) {
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    montaje_ordenar_fuentes(montaje->fuentes, montaje->cantidad);

    if (sqlite3_prepare_v2(db, "SELECT fuente_id, canal FROM asignaciones WHERE evento_id=?1;",
                           -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK) {
        fprintf(stderr, "No se pudo preparar la distribucion: %s\n", sqlite3_errmsg(db));
        return descartar_carga_montaje(db, sentencia, montaje, propia, NULL);
    }
    while ((codigo = sqlite3_step(sentencia)) == SQLITE_ROW) {
        sqlite3_int64 fuente_id = sqlite3_column_int64(sentencia, 0);
        sqlite3_int64 canal = sqlite3_column_int64(sentencia, 1);
        int fila;

        if (fuente_id < 1 || fuente_id > INT_MAX ||
            canal < 1 || canal > montaje->consola.canales) {
            return descartar_carga_montaje(db, sentencia, montaje, propia,
                                         "Hay asignaciones fuera del formato o capacidad del montaje.");
        }
        fila = montaje_buscar_fuente(montaje, (int)fuente_id);
        if (fila < 0 || montaje_suma_columna(montaje, (int)canal) != 0) {
            return descartar_carga_montaje(db, sentencia, montaje, propia,
                                         "Hay asignaciones repetidas o fuentes de otra presentacion.");
        }
        montaje->matriz[fila][(int)canal - 1] = 1;
    }
    if (codigo != SQLITE_DONE) {
        fprintf(stderr, "No se pudo leer la distribucion: %s\n", sqlite3_errmsg(db));
        return descartar_carga_montaje(db, sentencia, montaje, propia, NULL);
    }
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        fprintf(stderr, "No se pudo terminar la distribucion: %s\n", sqlite3_errmsg(db));
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    for (int fila = 0; fila < montaje->cantidad; fila++) {
        int suma = montaje_suma_fila(montaje, fila);

        if (suma != montaje->fuentes[fila].asignados || suma > montaje->fuentes[fila].requeridos) {
            return descartar_carga_montaje(db, NULL, montaje, propia,
                                         "La distribucion no coincide con las necesidades de las fuentes.");
        }
    }
    if (propia && sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo terminar la consulta del montaje: %s\n", sqlite3_errmsg(db));
        return descartar_carga_montaje(db, NULL, montaje, propia, NULL);
    }
    return 1;
}

/* Cancela un cambio rechazado y libera la instantanea que se uso al validar. */
static int rechazar_cambio(sqlite3 *db, Montaje *montaje, const char *motivo)
{
    puts(motivo);
    montaje_liberar(montaje);
    cancelar_guardado(db, NULL);
    return 0;
}

/* Informa un fallo SQL y libera la instantanea antes de cancelar la escritura. */
static int error_cambio(sqlite3 *db, sqlite3_stmt *sentencia,
                        Montaje *montaje, const char *accion)
{
    montaje_liberar(montaje);
    return error_guardado(db, sentencia, accion);
}

/* Confirma el cambio solo despues de finalizar su sentencia correctamente. */
static int confirmar_cambio(sqlite3 *db, sqlite3_stmt *sentencia, Montaje *montaje)
{
    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        return error_cambio(db, NULL, montaje, "terminar el cambio del montaje");
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_cambio(db, NULL, montaje, "confirmar el cambio del montaje");
    }
    montaje_liberar(montaje);
    return 1;
}

#define ASIGNAR_CANAL 1
#define CAMBIAR_CANAL 2
#define RETIRAR_CANAL 3

/* Centraliza las reglas comunes de las tres operaciones sobre asignaciones. */
static int modificar_asignacion(sqlite3 *db, int evento_id, int fuente_id,
                                int actual, int nuevo, int operacion)
{
    Montaje montaje = {0};
    sqlite3_stmt *sentencia = NULL;
    const char *sql;
    int fila;

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el cambio del montaje");
    }
    if (!datos_cargar_montaje(db, evento_id, &montaje)) {
        cancelar_guardado(db, NULL);
        return 0;
    }
    fila = montaje_buscar_fuente(&montaje, fuente_id);
    if (fila < 0) {
        return rechazar_cambio(db, &montaje, "La fuente no pertenece a esta presentacion.");
    }
    if (operacion != RETIRAR_CANAL && (!montaje.consola.activo ||
        strcmp(montaje.consola.estado, "OPERATIVO") != 0)) {
        return rechazar_cambio(db, &montaje, "La consola no esta activa y operativa.");
    }
    if (operacion != ASIGNAR_CANAL && (actual < 1 || actual > montaje.consola.canales ||
        montaje.matriz[fila][actual - 1] == 0)) {
        return rechazar_cambio(db, &montaje, "Ese canal no esta asignado a la fuente indicada.");
    }
    if (operacion != RETIRAR_CANAL) {
        if (nuevo < 1 || nuevo > montaje.consola.canales) {
            return rechazar_cambio(db, &montaje, "El canal esta fuera de la capacidad de la consola.");
        }
        if (operacion == CAMBIAR_CANAL && actual == nuevo) {
            return rechazar_cambio(db, &montaje, "La asignacion ya utiliza ese canal.");
        }
        if (montaje_suma_columna(&montaje, nuevo) != 0) {
            return rechazar_cambio(db, &montaje, "Ese canal ya esta asignado en esta presentacion.");
        }
        if (operacion == ASIGNAR_CANAL &&
            montaje_suma_fila(&montaje, fila) >= montaje.fuentes[fila].requeridos) {
            return rechazar_cambio(db, &montaje, "La fuente ya tiene todos los canales que requiere.");
        }
    }

    if (operacion == ASIGNAR_CANAL) {
        sql = "INSERT INTO asignaciones (evento_id, fuente_id, canal) VALUES (?1, ?2, ?3);";
    } else if (operacion == CAMBIAR_CANAL) {
        sql = "UPDATE asignaciones SET canal=?3 WHERE evento_id=?1 AND fuente_id=?2 AND canal=?4;";
    } else {
        sql = "DELETE FROM asignaciones WHERE evento_id=?1 AND fuente_id=?2 AND canal=?3;";
    }
    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, fuente_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 3, operacion == RETIRAR_CANAL ? actual : nuevo) != SQLITE_OK ||
        (operacion == CAMBIAR_CANAL && sqlite3_bind_int(sentencia, 4, actual) != SQLITE_OK)) {
        return error_cambio(db, sentencia, &montaje, "preparar la asignacion");
    }
    if (sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_cambio(db, sentencia, &montaje, "guardar la asignacion");
    }
    if (sqlite3_changes(db) != 1) {
        sqlite3_finalize(sentencia);
        return rechazar_cambio(db, &montaje, "La asignacion no se modifico; se conserva la distribucion anterior.");
    }
    return confirmar_cambio(db, sentencia, &montaje);
}

/* Crea una asignacion sin ocupar un canal repetido ni exceder la demanda. */
int datos_asignar_canal(sqlite3 *db, int evento_id, int fuente_id, int canal)
{
    return modificar_asignacion(db, evento_id, fuente_id, 0, canal, ASIGNAR_CANAL);
}

/* Sustituye el canal dentro de la misma transaccion que comprueba su destino. */
int datos_cambiar_canal(sqlite3 *db, int evento_id, int fuente_id, int actual, int nuevo)
{
    return modificar_asignacion(db, evento_id, fuente_id, actual, nuevo, CAMBIAR_CANAL);
}

/* Permite retirar una conexion incluso si su consola dejo de estar operativa. */
int datos_retirar_canal(sqlite3 *db, int evento_id, int fuente_id, int canal)
{
    return modificar_asignacion(db, evento_id, fuente_id, canal, 0, RETIRAR_CANAL);
}

/* Cambia la consola y sus reservas juntas, manteniendo los canales compatibles. */
int datos_cambiar_consola(sqlite3 *db, int evento_id, int consola_id)
{
    const char *consulta =
        "SELECT EXISTS(SELECT 1 FROM reservas r JOIN eventos e ON e.id=r.evento_id "
        "WHERE r.equipo_id=?1 AND e.id<>?2 AND e.fecha=?3 "
        "AND e.inicio_min<?5 AND e.fin_min>?4);";
    const char *operaciones[3] = {
        "UPDATE eventos SET consola_id=?1 WHERE id=?2;",
        "INSERT INTO reservas (evento_id,equipo_id) VALUES (?1,?2) "
        "ON CONFLICT(evento_id,equipo_id) DO NOTHING;",
        "DELETE FROM reservas WHERE evento_id=?1 AND equipo_id=?2;"
    };
    Montaje montaje = {0};
    Equipo equipos[MAX_EQUIPOS];
    sqlite3_stmt *sentencia = NULL;
    int cantidad = 0;
    int posicion;
    int cruce;
    int codigo;
    int parametros[3][2];

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el cambio de consola");
    }
    if (!datos_cargar_montaje(db, evento_id, &montaje)) {
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (consola_id == montaje.consola.id) {
        return rechazar_cambio(db, &montaje, "La presentacion ya utiliza esa consola.");
    }
    if (!datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        montaje_liberar(&montaje);
        cancelar_guardado(db, NULL);
        return 0;
    }
    posicion = buscar_equipo_ordenado(equipos, cantidad, consola_id);
    if (posicion < 0 || !equipos[posicion].activo ||
        strcmp(equipos[posicion].categoria, "CONSOLA") != 0 ||
        strcmp(equipos[posicion].estado, "OPERATIVO") != 0 ||
        equipos[posicion].canales < 1 || equipos[posicion].canales > MAX_CANALES) {
        return rechazar_cambio(db, &montaje, "La consola nueva no existe o no esta activa y operativa.");
    }
    for (int canal = equipos[posicion].canales + 1; canal <= montaje.consola.canales; canal++) {
        if (montaje_suma_columna(&montaje, canal) != 0) {
            return rechazar_cambio(db, &montaje, "Hay canales asignados que no caben en la consola nueva.");
        }
    }
    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, consola_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, evento_id) != SQLITE_OK ||
        sqlite3_bind_text(sentencia, 3, montaje.evento.fecha, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 4, montaje.evento.inicio_min) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 5, montaje.evento.fin_min) != SQLITE_OK) {
        return error_cambio(db, sentencia, &montaje, "comprobar la reserva de la consola nueva");
    }
    if (sqlite3_step(sentencia) != SQLITE_ROW) {
        return error_cambio(db, sentencia, &montaje, "consultar las reservas de la consola nueva");
    }
    cruce = sqlite3_column_int(sentencia, 0);
    codigo = sqlite3_finalize(sentencia);
    sentencia = NULL;
    if (codigo != SQLITE_OK) {
        return error_cambio(db, NULL, &montaje, "terminar la comprobacion de reservas");
    }
    if (cruce) {
        return rechazar_cambio(db, &montaje, "La consola nueva ya esta reservada durante ese horario.");
    }

    parametros[0][0] = consola_id;
    parametros[0][1] = evento_id;
    parametros[1][0] = evento_id;
    parametros[1][1] = consola_id;
    parametros[2][0] = evento_id;
    parametros[2][1] = montaje.consola.id;
    for (int paso = 0; paso < 3; paso++) {
        if (sqlite3_prepare_v2(db, operaciones[paso], -1, &sentencia, NULL) != SQLITE_OK ||
            sqlite3_bind_int(sentencia, 1, parametros[paso][0]) != SQLITE_OK ||
            sqlite3_bind_int(sentencia, 2, parametros[paso][1]) != SQLITE_OK) {
            return error_cambio(db, sentencia, &montaje, "preparar el cambio de consola y sus reservas");
        }
        if (sqlite3_step(sentencia) != SQLITE_DONE) {
            return error_cambio(db, sentencia, &montaje, "cambiar la consola y sus reservas");
        }
        if (paso == 0 && sqlite3_changes(db) != 1) {
            sqlite3_finalize(sentencia);
            return rechazar_cambio(db, &montaje, "No se cambio la consola; se conserva el montaje anterior.");
        }
        codigo = sqlite3_finalize(sentencia);
        sentencia = NULL;
        if (codigo != SQLITE_OK) {
            return error_cambio(db, NULL, &montaje, "terminar el cambio de consola y sus reservas");
        }
    }
    return confirmar_cambio(db, NULL, &montaje);
}

/* Comprueba existencia, disponibilidad y horarios dentro de una transaccion. */
int datos_reservar_equipo(sqlite3 *db, int evento_id, int equipo_id)
{
    const char *consulta =
        "SELECT EXISTS(SELECT 1 FROM eventos WHERE id=?1),"
        "EXISTS(SELECT 1 FROM equipos WHERE id=?2),"
        "EXISTS(SELECT 1 FROM equipos WHERE id=?2 AND activo=1 AND estado='OPERATIVO'),"
        "EXISTS(SELECT 1 FROM reservas WHERE evento_id=?1 AND equipo_id=?2),"
        "EXISTS(SELECT 1 FROM reservas r JOIN eventos ocupado ON ocupado.id=r.evento_id "
        "JOIN eventos actual ON actual.id=?1 "
        "WHERE r.equipo_id=?2 AND ocupado.id<>actual.id AND ocupado.fecha=actual.fecha "
        "AND ocupado.inicio_min<actual.fin_min AND ocupado.fin_min>actual.inicio_min);";
    sqlite3_stmt *sentencia = NULL;
    const char *motivo = NULL;

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar la reserva");
    }
    if (sqlite3_prepare_v2(db, consulta, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, equipo_id) != SQLITE_OK ||
        sqlite3_step(sentencia) != SQLITE_ROW) {
        return error_guardado(db, sentencia, "comprobar el equipo y el horario");
    }
    if (!sqlite3_column_int(sentencia, 0)) {
        motivo = "La presentacion no existe.";
    } else if (!sqlite3_column_int(sentencia, 1)) {
        motivo = "El equipo no existe.";
    } else if (sqlite3_column_int(sentencia, 3)) {
        motivo = "El equipo ya esta reservado para esta presentacion.";
    } else if (!sqlite3_column_int(sentencia, 2)) {
        motivo = "El equipo no esta activo y operativo.";
    } else if (sqlite3_column_int(sentencia, 4)) {
        motivo = "El equipo ya esta reservado en un horario coincidente.";
    }
    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar la comprobacion de la reserva");
    }
    sentencia = NULL;
    if (motivo != NULL) {
        puts(motivo);
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (sqlite3_prepare_v2(db, "INSERT INTO reservas(evento_id,equipo_id) VALUES(?1,?2);",
                           -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, equipo_id) != SQLITE_OK ||
        sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "guardar la reserva");
    }
    if (sqlite3_finalize(sentencia) != SQLITE_OK ||
        sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar la reserva");
    }
    return 1;
}

/* Retira una reserva adicional; la consola principal se cambia por otra opcion. */
int datos_retirar_reserva(sqlite3 *db, int evento_id, int equipo_id)
{
    const char *sql = "DELETE FROM reservas WHERE evento_id=?1 AND equipo_id=?2 "
                      "AND equipo_id<>(SELECT consola_id FROM eventos WHERE id=?1);";
    sqlite3_stmt *sentencia = NULL;
    int cambios;

    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar el retiro de reserva");
    }
    if (sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 2, equipo_id) != SQLITE_OK ||
        sqlite3_step(sentencia) != SQLITE_DONE) {
        return error_guardado(db, sentencia, "retirar la reserva");
    }
    cambios = sqlite3_changes(db);
    if (sqlite3_finalize(sentencia) != SQLITE_OK) {
        return error_guardado(db, NULL, "terminar el retiro de reserva");
    }
    if (cambios != 1) {
        puts("La reserva no existe o corresponde a la consola principal.");
        cancelar_guardado(db, NULL);
        return 0;
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar el retiro de reserva");
    }
    return 1;
}

/* Lee las reservas y comprueba solapamientos aun si el equipo cambio despues. */
int datos_cargar_reservas(sqlite3 *db, int evento_id, Reserva reservas[],
                         int capacidad, int *cantidad)
{
    const char *sql =
        "SELECT q.id,q.nombre,q.categoria,q.canales,q.estado,q.activo,"
        "EXISTS(SELECT 1 FROM reservas otra JOIN eventos ocupado ON ocupado.id=otra.evento_id "
        "WHERE otra.equipo_id=q.id AND ocupado.id<>actual.id AND ocupado.fecha=actual.fecha "
        "AND ocupado.inicio_min<actual.fin_min AND ocupado.fin_min>actual.inicio_min) "
        "FROM reservas r JOIN equipos q ON q.id=r.equipo_id "
        "JOIN eventos actual ON actual.id=r.evento_id WHERE r.evento_id=?1 ORDER BY q.id;";
    sqlite3_stmt *sentencia = NULL;
    int leidos = 0;
    int codigo;
    *cantidad = 0;

    if (capacidad < 1 || sqlite3_prepare_v2(db, sql, -1, &sentencia, NULL) != SQLITE_OK ||
        sqlite3_bind_int(sentencia, 1, evento_id) != SQLITE_OK) {
        goto error;
    }
    while ((codigo = sqlite3_step(sentencia)) == SQLITE_ROW) {
        Equipo *q;
        sqlite3_int64 id = sqlite3_column_int64(sentencia, 0);

        if (leidos >= capacidad || id < 1 || id > INT_MAX) {
            goto error;
        }
        q = &reservas[leidos].equipo;
        if (!copiar_texto_consulta(sentencia, 1, q->nombre, sizeof q->nombre) ||
            !copiar_texto_consulta(sentencia, 2, q->categoria, sizeof q->categoria) ||
            !copiar_texto_consulta(sentencia, 4, q->estado, sizeof q->estado)) {
            goto error;
        }
        q->id = (int)id;
        q->canales = sqlite3_column_int(sentencia, 3);
        q->activo = sqlite3_column_int(sentencia, 5);
        reservas[leidos].cruce = sqlite3_column_int(sentencia, 6);
        leidos++;
    }
    if (codigo != SQLITE_DONE) {
        goto error;
    }
    codigo = sqlite3_finalize(sentencia);
    if (codigo != SQLITE_OK) {
        fprintf(stderr, "No se pudo terminar la consulta de reservas: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    *cantidad = leidos;
    return 1;
error:
    fprintf(stderr, "No se pudieron cargar las reservas: %s\n", sqlite3_errmsg(db));
    sqlite3_finalize(sentencia);
    return 0;
}

/* Aplica todo el CSV o ninguno de sus cambios. El ID no cambia y se conserva activo. */
int datos_importar_catalogo(sqlite3 *db, const Equipo equipos[], int cantidad)
{
    const char *consulta =
        "SELECT (SELECT COUNT(*) FROM equipos),"
        "(SELECT categoria FROM equipos WHERE id=?1),"
        "(SELECT estado FROM equipos WHERE id=?1),"
        "EXISTS(SELECT 1 FROM reservas WHERE equipo_id=?1),"
        "COALESCE((SELECT MAX(a.canal) FROM asignaciones a JOIN eventos e ON e.id=a.evento_id "
        "WHERE e.consola_id=?1),0);";
    const char *sql =
        "INSERT INTO equipos(id,nombre,categoria,canales,estado,activo) VALUES(?1,?2,?3,?4,?5,1) "
        "ON CONFLICT(id) DO UPDATE SET nombre=excluded.nombre,categoria=excluded.categoria,"
        "canales=excluded.canales,estado=excluded.estado;";
    sqlite3_stmt *s = NULL;

    if (cantidad < 1 || cantidad > MAX_EQUIPOS) {
        puts("Cantidad del catalogo no valida.");
        return 0;
    }
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar importacion");
    }
    for (int i = 0; i < cantidad; i++) {
        const Equipo *e = &equipos[i];
        int existe, reservado, total, ultimo;
        char categoria[20] = {0}, estado[20] = {0};
        if (sqlite3_prepare_v2(db, consulta, -1, &s, NULL) != SQLITE_OK ||
            sqlite3_bind_int(s, 1, e->id) != SQLITE_OK || sqlite3_step(s) != SQLITE_ROW) {
            return error_guardado(db, s, "consultar el catalogo para importar");
        }
        total = sqlite3_column_int(s, 0);
        existe = sqlite3_column_type(s, 1) != SQLITE_NULL;
        reservado = sqlite3_column_int(s, 3);
        ultimo = sqlite3_column_int(s, 4);
        if (existe && (!copiar_texto_consulta(s, 1, categoria, sizeof categoria) ||
                       !copiar_texto_consulta(s, 2, estado, sizeof estado))) {
            return error_guardado(db, s, "leer datos del equipo");
        }
        if (sqlite3_finalize(s) != SQLITE_OK) {
            return error_guardado(db, NULL, "terminar comprobacion");
        }
        s = NULL;
        if ((!existe && total >= MAX_EQUIPOS) || e->canales < ultimo ||
            (reservado && (strcmp(categoria, e->categoria) != 0 ||
             (strcmp(estado, e->estado) != 0 && strcmp(e->estado, "OPERATIVO") != 0)))) {
            printf("Importacion cancelada: equipo %d requiere revision por limite o reservas.\n", e->id);
            cancelar_guardado(db, NULL);
            return 0;
        }
        if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK ||
            sqlite3_bind_int(s, 1, e->id) != SQLITE_OK ||
            sqlite3_bind_text(s, 2, e->nombre, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_bind_text(s, 3, e->categoria, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_bind_int(s, 4, e->canales) != SQLITE_OK ||
            sqlite3_bind_text(s, 5, e->estado, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_step(s) != SQLITE_DONE) {
            return error_guardado(db, s, "importar equipo");
        }
        if (sqlite3_finalize(s) != SQLITE_OK) {
            return error_guardado(db, NULL, "terminar importacion de equipo");
        }
        s = NULL;
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar catalogo");
    }
    return 1;
}

/* Guarda un resumen inmutable antes de realizar la transferencia. */
int datos_crear_envio(sqlite3 *db, const Reporte *r, int *id)
{
    const char *sql =
        "INSERT INTO envios_http(evento_id,revision,requeridos,asignados,capacidad,conflictos,completo) "
        "SELECT ?1,COALESCE(MAX(revision),0)+1,?2,?3,?4,?5,?6 FROM envios_http WHERE evento_id=?1;";
    sqlite3_stmt *s = NULL;
    sqlite3_int64 nuevo;
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "iniciar registro de reporte");
    }
    if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK ||
        sqlite3_bind_int(s, 1, r->montaje.evento.id) != SQLITE_OK ||
        sqlite3_bind_int(s, 2, r->requeridos) != SQLITE_OK ||
        sqlite3_bind_int(s, 3, r->asignados) != SQLITE_OK ||
        sqlite3_bind_int(s, 4, r->montaje.consola.canales) != SQLITE_OK ||
        sqlite3_bind_int(s, 5, r->conflictos) != SQLITE_OK ||
        sqlite3_bind_int(s, 6, r->completo) != SQLITE_OK ||
        sqlite3_step(s) != SQLITE_DONE) {
        return error_guardado(db, s, "registrar reporte HTTP");
    }
    nuevo = sqlite3_last_insert_rowid(db);
    if (sqlite3_finalize(s) != SQLITE_OK || nuevo < 1 || nuevo > INT_MAX) {
        return error_guardado(db, NULL, "terminar registro de reporte");
    }
    if (sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        return error_guardado(db, NULL, "confirmar registro de reporte");
    }
    *id = (int)nuevo;
    return 1;
}

int datos_cargar_envio(sqlite3 *db, int id, EnvioHTTP *e)
{
    sqlite3_stmt *s = NULL;
    const char *sql = "SELECT id,evento_id,revision,requeridos,asignados,capacidad,"
                      "conflictos,completo,confirmado,reintento_en FROM envios_http WHERE id=?1;";
    if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK ||
        sqlite3_bind_int(s, 1, id) != SQLITE_OK || sqlite3_step(s) != SQLITE_ROW) {
        puts("No se pudo encontrar el reporte solicitado.");
        sqlite3_finalize(s);
        return 0;
    }
    e->id = sqlite3_column_int(s, 0);
    e->evento_id = sqlite3_column_int(s, 1);
    e->revision = sqlite3_column_int(s, 2);
    e->requeridos = sqlite3_column_int(s, 3);
    e->asignados = sqlite3_column_int(s, 4);
    e->capacidad = sqlite3_column_int(s, 5);
    e->conflictos = sqlite3_column_int(s, 6);
    e->completo = sqlite3_column_int(s, 7);
    e->confirmado = sqlite3_column_int(s, 8);
    e->reintento_en = sqlite3_column_int64(s, 9);
    return sqlite3_finalize(s) == SQLITE_OK;
}

int datos_actualizar_envio(sqlite3 *db, int id, int confirmado, sqlite3_int64 reintento)
{
    const char *sql = "UPDATE envios_http SET confirmado=?1,reintento_en=?2 WHERE id=?3 AND confirmado=0;";
    sqlite3_stmt *s = NULL;
    int ok;
    if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK ||
        sqlite3_bind_int(s, 1, confirmado) != SQLITE_OK ||
        sqlite3_bind_int64(s, 2, reintento) != SQLITE_OK ||
        sqlite3_bind_int(s, 3, id) != SQLITE_OK || sqlite3_step(s) != SQLITE_DONE) {
        fprintf(stderr, "No se pudo actualizar el reporte HTTP: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(s);
        return 0;
    }
    ok = sqlite3_changes(db) == 1;
    return sqlite3_finalize(s) == SQLITE_OK && ok;
}

void datos_listar_envios(sqlite3 *db)
{
    sqlite3_stmt *s = NULL;
    int codigo;
    const char *sql = "SELECT id,evento_id,revision,confirmado,creado FROM envios_http ORDER BY id;";
    if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo consultar el historial: %s\n", sqlite3_errmsg(db));
        return;
    }
    puts("\nHISTORIAL HTTP");
    while ((codigo = sqlite3_step(s)) == SQLITE_ROW) {
        printf("Reporte %d | Evento %d | Revision %d | %s | %s UTC\n",
               sqlite3_column_int(s, 0), sqlite3_column_int(s, 1), sqlite3_column_int(s, 2),
               sqlite3_column_int(s, 3) ? "ENVIADO" : "PENDIENTE",
               (const char *)sqlite3_column_text(s, 4));
    }
    if (codigo != SQLITE_DONE) {
        fprintf(stderr, "Error al leer historial: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(s);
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

/* Un aviso repetido no crea otra fila. El estado y el historial se confirman
 * juntos, para no registrar un cambio que no haya ocurrido. */
int datos_registrar_aviso(sqlite3 *db, int id, const char *estado)
{
    sqlite3_stmt *s = NULL;
    Equipo equipo;

    if (id <= 0 || estado == NULL ||
        (strcmp(estado,"OPERATIVO") != 0 && strcmp(estado,"REVISION") != 0 &&
         strcmp(estado,"FUERA_SERVICIO") != 0)) {
        puts("Aviso MQTT no valido.");
        return 0;
    }
    if (sqlite3_exec(db,"BEGIN IMMEDIATE;",NULL,NULL,NULL) != SQLITE_OK)
        return error_guardado(db,NULL,"iniciar el aviso MQTT");
    if (!datos_buscar_equipo(db,id,&equipo)) {
        cancelar_guardado(db,NULL);
        return 0;
    }
    if (strcmp(equipo.estado,estado) == 0) {
        cancelar_guardado(db,NULL);
        return 2;
    }

    if (sqlite3_prepare_v2(db,"UPDATE equipos SET estado=?1 WHERE id=?2;",
                          -1,&s,NULL) != SQLITE_OK ||
        sqlite3_bind_text(s,1,estado,-1,SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_int(s,2,id) != SQLITE_OK ||
        sqlite3_step(s) != SQLITE_DONE || sqlite3_changes(db) != 1)
        return error_guardado(db,s,"actualizar el equipo por MQTT");
    sqlite3_finalize(s);
    s = NULL;
    if (sqlite3_prepare_v2(db,
            "INSERT INTO avisos_mqtt(equipo_id,anterior,estado) VALUES(?1,?2,?3);",
            -1,&s,NULL) != SQLITE_OK ||
        sqlite3_bind_int(s,1,id) != SQLITE_OK ||
        sqlite3_bind_text(s,2,equipo.estado,-1,SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(s,3,estado,-1,SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_step(s) != SQLITE_DONE)
        return error_guardado(db,s,"registrar el aviso MQTT");
    sqlite3_finalize(s);
    if (sqlite3_exec(db,"COMMIT;",NULL,NULL,NULL) != SQLITE_OK)
        return error_guardado(db,NULL,"confirmar el aviso MQTT");
    return 1;
}

void datos_listar_avisos(sqlite3 *db)
{
    sqlite3_stmt *s = NULL;
    int codigo;
    puts("\nHISTORIAL DE AVISOS MQTT");
    if (sqlite3_prepare_v2(db,
            "SELECT id,equipo_id,anterior,estado,recibido FROM avisos_mqtt ORDER BY id;",
            -1,&s,NULL) != SQLITE_OK) {
        fprintf(stderr,"No se pudo consultar avisos: %s\n",sqlite3_errmsg(db));
        return;
    }
    int cantidad = 0;
    while ((codigo = sqlite3_step(s)) == SQLITE_ROW) {
        printf("Aviso %d | Equipo %d | %s -> %s | %s UTC\n",
            sqlite3_column_int(s,0),sqlite3_column_int(s,1),
            (const char *)sqlite3_column_text(s,2),
            (const char *)sqlite3_column_text(s,3),
            (const char *)sqlite3_column_text(s,4));
        cantidad++;
    }
    if (codigo != SQLITE_DONE)
        fprintf(stderr,"Error al consultar avisos: %s\n",sqlite3_errmsg(db));
    else if (!cantidad)
        puts("No hay avisos registrados.");
    sqlite3_finalize(s);
}
