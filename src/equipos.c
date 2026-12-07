/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 04/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "equipos.h"
#include "datos.h"
#include "entrada.h"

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

/* Muestra los datos de una sola ficha. */
static void mostrar_equipo(const Equipo *equipo)
{
    printf("\nID: %d\nNombre: %s\nCategoria: %s\n"
           "Entradas: %d\nEstado: %s\nActivo: %s\n",
           equipo->id, equipo->nombre, equipo->categoria,
           equipo->canales, equipo->estado,
           equipo->activo ? "SI" : "NO");
}

/* Comparacion usada por qsort: nombre y luego ID para desempatar. */
static int comparar_equipos_por_nombre(const void *izquierda, const void *derecha)
{
    const Equipo *a = izquierda;
    const Equipo *b = derecha;
    int orden = strcmp(a->nombre, b->nombre);

    if (orden != 0) {
        return orden;
    }
    return (a->id > b->id) - (a->id < b->id);
}

/* Consulta todas las fichas, incluidas las inactivas, en el orden solicitado. */
static void listar_equipos(sqlite3 *db, int por_nombre)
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
    if (por_nombre) {
        qsort(equipos, (size_t)cantidad, sizeof equipos[0], comparar_equipos_por_nombre);
        puts("\nEQUIPOS REGISTRADOS (ordenados por nombre)");
    } else {
        puts("\nEQUIPOS REGISTRADOS (ordenados por ID)");
    }
    for (int i = 0; i < cantidad; i++) {
        mostrar_equipo(&equipos[i]);
    }
    printf("\nTotal de equipos: %d\n", cantidad);
}

void consultar_equipos(sqlite3 *db)
{
    listar_equipos(db, 0);
}

void consultar_equipos_por_nombre(sqlite3 *db)
{
    listar_equipos(db, 1);
}

/* Solicita un ID y recupera y muestra su ficha actual. */
static int seleccionar_equipo(sqlite3 *db, Equipo *equipo)
{
    long id;

    if (entrada_entero("Identificador del equipo: ", 1, INT_MAX, &id) != 1) {
        puts("Identificador no valido o entrada finalizada.");
        return 0;
    }
    if (!datos_buscar_equipo(db, (int)id, equipo)) {
        return 0;
    }
    mostrar_equipo(equipo);
    return 1;
}

void buscar_equipo(sqlite3 *db)
{
    Equipo equipo = {0};

    seleccionar_equipo(db, &equipo);
}

/* Modifica la ficha basica; el estado y la baja tienen opciones propias. */
void editar_equipo(sqlite3 *db)
{
    Equipo equipo = {0};
    const char categorias[5][20] = {
        "CONSOLA", "MICROFONO", "DI", "INSTRUMENTO", "OTRO"
    };
    long opcion;

    if (!seleccionar_equipo(db, &equipo) ||
        entrada_nombre("Nombre nuevo: ", equipo.nombre) != 1) {
        return;
    }
    puts("\nCATEGORIA DEL EQUIPO");
    for (int i = 0; i < 5; i++) {
        printf("%d. %s\n", i + 1, categorias[i]);
    }
    if (entrada_entero("Elige una categoria (1-5): ", 1, 5, &opcion) != 1) {
        puts("Categoria no valida.");
        return;
    }
    strcpy(equipo.categoria, categorias[opcion - 1]);
    equipo.canales = 0;
    if (strcmp(equipo.categoria, "CONSOLA") == 0) {
        if (entrada_entero("Cantidad de entradas de la consola (1-64): ",
                          1, 64, &opcion) != 1) {
            puts("Cantidad de entradas no valida.");
            return;
        }
        equipo.canales = (int)opcion;
    }
    if (datos_editar_equipo(db, &equipo)) {
        puts("Equipo actualizado.");
    }
}

/* Cambia el estado operativo sin retirar sus reservas. */
void cambiar_estado_equipo(sqlite3 *db)
{
    Equipo equipo = {0};
    const char estados[3][20] = {"OPERATIVO", "REVISION", "FUERA_SERVICIO"};
    long opcion;

    if (!seleccionar_equipo(db, &equipo)) {
        return;
    }
    puts("\nESTADO DEL EQUIPO");
    for (int i = 0; i < 3; i++) {
        printf("%d. %s\n", i + 1, estados[i]);
    }
    if (entrada_entero("Elige un estado (1-3): ", 1, 3, &opcion) != 1) {
        puts("Estado no valido.");
        return;
    }
    if (datos_cambiar_estado_equipo(db, equipo.id, estados[opcion - 1])) {
        printf("Estado actualizado: %s\n", estados[opcion - 1]);
        puts("Las reservas existentes se conservan.");
    }
}

/* Baja logica o reactivacion: no elimina filas ni cambia el estado operativo. */
void cambiar_activo_equipo(sqlite3 *db)
{
    Equipo equipo = {0};
    long activo;

    if (!seleccionar_equipo(db, &equipo)) {
        return;
    }
    if (entrada_entero("0. Dar de baja | 1. Activar: ", 0, 1, &activo) != 1) {
        puts("Opcion no valida.");
        return;
    }
    if (datos_cambiar_activo_equipo(db, equipo.id, (int)activo)) {
        puts(activo ? "Equipo activado." : "Equipo dado de baja.");
        puts("El registro y las reservas existentes se conservan.");
    }
}
