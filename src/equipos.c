/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 04/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "equipos.h"
#include "datos.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Lee un entero decimal dentro del rango indicado.
 * Entrada: pregunta, limites y direccion donde escribir el numero.
 * Retorno: 1 si es valido, 0 si es invalido, -1 si no se recibio una linea.
 */
static int leer_entero(const char *pregunta, long minimo, long maximo, long *valor)
{
    char entrada[82];
    char *fin;
    long valor_leido;

    printf("%s", pregunta);
    fflush(stdout);

    if (fgets(entrada, sizeof entrada, stdin) == NULL) {
        return -1;
    }

    /* Descarta el resto de una linea demasiado larga. */
    if (strchr(entrada, '\n') == NULL && !feof(stdin)) {
        int caracter;
        while ((caracter = getchar()) != '\n' && caracter != EOF) {
        }
        return 0;
    }

    errno = 0;
    valor_leido = strtol(entrada, &fin, 10);

    if (fin == entrada || errno == ERANGE || valor_leido < minimo || valor_leido > maximo) {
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

/* Solicita, valida y guarda identificador, nombre, categoria, entradas y estado.
 * Entrada: conexion abierta y datos por terminal; entradas solo para consolas.
 * Retorno: ninguno; vuelve al menu al terminar.
 */
void registrar_equipo(sqlite3 *db)
{
    Equipo equipo = {0};
    char entrada[82];
    long numero;
    int resultado;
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

    resultado = leer_entero("Identificador del equipo (entero positivo): ",
                           1, INT_MAX, &numero);

    if (resultado == -1) {
        puts("\nNo se recibio un identificador.");
        return;
    }

    if (resultado == 0) {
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
    resultado = leer_entero("Elige una categoria (1-5): ",
                           1, 5, &opcion_categoria);

    if (resultado == -1) {
        puts("\nNo se recibio una categoria.");
        return;
    }

    if (resultado == 0) {
        puts("Categoria no valida.");
        return;
    }

    strcpy(equipo.categoria, categorias[opcion_categoria - 1]);

    /* Solo una consola declara su capacidad de entradas. */
    if (strcmp(equipo.categoria, "CONSOLA") == 0) {
        resultado = leer_entero("Cantidad de entradas de la consola (1-64): ",
                               1, 64, &cantidad_entradas);

        if (resultado == -1) {
            puts("\nNo se recibio una cantidad de entradas.");
            return;
        }

        if (resultado == 0) {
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
    resultado = leer_entero("Elige un estado (1-3): ",
                           1, 3, &opcion_estado);

    if (resultado == -1) {
        puts("\nNo se recibio un estado.");
        return;
    }

    if (resultado == 0) {
        puts("Estado no valido.");
        return;
    }

    strcpy(equipo.estado, estados[opcion_estado - 1]);
    equipo.activo = 1;

    if (!datos_guardar_equipo(db, &equipo)) {
        return;
    }

    printf("Equipo registrado: id=%d; nombre=%s; categoria=%s; entradas=%d; estado=%s\n",
           equipo.id, equipo.nombre, equipo.categoria, equipo.canales, equipo.estado);
}

/* Consulta y muestra las fichas, incluidas las que esten inactivas.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al menu.
 */
void consultar_equipos(sqlite3 *db)
{
    Equipo equipos[MAX_EQUIPOS];
    int cantidad = 0;

    if (!datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        return;
    }

    if (cantidad == 0) {
        puts("Todavia no hay equipos registrados.");
        return;
    }

    puts("\nEQUIPOS REGISTRADOS (ordenados por ID)");
    for (int i = 0; i < cantidad; i++) {
        const Equipo *equipo = &equipos[i];

        printf("\nID: %d\nNombre: %s\nCategoria: %s\n"
               "Entradas: %d\nEstado: %s\nActivo: %s\n",
               equipo->id, equipo->nombre, equipo->categoria,
               equipo->canales, equipo->estado,
               equipo->activo ? "SI" : "NO");
    }

    printf("\nTotal de equipos: %d\n", cantidad);
}
