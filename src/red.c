/*
 * Programacion para mecatronicos - AudioPlan
 * Eliezer Daniels Santana | 2025-0442
 */
#include "red.h"
#include "mqtt.h"
#include "datos.h"
#include "entrada.h"
#include <curl/curl.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define URL_CATALOGO "http://127.0.0.1:8080/equipos.csv"
#define URL_REPORTES "http://127.0.0.1:8080/reportes"
#define LIMITE_RESPUESTA 32768

typedef struct {
    char texto[LIMITE_RESPUESTA];
    size_t usado;
    long codigo;
    sqlite3_int64 reintento;
} RespuestaHTTP;

/* Callback: agrega cada fragmento de la respuesta sin desbordar el arreglo. */
static size_t recibir(char *datos, size_t tam, size_t cantidad, void *contexto)
{
    RespuestaHTTP *r = contexto;
    size_t bytes;
    if (tam != 0 && cantidad > (sizeof r->texto - 1 - r->usado) / tam) {
        return 0;
    }
    bytes = tam * cantidad;
    memcpy(r->texto + r->usado, datos, bytes);
    r->usado += bytes;
    r->texto[r->usado] = '\0';
    return bytes;
}

/* Interpreta Retry-After en segundos o como fecha HTTP. */
static size_t recibir_cabecera(char *datos, size_t tam, size_t cantidad, void *contexto)
{
    RespuestaHTTP *r = contexto;
    const char prefijo[] = "retry-after:";
    size_t bytes = tam * cantidad;
    if (bytes >= sizeof prefijo - 1 && bytes < 128) {
        size_t i;
        for (i = 0; i < sizeof prefijo - 1; i++) {
            if (tolower((unsigned char)datos[i]) != prefijo[i]) {
                return bytes;
            }
        }
        char valor[128], *fin;
        long segundos;
        memcpy(valor, datos + i, bytes - i);
        valor[bytes - i] = '\0';
        valor[strcspn(valor, "\r\n")] = '\0';
        errno = 0;
        segundos = strtol(valor, &fin, 10);
        int convertido = fin != valor;
        while (isspace((unsigned char)*fin)) fin++;
        sqlite3_int64 ahora = (sqlite3_int64)time(NULL);
        if (errno == 0 && convertido && *fin == '\0' && segundos >= 0 &&
            ahora >= 0 && segundos <= LLONG_MAX - ahora) {
            r->reintento = ahora + segundos;
        } else {
            time_t fecha = curl_getdate(valor, NULL);
            if (fecha != (time_t)-1) r->reintento = (sqlite3_int64)fecha;
        }
    }
    return bytes;
}

static int peticion_http(const char *url, const char *mensaje, RespuestaHTTP *r)
{
    CURL *curl;
    CURLcode resultado = CURLE_FAILED_INIT;
    struct curl_slist *cabeceras = NULL;
    *r = (RespuestaHTTP){0};
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        puts("No se pudo iniciar libcurl.");
        return 0;
    }
    curl = curl_easy_init();
    if (!curl) goto salida;
    if (curl_easy_setopt(curl, CURLOPT_URL, url) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 3L) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_NOPROXY, "*") != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, recibir) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, r) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, recibir_cabecera) != CURLE_OK ||
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, r) != CURLE_OK) goto salida;
    if (mensaje != NULL) {
        cabeceras = curl_slist_append(NULL, "Content-Type: application/json");
        if (!cabeceras ||
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, mensaje) != CURLE_OK ||
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)strlen(mensaje)) != CURLE_OK) goto salida;
    }
    resultado = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &r->codigo);
salida:
    curl_slist_free_all(cabeceras);
    if (curl) curl_easy_cleanup(curl);
    curl_global_cleanup();
    if (resultado != CURLE_OK) {
        printf("Error de transferencia: %s\n", curl_easy_strerror(resultado));
        return 0;
    }
    printf("Respuesta HTTP: %ld\n", r->codigo);
    return r->codigo >= 200 && r->codigo < 300 && memchr(r->texto, '\0', r->usado) == NULL;
}

static int entero_csv(const char *texto, int minimo, int maximo, int *numero)
{
    char *fin;
    long valor;
    errno = 0;
    if (!isdigit((unsigned char)*texto)) return 0;
    valor = strtol(texto, &fin, 10);
    if (errno || *fin || valor < minimo || valor > maximo) return 0;
    *numero = (int)valor;
    return 1;
}

/* Divide cinco campos CSV; permite comas y comillas dobles dentro de un nombre citado. */
static int dividir_csv(const char *linea, char campos[5][81])
{
    for (int campo = 0; campo < 5; campo++) {
        size_t n = 0;
        int citado = *linea == '"';
        if (citado) linea++;
        while (*linea) {
            if (citado && *linea == '"') {
                linea++;
                if (*linea != '"') {
                    citado = 0;
                    break;
                }
            } else if (!citado && *linea == ',') {
                break;
            } else if (!citado && *linea == '"') {
                return 0;
            }
            if (n >= 80 || iscntrl((unsigned char)*linea)) return 0;
            campos[campo][n++] = *linea++;
        }
        if (citado || n == 0) return 0;
        campos[campo][n] = '\0';
        if (campo < 4) {
            if (*linea++ != ',') return 0;
        } else if (*linea != '\0') return 0;
    }
    return 1;
}

static int categoria_valida(const char *s)
{
    return !strcmp(s,"CONSOLA") || !strcmp(s,"MICROFONO") || !strcmp(s,"DI") ||
           !strcmp(s,"INSTRUMENTO") || !strcmp(s,"OTRO");
}

static int estado_valido(const char *s)
{
    return !strcmp(s,"OPERATIVO") || !strcmp(s,"REVISION") || !strcmp(s,"FUERA_SERVICIO");
}

/* Valida cada fila antes de permitir una sola escritura en SQLite. */
static int interpretar_catalogo(char *texto, Equipo equipos[], int *cantidad)
{
    char *linea = texto;
    int fila = 0, n = 0;
    while (*linea) {
        char *siguiente = strchr(linea, '\n');
        if (siguiente != NULL) *siguiente++ = '\0';
        size_t largo = strlen(linea);
        if (largo && linea[largo-1] == '\r') linea[largo-1] = '\0';
        fila++;
        if (fila == 1) {
            if (strcmp(linea, "id,nombre,categoria,entradas,estado") != 0) goto invalido;
        } else {
            char campos[5][81];
            Equipo q = {0};
            if (n >= MAX_EQUIPOS || !dividir_csv(linea, campos) ||
                !entero_csv(campos[0],1,INT_MAX,&q.id) ||
                !categoria_valida(campos[2]) || !entero_csv(campos[3],0,64,&q.canales) ||
                !estado_valido(campos[4]) ||
                (!strcmp(campos[2],"CONSOLA") ? q.canales == 0 : q.canales != 0) ||
                strspn(campos[1]," ") == strlen(campos[1])) goto invalido;
            for (int i = 0; i < n; i++) if (equipos[i].id == q.id) goto invalido;
            strcpy(q.nombre, campos[1]);
            strcpy(q.categoria, campos[2]);
            strcpy(q.estado, campos[4]);
            q.activo = 1;
            equipos[n++] = q;
        }
        if (siguiente == NULL) break;
        linea = siguiente;
    }
    *cantidad = n;
    if (n > 0) return 1;
invalido:
    printf("CSV invalido o vacio en fila %d. No se modifico el catalogo.\n",fila);
    return 0;
}

static void importar(sqlite3 *db)
{
    RespuestaHTTP r;
    Equipo equipos[MAX_EQUIPOS];
    int cantidad;
    if (peticion_http(URL_CATALOGO,NULL,&r) &&
        interpretar_catalogo(r.texto,equipos,&cantidad) &&
        datos_importar_catalogo(db,equipos,cantidad)) {
        printf("Catalogo importado: %d equipos.\n",cantidad);
    } else {
        puts("Importacion no confirmada.");
    }
}

/* Reenvia exactamente el resumen y el ID registrados, nunca la version actual del montaje. */
static void enviar_reporte(sqlite3 *db, int id)
{
    EnvioHTTP e;
    RespuestaHTTP r;
    char mensaje[512], esperado[64];
    sqlite3_int64 ahora = (sqlite3_int64)time(NULL);
    if (!datos_cargar_envio(db,id,&e)) return;
    if (e.confirmado) {
        puts("Este reporte ya fue confirmado.");
        return;
    }
    if (ahora < e.reintento_en) {
        printf("Espera %lld segundos antes de reintentar.\n",(long long)(e.reintento_en-ahora));
        return;
    }
    snprintf(mensaje,sizeof mensaje,
             "{\"id\":%d,\"evento_id\":%d,\"revision\":%d,\"requeridos\":%d,"
             "\"asignados\":%d,\"capacidad\":%d,\"conflictos\":%d,\"estado\":\"%s\"}",
             e.id,e.evento_id,e.revision,e.requeridos,e.asignados,e.capacidad,e.conflictos,
             e.completo ? "COMPLETO" : "CON_FALTANTES");
    snprintf(esperado,sizeof esperado,"OK;%d",id);
    int correcto = peticion_http(URL_REPORTES,mensaje,&r);
    while (r.usado && (r.texto[r.usado-1]=='\n' || r.texto[r.usado-1]=='\r')) {
        r.texto[--r.usado] = '\0';
    }
    if (correcto && !strcmp(r.texto,esperado)) {
        if (datos_actualizar_envio(db,id,1,0)) {
            printf("Reporte %d confirmado y marcado ENVIADO.\n",id);
        } else {
            puts("Confirmacion recibida, pero falta guardar el estado local; reintenta el mismo ID.");
        }
    } else {
        ahora = (sqlite3_int64)time(NULL);
        sqlite3_int64 espera = r.reintento > ahora ? r.reintento : ahora + 5;
        if (!datos_actualizar_envio(db,id,0,espera)) {
            puts("No se pudo guardar la espera; el reporte permanece pendiente.");
        }
        printf("Reporte %d PENDIENTE. Reintenta con el mismo ID despues de %lld segundos.\n",
               id,(long long)(espera-ahora));
    }
}

static void nuevo_reporte(sqlite3 *db)
{
    long evento;
    int id;
    Reporte r;
    consultar_presentaciones(db);
    if (entrada_entero("ID de presentacion: ",1,INT_MAX,&evento) != 1 ||
        !reporte_cargar(db,(int)evento,&r)) return;
    int guardado = datos_crear_envio(db,&r,&id);
    reporte_liberar(&r);
    if (guardado) {
        printf("Nueva revision registrada: reporte %d.\n",id);
        enviar_reporte(db,id);
    }
}

void menu_red(sqlite3 *db)
{
    long opcion;
    int leido;
    do {
        puts("\nCOMUNICACIONES");
        puts("1. Importar catalogo HTTP GET");
        puts("2. Enviar nuevo reporte HTTP POST");
        puts("3. Reintentar reporte pendiente");
        puts("4. Consultar historial HTTP");
        puts("5. Publicar estado del montaje por MQTT");
        puts("6. Consultar avisos MQTT recibidos");
        puts("0. Volver");
        leido = entrada_entero("Elige una opcion: ",0,6,&opcion);
        if (leido == -1) return;
        if (leido == 0) { puts("Opcion no valida."); continue; }
        switch (opcion) {
        case 1: importar(db); break;
        case 2: nuevo_reporte(db); break;
        case 3: {
            long id;
            datos_listar_envios(db);
            if (entrada_entero("ID del reporte: ",1,INT_MAX,&id)==1) enviar_reporte(db,(int)id);
            break;
        }
        case 4: datos_listar_envios(db); break;
        case 5: mqtt_publicar_montaje(db); break;
        case 6: datos_listar_avisos(db); break;
        }
    } while (leido == 0 || opcion != 0);
}
