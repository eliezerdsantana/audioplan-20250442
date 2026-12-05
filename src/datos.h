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

/* Abre audioplan.db y prepara la tabla de equipos.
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

/* Cierra la conexion recibida.
 * Retorno: 1 si se cerro correctamente; 0 si ocurre un error.
 */
int datos_cerrar(sqlite3 *db);

#endif