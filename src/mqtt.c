/*
 * Programacion para mecatronicos - AudioPlan
 * Eliezer Daniels Santana | 2025-0442
 * Comunicacion MQTT local mediante libmosquitto.
 */
#include "mqtt.h"
#include "datos.h"
#include "entrada.h"
#include "eventos.h"
#include "reportes.h"
#include <mosquitto.h>
#include <limits.h>
#include <stdbool.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#define BROKER "127.0.0.1"
#define PUERTO 1883
#define TOPICO_EQUIPOS "audioplan/equipos"
#define TOPICO_MONTAJES "audioplan/montajes"

typedef struct {
    sqlite3 *db;
    int conectado;
    int suscrito;
    int fallo;
    int publicado;
} ContextoMQTT;

static volatile sig_atomic_t detener = 0;

/* El manejador de senal solo cambia una bandera; el bucle libera los recursos. */
static void detener_escucha(int senal)
{
    (void)senal;
    detener = 1;
}

/* Valida todos los bytes, incluyendo el separador y el rango del ID. */
int mqtt_interpretar_aviso(const void *mensaje, size_t longitud, int *id, char estado[20])
{
    const unsigned char *p = mensaje;
    size_t i = 7;
    int numero = 0;
    if (p == NULL || longitud <= i || longitud >= 64 ||
        memchr(p,'\0',longitud) != NULL || memcmp(p,"EQUIPO;",i) != 0)
        return 0;
    size_t inicio = i;
    while (i < longitud && p[i] >= '0' && p[i] <= '9') {
        int digito = p[i] - '0';
        if (numero > (INT_MAX - digito) / 10) return 0;
        numero = numero * 10 + digito;
        i++;
    }
    if (i == inicio || numero <= 0 || i == longitud || p[i++] != ';' ||
        longitud - i == 0 || longitud - i >= 20) return 0;
    char texto[20];
    memcpy(texto,p+i,longitud-i);
    texto[longitud-i]='\0';
    if (strcmp(texto,"OPERATIVO") != 0 && strcmp(texto,"REVISION") != 0 &&
        strcmp(texto,"FUERA_SERVICIO") != 0) return 0;
    *id = numero;
    strcpy(estado,texto);
    return 1;
}

/* Valida un mensaje recibido y registra solo cambios efectivos. */
static void recibir(struct mosquitto *cliente, void *obj, const struct mosquitto_message *m)
{
    (void)cliente;
    ContextoMQTT *ctx = obj;
    int id;
    char estado[20];
    if (m->topic == NULL || strcmp(m->topic,TOPICO_EQUIPOS) != 0 ||
        m->retain || m->payloadlen < 0 ||
        !mqtt_interpretar_aviso(m->payload,(size_t)m->payloadlen,&id,estado)) {
        puts("Aviso MQTT invalido o retenido: descartado.");
    } else {
        int resultado = datos_registrar_aviso(ctx->db,id,estado);
        if (resultado == 1)
            printf("Aviso registrado: equipo %d -> %s.\n",id,estado);
        else if (resultado == 2)
            printf("Aviso repetido: equipo %d ya esta en %s.\n",id,estado);
        else
            printf("Aviso rechazado: equipo %d.\n",id);
    }
    fflush(stdout);
}

static void conectar(struct mosquitto *cliente, void *obj, int codigo)
{
    ContextoMQTT *ctx = obj;
    if (codigo != 0) {
        printf("Broker rechazo la conexion (%d).\n",codigo);
        ctx->fallo = 1;
        return;
    }
    ctx->conectado = 1;
    /* Una conexion con base de datos corresponde al modo de escucha. */
    if (ctx->db && mosquitto_subscribe(cliente,NULL,TOPICO_EQUIPOS,0) != MOSQ_ERR_SUCCESS)
        ctx->fallo = 1;
}

static void suscribir(struct mosquitto *cliente, void *obj, int mid,
                      int cantidad, const int *qos)
{
    (void)cliente;
    (void)mid;
    ContextoMQTT *ctx = obj;
    if (cantidad != 1 || qos == NULL || qos[0] != 0) {
        ctx->fallo = 1;
        return;
    }
    ctx->suscrito = 1;
    puts("Suscrito a audioplan/equipos. Esperando avisos (Ctrl+C para salir).");
    fflush(stdout);
}

static void publicado(struct mosquitto *cliente, void *obj, int mid)
{
    (void)cliente;
    (void)mid;
    ContextoMQTT *ctx = obj;
    ctx->publicado = 1;
}

static void desconectar(struct mosquitto *cliente, void *obj, int codigo)
{
    (void)cliente;
    ContextoMQTT *ctx = obj;
    ctx->conectado = 0;
    if (codigo != 0) ctx->fallo = 1;
}

static struct mosquitto *crear_cliente(ContextoMQTT *ctx)
{
    struct mosquitto *cliente = mosquitto_new(NULL,true,ctx);
    if (cliente != NULL) {
        mosquitto_connect_callback_set(cliente,conectar);
        mosquitto_disconnect_callback_set(cliente,desconectar);
        mosquitto_message_callback_set(cliente,recibir);
        mosquitto_subscribe_callback_set(cliente,suscribir);
        mosquitto_publish_callback_set(cliente,publicado);
    }
    return cliente;
}

static void cerrar_cliente(struct mosquitto *cliente)
{
    mosquitto_disconnect(cliente);
    mosquitto_destroy(cliente);
}

/* No usa espera activa: da tiempo al broker para reiniciarse. */
static void esperar_reconexion(void)
{
#ifdef _WIN32
    Sleep(2000);
#else
    sleep(2);
#endif
}

int mqtt_escuchar(sqlite3 *db)
{
    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        puts("No se pudo iniciar MQTT.");
        return 0;
    }
    detener = 0;
    if (signal(SIGINT,detener_escucha) == SIG_ERR) {
        mosquitto_lib_cleanup();
        return 0;
    }
    int correcto = 1;
    while (!detener) {
        ContextoMQTT ctx = {0};
        ctx.db = db;
        struct mosquitto *cliente = crear_cliente(&ctx);
        if (cliente == NULL) { correcto = 0; break; }
        int codigo = mosquitto_connect(cliente,BROKER,PUERTO,15);
        time_t inicio = time(NULL);
        while (!detener && codigo == MOSQ_ERR_SUCCESS && !ctx.fallo) {
            codigo = mosquitto_loop(cliente,200,1);
            if (!ctx.suscrito && difftime(time(NULL),inicio) >= 5) {
                ctx.fallo = 1;
            }
        }
        cerrar_cliente(cliente);
        if (!detener) {
            printf("Conexion MQTT interrumpida. Reintentando en 2 segundos.\n");
            fflush(stdout);
            esperar_reconexion();
        }
    }
    signal(SIGINT,SIG_DFL);
    mosquitto_lib_cleanup();
    puts("Escucha MQTT finalizada.");
    return correcto;
}

void mqtt_publicar_montaje(sqlite3 *db)
{
    long id;
    Reporte r;
    char mensaje[64];
    consultar_presentaciones(db);
    if (entrada_entero("ID de presentacion: ",1,INT_MAX,&id) != 1 ||
        !reporte_cargar(db,(int)id,&r)) return;
    snprintf(mensaje,sizeof mensaje,"MONTAJE;%ld;%s",id,reporte_estado(&r));
    reporte_liberar(&r);

    if (mosquitto_lib_init() != MOSQ_ERR_SUCCESS) {
        puts("No se pudo iniciar MQTT.");
        return;
    }
    ContextoMQTT ctx = {0};
    struct mosquitto *cliente = crear_cliente(&ctx);
    if (cliente == NULL) {
        puts("No se pudo crear el cliente MQTT.");
        mosquitto_lib_cleanup();
        return;
    }
    int codigo = mosquitto_connect(cliente,BROKER,PUERTO,15);
    time_t inicio = time(NULL);
    while (codigo == MOSQ_ERR_SUCCESS && !ctx.conectado && !ctx.fallo &&
           difftime(time(NULL),inicio) < 5)
        codigo = mosquitto_loop(cliente,200,1);
    if (codigo == MOSQ_ERR_SUCCESS && ctx.conectado && !ctx.fallo) {
        codigo = mosquitto_publish(cliente,NULL,TOPICO_MONTAJES,(int)strlen(mensaje),mensaje,0,false);
        inicio = time(NULL);
        while (codigo == MOSQ_ERR_SUCCESS && !ctx.publicado && !ctx.fallo &&
               difftime(time(NULL),inicio) < 5)
            codigo = mosquitto_loop(cliente,200,1);
    }
    if (ctx.publicado)
        printf("Publicado por MQTT (QoS 0, sin acuse): %s\n",mensaje);
    else
        puts("No se pudo publicar el aviso MQTT. Verifica que el broker este activo.");
    cerrar_cliente(cliente);
    mosquitto_lib_cleanup();
}
