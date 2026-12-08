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
#include "equipos.h"
#include "eventos.h"

#define MAX_FUENTES 32
#define MAX_CANALES 64

/* Describe una fuente de audio y los canales asignados al consultarla. */
typedef struct {
    int id;
    int evento_id;
    char nombre[81];
    int requeridos;
    int asignados;
} Fuente;

/* Describe cada equipo reservado y si su horario se cruza con otro evento. */
typedef struct {
    Equipo equipo;
    int cruce;
} Reserva;

/* Reune la consola, las fuentes y su matriz de asignaciones.
 * Las filas siguen el orden del arreglo de fuentes; las columnas son canales.
 */
typedef struct {
    Evento evento;
    Equipo consola;
    Fuente *fuentes;
    int cantidad;
    int matriz[MAX_FUENTES][MAX_CANALES];
} Montaje;

/* Ordena fuentes por ID para permitir la busqueda binaria. */
void montaje_ordenar_fuentes(Fuente fuentes[], int cantidad);

/* Busca un ID en las fuentes ordenadas. Devuelve la fila o -1 si no existe. */
int montaje_buscar_fuente(const Montaje *montaje, int fuente_id);

/* Suma las asignaciones de una fila o de un canal numerado desde 1.
 * Retorno: suma, o -1 si el indice esta fuera del rango del montaje.
 */
int montaje_suma_fila(const Montaje *montaje, int fila);
int montaje_suma_columna(const Montaje *montaje, int canal);

/* Libera las fuentes y deja el montaje vacio. */
void montaje_liberar(Montaje *montaje);

/* Selecciona una presentacion y permite administrar sus fuentes y canales.
 * Entrada: conexion abierta.
 * Retorno: 1 al volver al menu principal; 0 si termino la entrada de datos.
 */
int menu_montaje(sqlite3 *db);

#endif
