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

/* Solicita y valida el identificador y el nombre del equipo.
 * Entrada: identificador y nombre escritos en la terminal.
 * Retorno: ninguno; vuelve al menu al terminar.
 */
void registrar_equipo(void)
{
       Equipo equipo = {0};
    char entrada[82];
    char *fin;
    long numero;
    int tiene_texto = 0;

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
        printf("Nombre del equipo (maximo 80 bytes): ");
    fflush(stdout);

    if (fgets(entrada, sizeof entrada, stdin) == NULL) {
        puts("\nNo se recibio un nombre.");
        return;
    }

    /* Rechaza y descarta una linea que no cabe completa. */
    if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        puts("Nombre no valido: maximo 80 bytes.");
        return;
    }

    entrada[strcspn(entrada, "\n")] = '\0';

    if (strlen(entrada) > 80) {
        puts("Nombre no valido: maximo 80 bytes.");
        return;
    }

    for (size_t i = 0; entrada[i] != '\0'; i++) {
        unsigned char caracter = (unsigned char)entrada[i];
        if (iscntrl(caracter)) {
            puts("Nombre no valido: contiene caracteres de control.");
            return;
        }
        if (!isspace(caracter)) {
            tiene_texto = 1;
        }
    }

    if (!tiene_texto) {
        puts("Nombre no valido: no puede estar vacio ni contener solo espacios.");
        return;
    }

    /* Copia el nombre despues de comprobar que cabe y que es valido. */
    strcpy(equipo.nombre, entrada);
    printf("Datos capturados: id=%d; nombre=%s\n", equipo.id, equipo.nombre);
}