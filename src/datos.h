/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#ifndef DATOS_H
#define DATOS_H

#include <sqlite3.h>
#include "equipos.h"
#include "eventos.h"
#include "montaje.h"
#include "reportes.h"

/* Abre audioplan.db y prepara las tablas del catalogo y del montaje.
 * Entrada: direccion del puntero donde se guardara la conexion.
 * Retorno: 1 si la base esta lista; 0 si ocurre un error.
 */
int datos_abrir(sqlite3 **db);

/* Guarda un equipo nuevo como activo, sin reemplazar identificadores existentes.
 * Entrada: conexion abierta y direccion de un equipo con sus datos ya validados.
 * El limite cuenta todos los equipos, incluidos los inactivos.
 * Retorno: 1 si se confirmo el guardado; 0 si se rechazo o fallo.
 */
int datos_guardar_equipo(sqlite3 *db, const Equipo *equipo);

/* Carga las fichas en el arreglo recibido, ordenadas por identificador.
 * Entrada: conexion abierta, arreglo y capacidad positiva del arreglo.
 * Salida: cantidad de fichas cargadas; queda en 0 si ocurre un error.
 * Retorno: 1 si termino la consulta; 0 si fallo o no caben todas las fichas.
 */
int datos_cargar_equipos(sqlite3 *db, Equipo equipos[], int capacidad, int *cantidad);

/* Localiza un equipo por ID sobre el catalogo ordenado.
 * Retorno: 1 si existe; 0 si no existe o falla la consulta.
 */
int datos_buscar_equipo(sqlite3 *db, int id, Equipo *equipo);

/* Edita nombre, categoria y capacidad sin modificar ID, estado ni marca de activo.
 * Rechaza cambios que dejen reservas o canales existentes invalidos.
 * Retorno: 1 al confirmar; 0 si se rechaza o falla.
 */
int datos_editar_equipo(sqlite3 *db, const Equipo *equipo);

/* Actualizan la disponibilidad sin eliminar reservas ni registros.
 * Retorno: 1 al confirmar; 0 si se rechaza o falla.
 */
int datos_cambiar_estado_equipo(sqlite3 *db, int id, const char *estado);
int datos_cambiar_activo_equipo(sqlite3 *db, int id, int activo);

/* Guarda una presentacion validada y reserva su consola en una transaccion.
 * Entrada: conexion abierta y ficha de la presentacion.
 * Retorno: 1 si se confirmo; 0 si se rechazo o fallo, conservando el estado anterior.
 */
int datos_guardar_evento(sqlite3 *db, const Evento *evento);

/* Carga las presentaciones, ordenadas por fecha, inicio e identificador.
 * Entrada: conexion, arreglo y capacidad. Salida: cantidad, que queda en 0 al fallar.
 * Retorno: 1 si se leyeron todas; 0 si falla o no caben.
 */
int datos_cargar_eventos(sqlite3 *db, Evento eventos[], int capacidad, int *cantidad);

/* Registra una fuente sin repetir su ID ni superar 32 en la presentacion.
 * Entrada: conexion abierta y ficha validada.
 * Retorno: 1 despues del COMMIT; 0 si el registro se rechazo o fallo.
 */
int datos_guardar_fuente(sqlite3 *db, const Fuente *fuente);

/* Carga las fuentes de una presentacion y cuenta sus asignaciones.
 * Salida: arreglo de memoria dinamica y cantidad; el llamador libera el arreglo.
 * Si no hay fuentes, entrega NULL y 0. Si falla, tambien entrega NULL y 0.
 * Retorno: 1 si termino la consulta; 0 si fallo o la presentacion no existe.
 */
int datos_cargar_fuentes(sqlite3 *db, int evento_id, Fuente **fuentes, int *cantidad);

/* Carga una distribucion coherente y reconstruye su matriz.
 * Entrada: conexion, ID de presentacion y montaje vacio.
 * Salida: montaje completo; se libera con montaje_liberar. Queda vacio al fallar.
 * Retorno: 1 si termino; 0 si falla o hay relaciones invalidas.
 */
int datos_cargar_montaje(sqlite3 *db, int evento_id, Montaje *montaje);

/* Modifican una asignacion despues de comprobar la matriz en una transaccion.
 * Retorno: 1 al confirmar; 0 si se rechaza o falla, conservando lo anterior.
 */
int datos_asignar_canal(sqlite3 *db, int evento_id, int fuente_id, int canal);
int datos_cambiar_canal(sqlite3 *db, int evento_id, int fuente_id, int actual, int nuevo);
int datos_retirar_canal(sqlite3 *db, int evento_id, int fuente_id, int canal);

/* Cambia la consola y su reserva sin perder fuentes ni asignaciones.
 * Retorno: 1 al confirmar; 0 si no es compatible, esta ocupada o falla.
 */
int datos_cambiar_consola(sqlite3 *db, int evento_id, int consola_id);

/* Administra las reservas adicionales sin eliminar la reserva de la consola principal. */
int datos_reservar_equipo(sqlite3 *db, int evento_id, int equipo_id);
int datos_retirar_reserva(sqlite3 *db, int evento_id, int equipo_id);

/* Consulta los equipos reservados, su estado y posibles cruces, ordenados por ID. */
int datos_cargar_reservas(sqlite3 *db, int evento_id, Reserva reservas[],
                         int capacidad, int *cantidad);

/* Una revision HTTP se conserva independientemente de cambios al montaje. */
typedef struct {
    int id, evento_id, revision;
    int requeridos, asignados, capacidad, conflictos, completo, confirmado;
    sqlite3_int64 reintento_en;
} EnvioHTTP;

int datos_importar_catalogo(sqlite3 *db, const Equipo equipos[], int cantidad);
int datos_crear_envio(sqlite3 *db, const Reporte *reporte, int *id);
int datos_cargar_envio(sqlite3 *db, int id, EnvioHTTP *envio);
int datos_actualizar_envio(sqlite3 *db, int id, int confirmado, sqlite3_int64 reintento);
void datos_listar_envios(sqlite3 *db);
/* Registra el cambio y su aviso de manera atomica.
 * Retorno: 1 cambio guardado; 2 estado repetido; 0 rechazo o error. */
int datos_registrar_aviso(sqlite3 *db, int equipo_id, const char *estado);
void datos_listar_avisos(sqlite3 *db);


/* Cierra la conexion recibida.
 * Retorno: 1 si se cerro correctamente; 0 si ocurre un error.
 */
int datos_cerrar(sqlite3 *db);

#endif
