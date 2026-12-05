/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 04/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include <ctype.h>
#include <stdio.h>
#include "datos.h"
#include "equipos.h"

/* Prepara la base, ejecuta el menu y cierra la conexion.
 * No recibe argumentos. Devuelve 0 al terminar correctamente o 1 si falla la base.
 */
int main(void)
{
    sqlite3 *db = NULL;
    int opcion = -1;

    if (!datos_abrir(&db)) {
        return 1;
    }

    do {
        int resultado;
        int caracter;
        int texto_extra = 0;

        puts("\nAUDIOPLAN - CATALOGO DE EQUIPOS");
        puts("1. Registrar equipo");
        puts("2. Consultar equipos");
        puts("0. Salir");
        printf("Elige una opcion: ");
        fflush(stdout);

        resultado = scanf("%1d", &opcion);
        if (resultado == EOF) {
            puts("\nEntrada finalizada.");
            break;
        }

        /* Revisa el resto de la linea para rechazar entradas como 12 o 1abc. */
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
            if (!isspace((unsigned char)caracter)) {
                texto_extra = 1;
            }
        }

        if (resultado != 1 || texto_extra) {
            puts("Opcion no valida.");
            opcion = -1;
            continue;
        }

        switch (opcion) {
        case 1:
            registrar_equipo(db);
            break;
        case 2:
            puts("Seleccionaste consultar los equipos.");
            break;
        case 0:
            puts("Cerrando AudioPlan.");
            break;
        default:
            puts("Opcion no valida.");
            break;
        }
    } while (opcion != 0);

    if (!datos_cerrar(db)) {
        return 1;
    }
    return 0;
}