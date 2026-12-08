/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 04/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "datos.h"
#include "equipos.h"
#include "eventos.h"
#include "montaje.h"
#include "red.h"
#include "mqtt.h"

#define FIN_ENTRADA (-1)
#define OPCION_INVALIDA (-2)

/* Lee una opcion de un digito y consume el resto de la linea.
 * No recibe argumentos.
 * Retorno: digito leido, FIN_ENTRADA u OPCION_INVALIDA.
 */
static int leer_opcion(void)
{
    int opcion;
    int resultado;
    int caracter;
    int texto_extra = 0;

    printf("Elige una opcion: ");
    fflush(stdout);

    resultado = scanf("%1d", &opcion);
    if (resultado == EOF) {
        return FIN_ENTRADA;
    }

    /* Rechaza entradas como 12 o 1abc antes de atender la opcion. */
    while ((caracter = getchar()) != '\n' && caracter != EOF) {
        if (!isspace((unsigned char)caracter)) {
            texto_extra = 1;
        }
    }

    if (resultado != 1 || texto_extra) {
        return OPCION_INVALIDA;
    }

    return opcion;
}

/* Ejecuta el submenu de equipos con la conexion recibida.
 * Retorno: 1 al elegir Volver; 0 si termina la entrada de datos.
 */
static int menu_equipos(sqlite3 *db)
{
    int opcion;

    do {
        puts("\nEQUIPOS");
        puts("1. Registrar equipo");
        puts("2. Consultar equipos");
        puts("3. Editar equipo");
        puts("4. Cambiar estado");
        puts("5. Activar o dar de baja equipo");
        puts("6. Buscar equipo por ID");
        puts("7. Consultar equipos por nombre");
        puts("0. Volver al menu principal");

        opcion = leer_opcion();
        if (opcion == FIN_ENTRADA) {
            puts("\nEntrada finalizada.");
            return 0;
        }

        switch (opcion) {
        case 1:
            registrar_equipo(db);
            break;
        case 2:
            consultar_equipos(db);
            break;
        case 3:
            editar_equipo(db);
            break;
        case 4:
            cambiar_estado_equipo(db);
            break;
        case 5:
            cambiar_activo_equipo(db);
            break;
        case 6:
            buscar_equipo(db);
            break;
        case 7:
            consultar_equipos_por_nombre(db);
            break;
        case 0:
            puts("Volviendo al menu principal.");
            break;
        default:
            puts("Opcion no valida.");
            break;
        }
    } while (opcion != 0);

    return 1;
}

/* Ejecuta el submenu de presentaciones con la conexion recibida.
 * Retorno: 1 al elegir Volver; 0 si termina la entrada de datos.
 */
static int menu_presentaciones(sqlite3 *db)
{
    int opcion;

    do {
        puts("\nPRESENTACIONES");
        puts("1. Registrar presentacion");
        puts("2. Consultar presentaciones");
        puts("0. Volver al menu principal");

        opcion = leer_opcion();
        if (opcion == FIN_ENTRADA) {
            puts("\nEntrada finalizada.");
            return 0;
        }

        switch (opcion) {
        case 1:
            registrar_presentacion(db);
            break;
        case 2:
            consultar_presentaciones(db);
            break;
        case 0:
            puts("Volviendo al menu principal.");
            break;
        default:
            puts("Opcion no valida.");
            break;
        }
    } while (opcion != 0);

    return 1;
}

/* Abre la base y ejecuta el menu o la escucha MQTT segun los argumentos.
 * Devuelve 0 al terminar correctamente o 1 si ocurre un error.
 */
int main(int argc, char *argv[])
{
    sqlite3 *db = NULL;
    int opcion;

    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--escuchar") != 0)) {
        puts("Uso: audioplan [--escuchar]");
        return 1;
    }
    if (!datos_abrir(&db)) {
        return 1;
    }

    if (argc == 2) {
        int resultado = mqtt_escuchar(db);
        return datos_cerrar(db) && resultado ? 0 : 1;
    }

    do {
        puts("\nAUDIOPLAN - MENU PRINCIPAL");
        puts("1. Equipos");
        puts("2. Presentaciones");
        puts("3. Montaje y canales");
        puts("4. Comunicaciones");
        puts("0. Salir");

        opcion = leer_opcion();
        if (opcion == FIN_ENTRADA) {
            puts("\nEntrada finalizada.");
            break;
        }

        switch (opcion) {
        case 1:
            if (!menu_equipos(db)) {
                opcion = 0;
            }
            break;
        case 2:
            if (!menu_presentaciones(db)) {
                opcion = 0;
            }
            break;
        case 3:
            if (!menu_montaje(db)) {
                opcion = 0;
            }
            break;
        case 4:
            menu_red(db);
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
