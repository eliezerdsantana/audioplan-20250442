#ifndef EQUIPOS_H
#define EQUIPOS_H

/* Agrupa los datos de un equipo del catalogo. */
typedef struct {
    int id;
    char nombre[81];
    char categoria[20];
    int canales;
    char estado[20];
    int activo;
} Equipo;

/* Inicia la captura de un equipo. No recibe argumentos ni devuelve un valor. */
void registrar_equipo(void);

#endif