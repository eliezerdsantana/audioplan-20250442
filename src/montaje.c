/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "montaje.h"
#include "datos.h"
#include "entrada.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

/* Captura una fuente y la vincula a la presentacion seleccionada.
 * Entrada: conexion e identificador de presentacion. Retorno: ninguno.
 */
static void registrar_fuente(sqlite3 *db, int evento_id)
{
    Fuente fuente = {0};
    long numero;
    int resultado;

    resultado = entrada_entero("Identificador de la fuente (entero positivo): ",
                               1, INT_MAX, &numero);
    if (resultado == -1) {
        puts("\nNo se recibio un identificador de fuente.");
        return;
    }
    if (resultado == 0) {
        puts("Identificador de fuente no valido.");
        return;
    }
    fuente.id = (int)numero;
    fuente.evento_id = evento_id;

    if (entrada_nombre("Nombre de la fuente (maximo 80 bytes): ", fuente.nombre) != 1) {
        return;
    }

    resultado = entrada_entero("Cantidad de canales requeridos (1-64): ",
                               1, 64, &numero);
    if (resultado == -1) {
        puts("\nNo se recibio una cantidad de canales.");
        return;
    }
    if (resultado == 0) {
        puts("Cantidad de canales no valida.");
        return;
    }
    fuente.requeridos = (int)numero;

    if (!datos_guardar_fuente(db, &fuente)) {
        return;
    }
    printf("Fuente registrada: id=%d; nombre=%s; requeridos=%d; presentacion=%d\n",
           fuente.id, fuente.nombre, fuente.requeridos, fuente.evento_id);
}

/* Compara identificadores sin restarlos, para ordenar el arreglo con qsort. */
static int comparar_fuentes_por_id(const void *izquierda, const void *derecha)
{
    const Fuente *primera = izquierda;
    const Fuente *segunda = derecha;

    if (primera->id < segunda->id) {
        return -1;
    }
    if (primera->id > segunda->id) {
        return 1;
    }
    return 0;
}

/* Muestra las necesidades de las fuentes y libera el arreglo consultado.
 * Entrada: conexion e identificador de presentacion. Retorno: ninguno.
 */
static void consultar_fuentes(sqlite3 *db, int evento_id)
{
    Fuente *fuentes = NULL;
    int cantidad = 0;
    int requeridos = 0;
    int asignados = 0;

    if (!datos_cargar_fuentes(db, evento_id, &fuentes, &cantidad)) {
        return;
    }
    if (cantidad == 0) {
        puts("Todavia no hay fuentes registradas para esta presentacion.");
        return;
    }

    qsort(fuentes, (size_t)cantidad, sizeof *fuentes, comparar_fuentes_por_id);
    printf("\nFUENTES DE LA PRESENTACION %d (ordenadas por ID)\n", evento_id);
    for (int i = 0; i < cantidad; i++) {
        const Fuente *fuente = &fuentes[i];

        printf("\nID: %d\nNombre: %s\nCanales requeridos: %d\n"
               "Asignados: %d\nPendientes: %d\n",
               fuente->id, fuente->nombre, fuente->requeridos,
               fuente->asignados, fuente->requeridos - fuente->asignados);
        requeridos += fuente->requeridos;
        asignados += fuente->asignados;
    }
    printf("\nTotal de fuentes: %d\nCanales requeridos: %d\n"
           "Canales asignados: %d\nCanales pendientes: %d\n",
           cantidad, requeridos, asignados, requeridos - asignados);
    free(fuentes);
}

/* Carga las presentaciones, solicita una y ejecuta el submenu de fuentes.
 * Retorno: 1 al volver al menu principal; 0 si termina la entrada.
 */
int menu_montaje(sqlite3 *db)
{
    Evento eventos[MAX_EVENTOS];
    int cantidad = 0;
    int seleccion = -1;
    int resultado;
    long numero;

    if (!datos_cargar_eventos(db, eventos, MAX_EVENTOS, &cantidad)) {
        return 1;
    }
    if (cantidad == 0) {
        puts("Registra una presentacion antes de planificar sus fuentes.");
        return 1;
    }

    puts("\nPRESENTACIONES DISPONIBLES");
    for (int i = 0; i < cantidad; i++) {
        printf("ID: %d | %s | Fecha: %s | Consola: %d\n",
               eventos[i].id, eventos[i].nombre, eventos[i].fecha, eventos[i].consola_id);
    }
    resultado = entrada_entero("Identificador de la presentacion: ", 1, INT_MAX, &numero);
    if (resultado == -1) {
        puts("\nEntrada finalizada.");
        return 0;
    }
    if (resultado == 0) {
        puts("Identificador de presentacion no valido.");
        return 1;
    }
    for (int i = 0; i < cantidad; i++) {
        if (eventos[i].id == (int)numero) {
            seleccion = i;
            break;
        }
    }
    if (seleccion == -1) {
        puts("No existe una presentacion con ese identificador.");
        return 1;
    }

    do {
        printf("\nMONTAJE: FUENTES DE AUDIO\nPresentacion: %d - %s\n",
               eventos[seleccion].id, eventos[seleccion].nombre);
        puts("1. Registrar fuente");
        puts("2. Consultar fuentes");
        puts("0. Volver al menu principal");
        resultado = entrada_entero("Elige una opcion: ", 0, 2, &numero);
        if (resultado == -1) {
            puts("\nEntrada finalizada.");
            return 0;
        }
        if (resultado == 0) {
            puts("Opcion no valida.");
            continue;
        }

        switch (numero) {
        case 1:
            registrar_fuente(db, eventos[seleccion].id);
            break;
        case 2:
            consultar_fuentes(db, eventos[seleccion].id);
            break;
        case 0:
            puts("Volviendo al menu principal.");
            break;
        }
    } while (resultado == 0 || numero != 0);

    return 1;
}
