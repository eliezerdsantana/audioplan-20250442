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

/* Solicita y valida identificador, nombre, categoria, entradas y estado.
 * Entrada: datos por terminal; las entradas se piden solo para consolas.
 * Retorno: ninguno; vuelve al menu al terminar.
 */
void registrar_equipo(void)
{
       Equipo equipo = {0};
    char entrada[82];
    char *fin;
    long numero;
    int tiene_texto = 0;
        long opcion_categoria;
        long cantidad_entradas;
        const char categorias[5][20] = {
        "CONSOLA",
        "MICROFONO",
        "DI",
        "INSTRUMENTO",
        "OTRO"
    };

    long opcion_estado;
    const char estados[3][20] = {
        "OPERATIVO",
        "REVISION",
        "FUERA_SERVICIO"
    };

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
        puts("\nCATEGORIA DEL EQUIPO");
    for (int i = 0; i < 5; i++) {
        printf("%d. %s\n", i + 1, categorias[i]);
    }
    printf("Elige una categoria (1-5): ");
    fflush(stdout);

    if (fgets(entrada, sizeof entrada, stdin) == NULL) {
        puts("\nNo se recibio una categoria.");
        return;
    }

    /* Descarta una linea demasiado larga antes de volver al menu. */
    if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        puts("Categoria no valida.");
        return;
    }

    errno = 0;
    opcion_categoria = strtol(entrada, &fin, 10);

    if (fin == entrada || errno == ERANGE ||
        opcion_categoria < 1 || opcion_categoria > 5) {
        puts("Categoria no valida.");
        return;
    }

    while (isspace((unsigned char)*fin)) {
        fin++;
    }

    if (*fin != '\0') {
        puts("Categoria no valida.");
        return;
    }

    strcpy(equipo.categoria, categorias[opcion_categoria - 1]);
        /* Solo una consola declara su capacidad de entradas. */
    if (strcmp(equipo.categoria, "CONSOLA") == 0) {
        printf("Cantidad de entradas de la consola (1-64): ");
        fflush(stdout);

        if (fgets(entrada, sizeof entrada, stdin) == NULL) {
            puts("\nNo se recibio una cantidad de entradas.");
            return;
        }

        /* Descarta el resto de una linea que supera el espacio disponible. */
        if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
            int caracter;
            while ((caracter = getchar()) != '\n' && caracter != EOF) {
            }
            puts("Cantidad de entradas no valida.");
            return;
        }

        errno = 0;
        cantidad_entradas = strtol(entrada, &fin, 10);

        if (fin == entrada || errno == ERANGE ||
            cantidad_entradas < 1 || cantidad_entradas > 64) {
            puts("Cantidad de entradas no valida.");
            return;
        }

        while (isspace((unsigned char)*fin)) {
            fin++;
        }

        if (*fin != '\0') {
            puts("Cantidad de entradas no valida.");
            return;
        }

        equipo.canales = (int)cantidad_entradas;
    } else {
        equipo.canales = 0;
    }

        puts("\nESTADO DEL EQUIPO");
    for (int i = 0; i < 3; i++) {
        printf("%d. %s\n", i + 1, estados[i]);
    }
    printf("Elige un estado (1-3): ");
    fflush(stdout);

    if (fgets(entrada, sizeof entrada, stdin) == NULL) {
        puts("\nNo se recibio un estado.");
        return;
    }

    /* Descarta una linea demasiado larga antes de volver al menu. */
    if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        puts("Estado no valido.");
        return;
    }

    errno = 0;
    opcion_estado = strtol(entrada, &fin, 10);

    if (fin == entrada || errno == ERANGE ||
        opcion_estado < 1 || opcion_estado > 3) {
        puts("Estado no valido.");
        return;
    }

    while (isspace((unsigned char)*fin)) {
        fin++;
    }

    if (*fin != '\0') {
        puts("Estado no valido.");
        return;
    }

    strcpy(equipo.estado, estados[opcion_estado - 1]);
    printf("Datos capturados: id=%d; nombre=%s; categoria=%s; entradas=%d; estado=%s\n",
           equipo.id, equipo.nombre, equipo.categoria, equipo.canales, equipo.estado);
}