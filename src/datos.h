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

/* Abre audioplan.db y prepara la tabla de equipos.
 * Entrada: direccion del puntero donde se guardara la conexion.
 * Retorno: 1 si la base esta lista; 0 si ocurre un error.
 */
int datos_abrir(sqlite3 **db);

/* Cierra la conexion recibida.
 * Retorno: 1 si se cerro correctamente; 0 si ocurre un error.
 */
int datos_cerrar(sqlite3 *db);

#endif
