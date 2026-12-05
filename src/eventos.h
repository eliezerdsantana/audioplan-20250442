/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#ifndef EVENTOS_H
#define EVENTOS_H

#include <sqlite3.h>

#define MAX_EVENTOS 20

/* Agrupa los datos de una presentacion y el nombre de su consola al consultar. */
typedef struct {
    int id;
    char nombre[81];
    char fecha[11];
    int inicio_min;
    int fin_min;
    int consola_id;
    char consola_nombre[81];
} Evento;

/* Comprueba una fecha exacta AAAA-MM-DD, con anos entre 1 y 9999.
 * Retorno: 1 si el dia existe; 0 si el formato o la fecha son invalidos.
 */
int evento_fecha_valida(const char *fecha);

/* Valida H:MM AM/PM o HH:MM AM/PM, sin distinguir mayusculas y minusculas.
 * Escribe los minutos transcurridos desde la medianoche.
 * Retorno: 1 si es valida; 0 si falla, sin modificar el destino.
 */
int evento_hora_valida(const char *texto, int *minutos);

/* Solicita y guarda una presentacion con la reserva de su consola.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al submenu.
 */
void registrar_presentacion(sqlite3 *db);

/* Muestra las presentaciones ordenadas por fecha, inicio e identificador.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al submenu.
 */
void consultar_presentaciones(sqlite3 *db);

#endif
