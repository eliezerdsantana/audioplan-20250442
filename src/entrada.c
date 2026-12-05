/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "entrada.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Lee y consume una linea completa.
 * Retorno: 1 si cabe, 0 si supera la capacidad, -1 si no hay una linea.
 */
int entrada_linea(const char *pregunta, char *destino, size_t capacidad)
{
    if (capacidad < 2 || capacidad > INT_MAX) {
        return 0;
    }

    printf("%s", pregunta);
    fflush(stdout);

    if (fgets(destino, (int)capacidad, stdin) == NULL) {
        return -1;
    }

    if (strchr(destino, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        return 0;
    }

    destino[strcspn(destino, "\n")] = '\0';
    return 1;
}

/* Convierte una linea decimal, comprueba su rango y escribe el resultado.
 * Retorno: 1 si es valido, 0 si es invalido, -1 si no se recibio una linea.
 */
int entrada_entero(const char *pregunta, long minimo, long maximo, long *valor)
{
    char entrada[82];
    char *fin;
    long valor_leido;
    int resultado = entrada_linea(pregunta, entrada, sizeof entrada);

    if (resultado != 1) {
        return resultado;
    }

    errno = 0;
    valor_leido = strtol(entrada, &fin, 10);

    if (fin == entrada || errno == ERANGE ||
        valor_leido < minimo || valor_leido > maximo) {
        return 0;
    }

    while (isspace((unsigned char)*fin)) {
        fin++;
    }

    if (*fin != '\0') {
        return 0;
    }

    *valor = valor_leido;
    return 1;
}

/* Comprueba la longitud y el contenido antes de copiar el nombre.
 * Retorno: 1 si es valido, 0 si se rechazo, -1 si termino la entrada.
 */
int entrada_nombre(const char *pregunta, char nombre[81])
{
    char entrada[82];
    int tiene_texto = 0;
    int resultado = entrada_linea(pregunta, entrada, sizeof entrada);

    if (resultado == -1) {
        puts("\nNo se recibio un nombre.");
        return -1;
    }

    if (resultado == 0 || strlen(entrada) > 80) {
        puts("Nombre no valido: maximo 80 bytes.");
        return 0;
    }

    for (size_t i = 0; entrada[i] != '\0'; i++) {
        unsigned char caracter = (unsigned char)entrada[i];

        if (iscntrl(caracter)) {
            puts("Nombre no valido: contiene caracteres de control.");
            return 0;
        }

        if (!isspace(caracter)) {
            tiene_texto = 1;
        }
    }

    if (!tiene_texto) {
        puts("Nombre no valido: no puede estar vacio ni contener solo espacios.");
        return 0;
    }

    strcpy(nombre, entrada);
    return 1;
}