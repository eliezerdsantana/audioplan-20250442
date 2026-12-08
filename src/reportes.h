#ifndef REPORTES_H
#define REPORTES_H

#include <stdio.h>
#include "montaje.h"

/* Datos del reporte obtenidos de una misma instantanea de SQLite. */
typedef struct {
    Montaje montaje;
    Reserva reservas[MAX_EQUIPOS];
    int cantidad_reservas;
    int requeridos;
    int asignados;
    int pendientes;
    int libres;
    int faltantes;
    int conflictos;
    int consola_reservada;
    int completo;
} Reporte;

int reporte_cargar(sqlite3 *db, int evento_id, Reporte *reporte);
void reporte_liberar(Reporte *reporte);
const char *reporte_estado(const Reporte *reporte);
void reporte_imprimir_reservas(FILE *salida, const Reserva reservas[], int cantidad);
void reporte_imprimir(FILE *salida, const Reporte *reporte);
void mostrar_reporte(sqlite3 *db, int evento_id);

#endif
