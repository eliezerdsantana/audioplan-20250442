/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "montaje.h"
#include "datos.h"
#include "reportes.h"
#include "entrada.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* Centraliza el orden requerido por las consultas y la busqueda binaria. */
void montaje_ordenar_fuentes(Fuente fuentes[], int cantidad)
{
    if (cantidad > 1) {
        qsort(fuentes, (size_t)cantidad, sizeof *fuentes, comparar_fuentes_por_id);
    }
}

/* Descarta la mitad del intervalo en cada paso hasta encontrar el ID. */
int montaje_buscar_fuente(const Montaje *montaje, int fuente_id)
{
    int izquierda = 0;
    int derecha = montaje->cantidad - 1;

    while (izquierda <= derecha) {
        int medio = izquierda + (derecha - izquierda) / 2;
        int id = montaje->fuentes[medio].id;

        if (id == fuente_id) {
            return medio;
        }
        if (id < fuente_id) {
            izquierda = medio + 1;
        } else {
            derecha = medio - 1;
        }
    }
    return -1;
}

/* Cuenta los canales asignados a la fuente de una fila. */
int montaje_suma_fila(const Montaje *montaje, int fila)
{
    int suma = 0;

    if (fila < 0 || fila >= montaje->cantidad) {
        return -1;
    }
    for (int columna = 0; columna < montaje->consola.canales; columna++) {
        suma += montaje->matriz[fila][columna];
    }
    return suma;
}

/* Cuenta las fuentes que utilizan un canal de la consola. */
int montaje_suma_columna(const Montaje *montaje, int canal)
{
    int suma = 0;

    if (canal < 1 || canal > montaje->consola.canales) {
        return -1;
    }
    for (int fila = 0; fila < montaje->cantidad; fila++) {
        suma += montaje->matriz[fila][canal - 1];
    }
    return suma;
}

/* Permite liberar tanto un montaje cargado como uno que quedo vacio. */
void montaje_liberar(Montaje *montaje)
{
    free(montaje->fuentes);
    *montaje = (Montaje){0};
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

    montaje_ordenar_fuentes(fuentes, cantidad);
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

/* Muestra la distribucion, las necesidades y la capacidad sin cambiar datos.
 * Retorno: 1 si se mostro y hay fuentes cuando se exigen; 0 si no se puede operar.
 */
static int mostrar_distribucion(sqlite3 *db, int evento_id, int necesita_fuentes)
{
    Montaje montaje = {0};
    int requeridos = 0;
    int asignados = 0;
    int faltantes;
    int hay_fuentes;

    if (!datos_cargar_montaje(db, evento_id, &montaje)) {
        return 0;
    }
    printf("\nDISTRIBUCION DE CANALES\nPresentacion: %d - %s\n"
           "Consola: %d - %s\nCapacidad: %d\n",
           montaje.evento.id, montaje.evento.nombre,
           montaje.consola.id, montaje.consola.nombre, montaje.consola.canales);
    if (!montaje.consola.activo || strcmp(montaje.consola.estado, "OPERATIVO") != 0) {
        printf("Consola no disponible: activo=%s; estado=%s\n",
               montaje.consola.activo ? "SI" : "NO", montaje.consola.estado);
    }
    for (int fila = 0; fila < montaje.cantidad; fila++) {
        int usados = montaje_suma_fila(&montaje, fila);
        const Fuente *fuente = &montaje.fuentes[fila];

        printf("Fuente %d - %s: requeridos=%d; asignados=%d; pendientes=%d\n",
               fuente->id, fuente->nombre, fuente->requeridos,
               usados, fuente->requeridos - usados);
        requeridos += fuente->requeridos;
        asignados += usados;
    }
    puts("");
    for (int canal = 1; canal <= montaje.consola.canales; canal++) {
        if (montaje_suma_columna(&montaje, canal) == 0) {
            printf("Canal %d: LIBRE\n", canal);
        } else {
            for (int fila = 0; fila < montaje.cantidad; fila++) {
                if (montaje.matriz[fila][canal - 1]) {
                    printf("Canal %d: fuente %d - %s\n", canal,
                           montaje.fuentes[fila].id, montaje.fuentes[fila].nombre);
                    break;
                }
            }
        }
    }
    faltantes = requeridos > montaje.consola.canales ? requeridos - montaje.consola.canales : 0;
    printf("\nCanales requeridos: %d\nCanales asignados: %d\n"
           "Canales pendientes: %d\nCanales libres: %d\nFaltantes por capacidad: %d\n",
           requeridos, asignados, requeridos - asignados,
           montaje.consola.canales - asignados, faltantes);
    hay_fuentes = montaje.cantidad > 0;
    if (!hay_fuentes) {
        puts("Registra al menos una fuente para planificar el montaje.");
    }
    montaje_liberar(&montaje);
    return !necesita_fuentes || hay_fuentes;
}

/* Lee un numero positivo para una operacion del montaje.
 * Retorno: 1 si se recibio un valor valido; 0 si se rechaza o termina la entrada.
 */
static int pedir_numero(const char *pregunta, int maximo, int *valor)
{
    long numero;
    int resultado = entrada_entero(pregunta, 1, maximo, &numero);

    if (resultado != 1) {
        puts(resultado == -1 ? "\nEntrada finalizada." : "Valor no valido.");
        return 0;
    }
    *valor = (int)numero;
    return 1;
}

/* Solicita una fuente y un canal libre y confirma solo despues del COMMIT. */
static void asignar_canal(sqlite3 *db, int evento_id)
{
    int fuente;
    int canal;

    if (!mostrar_distribucion(db, evento_id, 1) ||
        !pedir_numero("Identificador de la fuente: ", INT_MAX, &fuente) ||
        !pedir_numero("Canal que quieres asignar (1-64): ", MAX_CANALES, &canal)) {
        return;
    }
    if (datos_asignar_canal(db, evento_id, fuente, canal)) {
        printf("Canal asignado: fuente=%d; canal=%d\n", fuente, canal);
    }
}

/* Sustituye una asignacion; una peticion invalida conserva el canal anterior. */
static void cambiar_canal(sqlite3 *db, int evento_id)
{
    int fuente;
    int actual;
    int nuevo;

    if (!mostrar_distribucion(db, evento_id, 1) ||
        !pedir_numero("Identificador de la fuente: ", INT_MAX, &fuente) ||
        !pedir_numero("Canal actual: ", MAX_CANALES, &actual) ||
        !pedir_numero("Canal nuevo: ", MAX_CANALES, &nuevo)) {
        return;
    }
    if (datos_cambiar_canal(db, evento_id, fuente, actual, nuevo)) {
        printf("Canal cambiado: fuente=%d; anterior=%d; nuevo=%d\n", fuente, actual, nuevo);
    }
}

/* Retira una asignacion sin eliminar la fuente ni reducir su demanda. */
static void retirar_canal(sqlite3 *db, int evento_id)
{
    int fuente;
    int canal;

    if (!mostrar_distribucion(db, evento_id, 1) ||
        !pedir_numero("Identificador de la fuente: ", INT_MAX, &fuente) ||
        !pedir_numero("Canal que quieres retirar: ", MAX_CANALES, &canal)) {
        return;
    }
    if (datos_retirar_canal(db, evento_id, fuente, canal)) {
        printf("Canal retirado: fuente=%d; canal=%d\n", fuente, canal);
    }
}

/* Presenta consolas elegibles y solicita un cambio compatible con el montaje. */
static void cambiar_consola(sqlite3 *db, int evento_id)
{
    Equipo equipos[MAX_EQUIPOS];
    int cantidad = 0;
    int consola;

    if (!mostrar_distribucion(db, evento_id, 0) ||
        !datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        return;
    }
    puts("\nCONSOLAS ACTIVAS Y OPERATIVAS");
    for (int i = 0; i < cantidad; i++) {
        if (equipos[i].activo && strcmp(equipos[i].categoria, "CONSOLA") == 0 &&
            strcmp(equipos[i].estado, "OPERATIVO") == 0) {
            printf("ID: %d | %s | Entradas: %d\n",
                   equipos[i].id, equipos[i].nombre, equipos[i].canales);
        }
    }
    if (!pedir_numero("Identificador de la consola nueva: ", INT_MAX, &consola)) {
        return;
    }
    if (datos_cambiar_consola(db, evento_id, consola)) {
        printf("Consola cambiada: presentacion=%d; consola=%d\n", evento_id, consola);
    }
}

/* Gestiona reservas adicionales de la presentacion actual. */
static void menu_reservas(sqlite3 *db, int evento_id)
{
    long opcion;
    int resultado;

    do {
        int id;
        puts("\nRESERVAS DE EQUIPOS");
        puts("1. Reservar equipo");
        puts("2. Consultar reservas");
        puts("3. Retirar reserva");
        puts("0. Volver al montaje");
        resultado = entrada_entero("Elige una opcion: ", 0, 3, &opcion);
        if (resultado == -1) {
            return;
        }
        if (resultado == 0) {
            puts("Opcion no valida.");
            continue;
        }
        if (opcion == 2 || opcion == 3) {
            Reserva reservas[MAX_EQUIPOS];
            int cantidad;
            if (!datos_cargar_reservas(db, evento_id, reservas, MAX_EQUIPOS, &cantidad)) {
                continue;
            }
            reporte_imprimir_reservas(stdout, reservas, cantidad);
            if (opcion == 3 && pedir_numero("ID del equipo a retirar: ", INT_MAX, &id) &&
                datos_retirar_reserva(db, evento_id, id)) {
                puts("Reserva retirada.");
            }
        } else if (opcion == 1) {
            consultar_equipos(db);
            if (pedir_numero("ID del equipo a reservar: ", INT_MAX, &id) &&
                datos_reservar_equipo(db, evento_id, id)) {
                puts("Equipo reservado.");
            }
        }
    } while (resultado == 0 || opcion != 0);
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
        printf("\nMONTAJE Y CANALES\nPresentacion: %d - %s\n",
               eventos[seleccion].id, eventos[seleccion].nombre);
        puts("1. Registrar fuente");
        puts("2. Consultar fuentes");
        puts("3. Asignar canal");
        puts("4. Cambiar canal");
        puts("5. Retirar canal");
        puts("6. Ver distribucion y faltantes");
        puts("7. Cambiar consola");
        puts("8. Reservas de equipos");
        puts("9. Reporte completo");
        puts("0. Volver al menu principal");
        resultado = entrada_entero("Elige una opcion: ", 0, 9, &numero);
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
        case 3:
            asignar_canal(db, eventos[seleccion].id);
            break;
        case 4:
            cambiar_canal(db, eventos[seleccion].id);
            break;
        case 5:
            retirar_canal(db, eventos[seleccion].id);
            break;
        case 6:
            mostrar_distribucion(db, eventos[seleccion].id, 0);
            break;
        case 7:
            cambiar_consola(db, eventos[seleccion].id);
            break;
        case 8:
            menu_reservas(db, eventos[seleccion].id);
            break;
        case 9:
            mostrar_reporte(db, eventos[seleccion].id);
            break;
        case 0:
            puts("Volviendo al menu principal.");
            break;
        }
    } while (resultado == 0 || numero != 0);

    return 1;
}
