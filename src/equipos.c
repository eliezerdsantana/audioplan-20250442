/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 04/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "equipos.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Solicita y valida el identificador del equipo.
 * Entrada: una linea escrita en la terminal.
 * Retorno: ninguno; vuelve al menu al terminar.
 */
void registrar_equipo(void)
{
    Equipo equipo = {0};
    char entrada[64];
    char *fin;
    long numero;

    printf("Identificador del equipo (entero positivo): ");
    fflush(stdout);

    if (fgets(entrada, sizeof entrada, stdin) == NULL) {
        puts("\nNo se recibio un identificador.");
        return;
    }

    /* Descarta una linea demasiado larga para no afectar la siguiente lectura. */
    if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        puts("Identificador no valido.");
        return;
    }

    errno = 0;
    numero = strtol(entrada, &fin, 10);

    /* Exige un numero positivo que pueda guardarse en un int. */
    if (fin == entrada || errno == ERANGE || numero <= 0 || numero > INT_MAX) {
        puts("Identificador no valido.");
        return;
    }

    while (isspace((unsigned char)*fin)) {
        fin++;
    }

    if (*fin != '\0') {
        puts("Identificador no valido.");
        return;
    }

    equipo.id = (int)numero;
    printf("Identificador aceptado: %d\n", equipo.id);
}