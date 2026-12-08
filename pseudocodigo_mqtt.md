# Pseudocódigo de avisos MQTT - AudioPlan

Autor: Eliezer Daniels Santana | 2025-0442

## 1. Publicar estado de un montaje

```text
LEER ID de presentación
CARGAR reporte del montaje desde SQLite
SI no existe o no se puede cargar, retornar
FORMAR mensaje "MONTAJE;ID;ESTADO"
CONECTAR al broker local
ESPERAR confirmación de conexión hasta 5 segundos
SI la conexión se establece
    PUBLICAR en audioplan/montajes con QoS 0, sin retención
    PROCESAR eventos hasta que se envíe el mensaje o se agote el tiempo
    MOSTRAR resultado
SINO mostrar error
LIBERAR cliente y recursos
```

QoS 0 no garantiza entrega al receptor. El historial HTTP es independiente.

## 2. Modo de escucha

```text
ABRIR SQLite
INICIAR biblioteca MQTT
CONFIGURAR manejador Ctrl+C que solo activa una bandera
MIENTRAS bandera de salida no esté activa
    CREAR cliente con contexto de base de datos
    CONECTAR al broker
    AL CONECTAR solicitar suscripción a audioplan/equipos con QoS 0
    AL CONFIRMAR suscripción mostrar que está escuchando
    PROCESAR mensajes mientras haya conexión y no se solicite salir
    SI pasa el tiempo sin suscripción, finalizar el intento
    DESCONECTAR y liberar cliente
    SI no se solicitó salir, esperar dos segundos y volver a conectar
FIN MIENTRAS
LIBERAR biblioteca MQTT y cerrar base
```

## 3. Recibir y guardar un aviso

```text
VERIFICAR tópico, longitud y ausencia de bytes nulos
RECHAZAR avisos retenidos
DESCOMPONER "EQUIPO;ID;ESTADO"
VALIDAR ID positivo, sin desbordamiento y estado permitido
INICIAR transacción de escritura
BUSCAR equipo
SI no existe, cancelar
SI tiene ese mismo estado, cancelar y mostrar aviso repetido
ACTUALIZAR estado del equipo
INSERTAR aviso con ID, estado anterior, estado nuevo y fecha
SI ambas operaciones funcionan, confirmar
SINO cancelar
```

No se borran las reservas. La siguiente consulta del reporte detecta los equipos no operativos.

## 4. Casos de prueba previstos

- Publicar el estado de un montaje y recibirlo con un suscriptor.
- Cambiar una consola de OPERATIVO a FUERA_SERVICIO desde otro cliente.
- Consultar el reporte y observar que informa el conflicto.
- Enviar dos veces el mismo estado; solo un cambio queda registrado.
- Rechazar ID inexistente, ID inválido y estado desconocido.
- Detener y reiniciar el broker; verificar que se recupera la suscripción.
- Cerrar con Ctrl+C y recuperar estado al reiniciar.

Apoyo: ChatGPT para organizar el algoritmo; sujeto a mi revisión y comprensión.
