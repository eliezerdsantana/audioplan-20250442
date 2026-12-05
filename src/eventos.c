/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#include "eventos.h"
#include "datos.h"
#include "entrada.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Verifica el formato y los dias del calendario, incluidos los anos bisiestos.
 * Retorno: 1 si la fecha es valida; 0 si se rechaza.
 */
int evento_fecha_valida(const char *fecha)
{
    const int dias_por_mes[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int ano;
    int mes;
    int dia;
    int maximo;

    if (strlen(fecha) != 10) {
        return 0;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            if (fecha[i] != '-') {
                return 0;
            }
        } else if (fecha[i] < '0' || fecha[i] > '9') {
            return 0;
        }
    }

    ano = (fecha[0] - '0') * 1000 + (fecha[1] - '0') * 100 +
          (fecha[2] - '0') * 10 + fecha[3] - '0';
    mes = (fecha[5] - '0') * 10 + fecha[6] - '0';
    dia = (fecha[8] - '0') * 10 + fecha[9] - '0';
    if (ano < 1 || mes < 1 || mes > 12 || dia < 1) {
        return 0;
    }

    maximo = dias_por_mes[mes - 1];
    if (mes == 2 && (ano % 400 == 0 || (ano % 4 == 0 && ano % 100 != 0))) {
        maximo = 29;
    }
    return dia <= maximo;
}

/* Comprueba una hora como 6:00 PM o 06:00 pm y calcula sus minutos.
 * Retorno: 1 si es valida; 0 si se rechaza, sin cambiar el destino.
 */
int evento_hora_valida(const char *texto, int *minutos)
{
    size_t longitud = strlen(texto);
    int separador;
    int hora = 0;
    int minuto;

    if (longitud != 7 && longitud != 8) {
        return 0;
    }
    separador = (int)longitud - 6;
    if (texto[separador] != ':' || texto[separador + 3] != ' ' ||
        (texto[separador + 4] != 'A' && texto[separador + 4] != 'a' &&
         texto[separador + 4] != 'P' && texto[separador + 4] != 'p') ||
        (texto[separador + 5] != 'M' && texto[separador + 5] != 'm')) {
        return 0;
    }
    for (int i = 0; i < separador; i++) {
        if (texto[i] < '0' || texto[i] > '9') {
            return 0;
        }
        hora = hora * 10 + texto[i] - '0';
    }
    if (texto[separador + 1] < '0' || texto[separador + 1] > '9' ||
        texto[separador + 2] < '0' || texto[separador + 2] > '9') {
        return 0;
    }
    minuto = (texto[separador + 1] - '0') * 10 + texto[separador + 2] - '0';
    if (hora < 1 || hora > 12 || minuto > 59) {
        return 0;
    }

    /* Las 12 AM son las 00:00; las 12 PM son las 12:00. */
    hora %= 12;
    if (texto[separador + 4] == 'P' || texto[separador + 4] == 'p') {
        hora += 12;
    }
    *minutos = hora * 60 + minuto;
    return 1;
}

/* Convierte los minutos del dia en una hora del reloj de 1 a 12. */
static int hora_en_doce(int minutos)
{
    int hora = (minutos / 60) % 12;
    return hora == 0 ? 12 : hora;
}

/* Captura los datos de una presentacion y solicita su guardado atomico.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al submenu.
 */
void registrar_presentacion(sqlite3 *db)
{
    Evento evento = {0};
    Equipo equipos[MAX_EQUIPOS];
    int cantidad = 0;
    int consolas = 0;
    char entrada[82];
    long numero;
    int resultado;

    if (!datos_cargar_equipos(db, equipos, MAX_EQUIPOS, &cantidad)) {
        return;
    }
    puts("\nCONSOLAS ACTIVAS Y OPERATIVAS");
    for (int i = 0; i < cantidad; i++) {
        if (equipos[i].activo && strcmp(equipos[i].categoria, "CONSOLA") == 0 &&
            strcmp(equipos[i].estado, "OPERATIVO") == 0) {
            printf("ID: %d | %s | Entradas: %d\n",
                   equipos[i].id, equipos[i].nombre, equipos[i].canales);
            consolas++;
        }
    }
    if (consolas == 0) {
        puts("Registra una consola activa y operativa antes de continuar.");
        return;
    }

    resultado = entrada_entero("Identificador de la presentacion (entero positivo): ",
                               1, INT_MAX, &numero);
    if (resultado == -1) {
        puts("\nNo se recibio un identificador.");
        return;
    }
    if (resultado == 0) {
        puts("Identificador no valido.");
        return;
    }
    evento.id = (int)numero;

    if (entrada_nombre("Nombre de la presentacion (maximo 80 bytes): ", evento.nombre) != 1) {
        return;
    }

    resultado = entrada_linea("Fecha (AAAA-MM-DD): ", entrada, sizeof entrada);
    if (resultado == -1) {
        puts("\nNo se recibio una fecha.");
        return;
    }
    if (resultado == 0 || !evento_fecha_valida(entrada)) {
        puts("Fecha no valida. Usa AAAA-MM-DD con un dia existente.");
        return;
    }
    strcpy(evento.fecha, entrada);

    resultado = entrada_linea("Hora de inicio (ejemplo 06:00 PM): ", entrada, sizeof entrada);
    if (resultado == -1) {
        puts("\nNo se recibio una hora de inicio.");
        return;
    }
    if (resultado == 0 || !evento_hora_valida(entrada, &evento.inicio_min)) {
        puts("Hora de inicio no valida. Usa una hora del 1 al 12, minutos y AM o PM.");
        return;
    }

    resultado = entrada_linea("Hora de fin (ejemplo 08:00 PM): ", entrada, sizeof entrada);
    if (resultado == -1) {
        puts("\nNo se recibio una hora de fin.");
        return;
    }
    if (resultado == 0 || !evento_hora_valida(entrada, &evento.fin_min)) {
        puts("Hora de fin no valida. Usa una hora del 1 al 12, minutos y AM o PM.");
        return;
    }
    if (evento.fin_min <= evento.inicio_min) {
        puts("La hora de fin debe ser posterior a la de inicio, en el mismo dia.");
        return;
    }

    resultado = entrada_entero("Identificador de la consola: ", 1, INT_MAX, &numero);
    if (resultado == -1) {
        puts("\nNo se recibio un identificador de consola.");
        return;
    }
    if (resultado == 0) {
        puts("Identificador de consola no valido.");
        return;
    }
    evento.consola_id = (int)numero;

    if (!datos_guardar_evento(db, &evento)) {
        return;
    }
    printf("Presentacion registrada: id=%d; nombre=%s; fecha=%s; "
           "inicio=%02d:%02d %s; fin=%02d:%02d %s; consola=%d\n",
           evento.id, evento.nombre, evento.fecha,
           hora_en_doce(evento.inicio_min), evento.inicio_min % 60,
           evento.inicio_min < 720 ? "AM" : "PM",
           hora_en_doce(evento.fin_min), evento.fin_min % 60,
           evento.fin_min < 720 ? "AM" : "PM", evento.consola_id);
}

/* Carga las presentaciones y muestra sus datos y la consola asociada.
 * Entrada: conexion abierta. Retorno: ninguno; vuelve al submenu.
 */
void consultar_presentaciones(sqlite3 *db)
{
    Evento eventos[MAX_EVENTOS];
    int cantidad = 0;

    if (!datos_cargar_eventos(db, eventos, MAX_EVENTOS, &cantidad)) {
        return;
    }
    if (cantidad == 0) {
        puts("Todavia no hay presentaciones registradas.");
        return;
    }

    puts("\nPRESENTACIONES REGISTRADAS (ordenadas por fecha y hora)");
    for (int i = 0; i < cantidad; i++) {
        const Evento *evento = &eventos[i];
        printf("\nID: %d\nNombre: %s\nFecha: %s\n"
               "Inicio: %02d:%02d %s\nFin: %02d:%02d %s\nConsola: %d - %s\n",
               evento->id, evento->nombre, evento->fecha,
               hora_en_doce(evento->inicio_min), evento->inicio_min % 60,
               evento->inicio_min < 720 ? "AM" : "PM",
               hora_en_doce(evento->fin_min), evento->fin_min % 60,
               evento->fin_min < 720 ? "AM" : "PM",
               evento->consola_id, evento->consola_nombre);
    }
    printf("\nTotal de presentaciones: %d\n", cantidad);
}
