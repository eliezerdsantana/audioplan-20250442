/*
 * Programacion para mecatronicos - AudioPlan
 * Autor: Eliezer Daniels Santana
 * Matricula: 2025-0442
 * Fecha: 05/12/2026
 * Repositorio: https://github.com/eliezerdsantana/audioplan-20250442
 */

#ifndef ENTRADA_H
#define ENTRADA_H

#include <stddef.h>

/* Lee una linea y quita el salto final; descarta el exceso si no cabe.
 * Entrada: pregunta, destino y capacidad en bytes, incluido el cero final.
 * Retorno: 1 si se leyo completa, 0 si no cabe, -1 si no se recibio una linea.
 */
int entrada_linea(const char *pregunta, char *destino, size_t capacidad);

/* Lee un entero decimal dentro del rango indicado.
 * Entrada: pregunta, limites y direccion donde escribir el numero.
 * Retorno: 1 si es valido, 0 si es invalido, -1 si no se recibio una linea.
 */
int entrada_entero(const char *pregunta, long minimo, long maximo, long *valor);

/* Lee un nombre de hasta 80 bytes y explica los errores de validacion.
 * Entrada: pregunta y destino con espacio para 81 bytes.
 * Retorno: 1 si se copio, 0 si es invalido, -1 si no se recibio una linea.
 */
int entrada_nombre(const char *pregunta, char nombre[81]);

#endif