/*
 * Programacion para mecatronicos - AudioPlan
 * Eliezer Daniels Santana | 2025-0442
 */
#include "reportes.h"
#include "datos.h"
#include <string.h>

/* Carga el montaje y las reservas en una sola transaccion de lectura. */
int reporte_cargar(sqlite3 *db, int evento_id, Reporte *r)
{
    *r = (Reporte){0};
    if (sqlite3_exec(db, "BEGIN;", NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "No se pudo iniciar el reporte: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    if (!datos_cargar_montaje(db, evento_id, &r->montaje) ||
        !datos_cargar_reservas(db, evento_id, r->reservas, MAX_EQUIPOS, &r->cantidad_reservas) ||
        sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL) != SQLITE_OK) {
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        reporte_liberar(r);
        return 0;
    }

    for (int i = 0; i < r->montaje.cantidad; i++) {
        r->requeridos += r->montaje.fuentes[i].requeridos;
        r->asignados += montaje_suma_fila(&r->montaje, i);
    }
    r->pendientes = r->requeridos - r->asignados;
    r->libres = r->montaje.consola.canales - r->asignados;
    r->faltantes = r->requeridos > r->montaje.consola.canales
        ? r->requeridos - r->montaje.consola.canales : 0;

    for (int i = 0; i < r->cantidad_reservas; i++) {
        const Reserva *reserva = &r->reservas[i];
        if (reserva->equipo.id == r->montaje.consola.id) {
            r->consola_reservada = 1;
        }
        if (!reserva->equipo.activo || strcmp(reserva->equipo.estado, "OPERATIVO") != 0 ||
            reserva->cruce) {
            r->conflictos++;
        }
    }
    if (!r->consola_reservada) {
        r->conflictos++;
    }
    r->completo = r->montaje.cantidad > 0 && r->pendientes == 0 &&
                  r->faltantes == 0 && r->conflictos == 0;
    return 1;
}

void reporte_liberar(Reporte *r)
{
    montaje_liberar(&r->montaje);
    memset(r, 0, sizeof *r);
}

const char *reporte_estado(const Reporte *r)
{
    return r->completo ? "COMPLETO" : "CON_FALTANTES";
}

void reporte_imprimir_reservas(FILE *salida, const Reserva reservas[], int cantidad)
{
    fprintf(salida, "\nEQUIPOS RESERVADOS (%d)\n", cantidad);
    for (int i = 0; i < cantidad; i++) {
        const Reserva *r = &reservas[i];
        const Equipo *e = &r->equipo;
        fprintf(salida, "%d - %s | %s | %s", e->id, e->nombre, e->categoria, e->estado);
        if (!e->activo) {
            fprintf(salida, " | CONFLICTO: INACTIVO");
        }
        if (strcmp(e->estado, "OPERATIVO") != 0) {
            fprintf(salida, " | CONFLICTO: NO OPERATIVO");
        }
        if (r->cruce) {
            fprintf(salida, " | CONFLICTO: HORARIO COINCIDENTE");
        }
        fputc('\n', salida);
    }
}

/* El mismo formato sirve para la terminal y el archivo de reporte. */
void reporte_imprimir(FILE *salida, const Reporte *r)
{
    const Montaje *m = &r->montaje;
    const Evento *e = &m->evento;
    fprintf(salida, "\nAUDIOPLAN - REPORTE DE MONTAJE\n");
    fprintf(salida, "Presentacion: %d - %s\nFecha: %s | %02d:%02d - %02d:%02d\n",
            e->id, e->nombre, e->fecha, e->inicio_min/60, e->inicio_min%60,
            e->fin_min/60, e->fin_min%60);
    fprintf(salida, "Consola: %d - %s | Capacidad: %d\n", m->consola.id,
            m->consola.nombre, m->consola.canales);
    fprintf(salida, "\nFUENTES\n");
    for (int i = 0; i < m->cantidad; i++) {
        const Fuente *f = &m->fuentes[i];
        int usados = montaje_suma_fila(m, i);
        fprintf(salida, "%d - %s | Requeridos: %d | Asignados: %d | Pendientes: %d\n",
                f->id, f->nombre, f->requeridos, usados, f->requeridos - usados);
    }
    if (m->cantidad == 0) {
        fprintf(salida, "Falta registrar fuentes de audio.\n");
    }
    fprintf(salida, "\nDISTRIBUCION DE CANALES\n");
    for (int canal = 1; canal <= m->consola.canales; canal++) {
        const char *nombre = "LIBRE";
        for (int fila = 0; fila < m->cantidad; fila++) {
            if (m->matriz[fila][canal - 1]) {
                nombre = m->fuentes[fila].nombre;
                break;
            }
        }
        fprintf(salida, "%d: %s\n", canal, nombre);
    }
    reporte_imprimir_reservas(salida, r->reservas, r->cantidad_reservas);
    if (!r->consola_reservada) {
        fprintf(salida, "CONFLICTO: falta la reserva de la consola principal.\n");
    }
    fprintf(salida, "\nCanales requeridos: %d\nCanales asignados: %d\n"
            "Canales pendientes: %d\nCanales libres: %d\nFaltantes por capacidad: %d\n"
            "Equipos con conflictos o reservas faltantes: %d\nEstado: %s\n",
            r->requeridos, r->asignados, r->pendientes, r->libres, r->faltantes,
            r->conflictos, reporte_estado(r));
}

void mostrar_reporte(sqlite3 *db, int evento_id)
{
    Reporte r;
    char ruta[64];
    FILE *archivo;

    if (!reporte_cargar(db, evento_id, &r)) {
        return;
    }
    reporte_imprimir(stdout, &r);
    snprintf(ruta, sizeof ruta, "reporte_%d.txt", evento_id);
    archivo = fopen(ruta, "w");
    if (archivo == NULL) {
        perror("No se pudo crear el archivo de reporte");
    } else {
        int escrito;
        reporte_imprimir(archivo, &r);
        escrito = !ferror(archivo);
        if (fclose(archivo) != 0 || !escrito) {
            puts("No se pudo guardar el reporte completo.");
        } else {
            printf("Reporte guardado en %s\n", ruta);
        }
    }
    reporte_liberar(&r);
}
