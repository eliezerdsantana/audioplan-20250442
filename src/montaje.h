/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#ifndef MONTAJE_H
#define MONTAJE_H

#include <sqlite3.h>

#define MAX_FUENTES 32

/* Describe una fuente de audio y los canales asignados al consultarla. */
typedef struct {
    int id;
    int evento_id;
    char nombre[81];
    int requeridos;
    int asignados;
} Fuente;

/* Selecciona una presentacion y permite registrar y consultar sus fuentes.
 * Entrada: conexion abierta.
 * Retorno: 1 al volver al menu principal; 0 si termino la entrada de datos.
 */
int menu_montaje(sqlite3 *db);

#endif
