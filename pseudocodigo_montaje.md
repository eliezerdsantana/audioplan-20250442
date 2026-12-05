# Pseudocódigo de fuentes y canales - AudioPlan

Proyecto final de Programación para Mecatrónicos - ITLA.
Fecha: 5 de diciembre de 2026.

Este diseño desarrolla PLANIFICAR_CANALES y la revisión local del montaje.
Se revisará antes de implementar las operaciones en C, por avances funcionales.

## 1. Qué representa cada dato

- Equipo: objeto del catálogo, como una consola o un micrófono.
- Presentación: evento con fecha, horario y una consola reservada.
- Fuente de audio: señal o grupo de señales que necesita entradas de esa consola, como voz, teclado o batería.
- Canal: número de una entrada de la consola seleccionada para la presentación.
- Asignación: relación entre una fuente de la presentación y un canal de su consola.

El programa no deducirá cuántos canales necesita una fuente por su nombre.
El usuario indicará expresamente esa cantidad. Registrar una fuente no asignará canales automáticamente.

## 2. Datos y reglas

- Cada fuente tendrá ID positivo único en el catálogo de fuentes, presentación, nombre y cantidad de canales requeridos.
- Los identificadores deberán caber en un int. El ID de una fuente y el de un equipo pertenecen a conjuntos distintos.
- Se admitirán hasta 32 fuentes por presentación.
- El nombre tendrá de 1 a 80 bytes; no podrá contener caracteres de control ni estar formado solo por espacios.
- Cada fuente podrá requerir de 1 a 64 canales.
- La suma de canales requeridos podrá superar la capacidad de la consola: se conservará la necesidad para mostrar los faltantes.
- Un canal asignado deberá estar entre 1 y la capacidad actual de la consola, cuyo máximo es 64.
- Un canal tendrá como máximo una fuente en la misma presentación. Otra presentación podrá utilizar el mismo número de canal en su propia distribución.
- Una fuente podrá quedar parcialmente asignada, pero no recibirá más canales de los que requiere.
- Una operación que falle conservará los datos anteriores. Los cambios se validarán dentro de una transacción antes de confirmarse.
- Las fuentes y sus asignaciones se guardarán en SQLite y se recuperarán al abrir el programa.

## 3. Matriz de asignaciones

Se utilizará una matriz de hasta 32 filas por 64 columnas durante la consulta y la validación.
Cada fila corresponderá a una fuente cargada; cada columna, a un canal.

- matriz[fila][canal - 1] = 1: esa fuente tiene asignado ese canal.
- matriz[fila][canal - 1] = 0: no tiene esa asignación.
- La posición de una fila no será el ID de la fuente; se buscará la fila correspondiente en el arreglo de fuentes.
- La suma de una fila indicará los canales asignados a la fuente.
- La suma de una columna indicará cuántas fuentes utilizan el canal; nunca deberá superar 1.
- Las columnas que excedan la capacidad de la consola no podrán utilizarse.

SQLite conservará las relaciones entre presentación, fuente y canal. La matriz se reconstruirá a partir de esos registros.

```text
PROCEDIMIENTO CARGAR_MONTAJE(presentacion_id)
    CONSULTAR la presentación y su consola
    SI no existen O falló la consulta ENTONCES
        MOSTRAR el motivo y VOLVER con error
    FIN SI

    CONTAR las fuentes de la presentación y comprobar el límite de 32
    RESERVAR memoria para las fuentes que se van a cargar, si hay alguna
    SI falló la reserva de memoria ENTONCES
        MOSTRAR el motivo y VOLVER con error
    FIN SI

    CARGAR las fuentes y ordenar el arreglo por ID
    INICIALIZAR la matriz con ceros
    CONSULTAR las asignaciones de la misma presentación
    PARA CADA asignación
        BUSCAR la fila de su fuente en el arreglo ordenado
        COMPROBAR que la fuente pertenezca a la presentación
        COMPROBAR el rango del canal y que no esté ocupado
        SI hay una relación inválida ENTONCES
            LIBERAR la memoria y VOLVER con error, sin mostrar una distribución parcial
        FIN SI
        ESCRIBIR 1 en matriz[fila][canal - 1]
    FIN PARA

    ENTREGAR los datos completos para la operación solicitada
FIN PROCEDIMIENTO
```

La operación que reciba los datos deberá liberar su memoria al terminar, también ante un error.
La lectura de presentación, fuentes y asignaciones utilizará una misma transacción para obtener una distribución coherente. Si la operación ya abrió una transacción de escritura, se utilizará esa misma; no se iniciará otra dentro de ella.

## 4. Menú previsto

```text
PROCEDIMIENTO PLANIFICAR_CANALES
    MOSTRAR las presentaciones disponibles
    LEER y validar presentacion_id
    COMPROBAR que la presentación exista

    REPETIR
        MOSTRAR la presentación seleccionada y su consola
        MOSTRAR "1. Registrar fuente"
        MOSTRAR "2. Consultar fuentes"
        MOSTRAR "3. Asignar canal"
        MOSTRAR "4. Cambiar canal"
        MOSTRAR "5. Retirar canal"
        MOSTRAR "6. Ver distribución y faltantes"
        MOSTRAR "7. Cambiar consola"
        MOSTRAR "0. Volver al menú principal"
        LEER opcion
        SI terminó la entrada ENTONCES VOLVER

        SEGÚN opcion
            1: REGISTRAR_FUENTE(presentacion_id)
            2: CONSULTAR_FUENTES(presentacion_id)
            3: ASIGNAR_CANAL(presentacion_id)
            4: CAMBIAR_CANAL(presentacion_id)
            5: RETIRAR_CANAL(presentacion_id)
            6: MOSTRAR_DISTRIBUCION(presentacion_id)
            7: CAMBIAR_CONSOLA(presentacion_id)
            0: VOLVER
            OTRA: MOSTRAR "Opción no válida"
        FIN SEGÚN
    HASTA elegir 0
FIN PROCEDIMIENTO
```

## 5. Registrar y consultar fuentes

```text
PROCEDIMIENTO REGISTRAR_FUENTE(presentacion_id)
    LEER id, nombre y canales_requeridos
    VALIDAR identificador positivo, nombre y cantidad entre 1 y 64
    SI terminó la entrada O algún dato es inválido ENTONCES
        MOSTRAR el motivo y VOLVER sin guardar
    FIN SI

    INICIAR una transacción de escritura
    COMPROBAR que la presentación exista
    COMPROBAR que no exista otra fuente con ese ID y que haya menos de 32 en la presentación
    SI falló alguna comprobación ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER
    FIN SI

    GUARDAR la fuente vinculada a la presentación
    CONFIRMAR la transacción
    SI falló una escritura O la confirmación ENTONCES
        CANCELAR la transacción y MOSTRAR el motivo
    SINO
        MOSTRAR "Fuente registrada"
    FIN SI
FIN PROCEDIMIENTO

PROCEDIMIENTO CONSULTAR_FUENTES(presentacion_id)
    CARGAR_MONTAJE(presentacion_id)
    SI falló la carga ENTONCES VOLVER
    SI no hay fuentes ENTONCES
        MOSTRAR "Todavía no hay fuentes registradas para esta presentación"
    SINO
        PARA CADA fuente
            SUMAR su fila de la matriz para obtener canales_asignados
            pendientes = canales_requeridos - canales_asignados
            MOSTRAR ID, nombre, requeridos, asignados y pendientes
        FIN PARA
    FIN SI
    LIBERAR los recursos de la consulta
FIN PROCEDIMIENTO
```

## 6. Asignar, cambiar y retirar canales

```text
PROCEDIMIENTO ASIGNAR_CANAL(presentacion_id)
    MOSTRAR las fuentes de la presentación y los canales libres
    LEER y validar fuente_id y canal
    SI terminó la entrada O algún dato es inválido ENTONCES VOLVER

    INICIAR una transacción de escritura y volver a cargar el montaje
    COMPROBAR que la consola esté activa y operativa
    COMPROBAR que la fuente pertenezca a esta presentación
    COMPROBAR que el canal esté entre 1 y la capacidad de la consola
    COMPROBAR que el canal esté libre y que la fuente no tenga ya todos sus canales
    SI falló alguna comprobación ENTONCES
        CANCELAR la transacción, LIBERAR los recursos, MOSTRAR el motivo y VOLVER sin cambios
    FIN SI

    GUARDAR la relación entre presentación, fuente y canal
    CONFIRMAR la transacción y MOSTRAR el resultado
    SI falló el guardado O la confirmación ENTONCES CANCELAR la transacción
    LIBERAR los recursos de la operación
FIN PROCEDIMIENTO

PROCEDIMIENTO CAMBIAR_CANAL(presentacion_id)
    MOSTRAR la distribución actual
    LEER y validar fuente_id, canal_actual y canal_nuevo
    SI terminó la entrada O algún dato es inválido ENTONCES VOLVER
    INICIAR una transacción de escritura y volver a cargar el montaje
    COMPROBAR que la consola esté activa y operativa
    COMPROBAR que el canal actual pertenezca a esa fuente en esta presentación
    COMPROBAR que el canal nuevo esté dentro de la capacidad de la consola
    SI el canal nuevo es igual al actual ENTONCES
        CANCELAR la transacción, LIBERAR los recursos y MOSTRAR "La asignación ya utiliza ese canal"
        VOLVER sin cambios
    FIN SI
    COMPROBAR que el canal nuevo esté libre
    SI falló alguna comprobación ENTONCES
        CANCELAR la transacción, LIBERAR los recursos, MOSTRAR el motivo y VOLVER sin cambios
    FIN SI

    SUSTITUIR el canal actual por el nuevo
    CONFIRMAR la transacción y MOSTRAR el resultado
    SI falló la escritura O la confirmación ENTONCES CANCELAR la transacción
    LIBERAR los recursos de la operación
FIN PROCEDIMIENTO

PROCEDIMIENTO RETIRAR_CANAL(presentacion_id)
    MOSTRAR la distribución actual
    LEER y validar fuente_id y canal
    SI terminó la entrada O algún dato es inválido ENTONCES VOLVER
    INICIAR una transacción de escritura
    COMPROBAR que la asignación exista y pertenezca a esa fuente y presentación
    SI no existe ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER sin cambios
    FIN SI

    ELIMINAR únicamente esa asignación
    CONFIRMAR la transacción y MOSTRAR el resultado
    SI falló la escritura O la confirmación ENTONCES CANCELAR la transacción
FIN PROCEDIMIENTO
```

Retirar una asignación no eliminará la fuente ni reducirá su cantidad requerida: ese canal volverá a contarse como pendiente.
Las restricciones de SQLite también impedirán asignar un mismo canal a dos fuentes de una presentación.

## 7. Cambiar la consola de una presentación

```text
PROCEDIMIENTO CAMBIAR_CONSOLA(presentacion_id)
    MOSTRAR las consolas activas y operativas
    LEER y validar consola_nueva_id
    SI terminó la entrada O algún dato es inválido ENTONCES VOLVER
    INICIAR una transacción de escritura
    CONSULTAR la presentación, la consola actual, la consola nueva y las asignaciones
    SI es la misma consola ENTONCES
        CANCELAR la transacción y MOSTRAR "La presentación ya utiliza esa consola"
        VOLVER sin cambios
    FIN SI

    COMPROBAR que la consola nueva exista, esté activa, sea CONSOLA y esté OPERATIVO
    COMPROBAR que esté disponible en la fecha y el horario de la presentación
    COMPROBAR que ningún canal ya asignado supere la capacidad de la consola nueva
    SI falló alguna comprobación ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER sin cambios
    FIN SI

    ACTUALIZAR la consola de la presentación
    RESERVAR la consola nueva y RETIRAR la reserva de la consola sustituida
    CONSERVAR las fuentes y todas las asignaciones de canales existentes
    CONFIRMAR la transacción y MOSTRAR el resultado
    SI falló cualquier escritura O la confirmación ENTONCES
        CANCELAR la transacción para conservar la consola y las reservas anteriores
    FIN SI
FIN PROCEDIMIENTO
```

La revisión de horarios excluirá las reservas de la propia presentación al comprobar la consola nueva.
Si la consola nueva ya estaba reservada como equipo adicional de esa presentación, se reutilizará esa reserva sin duplicarla.

## 8. Mostrar distribución y faltantes de canales

```text
PROCEDIMIENTO MOSTRAR_DISTRIBUCION(presentacion_id)
    CARGAR_MONTAJE(presentacion_id)
    SI falló la carga ENTONCES VOLVER

    requeridos = 0
    asignados = 0
    PARA CADA fuente
        SUMAR su demanda a requeridos
        SUMAR su fila de la matriz a asignados
    FIN PARA
    pendientes = requeridos - asignados
    faltantes_por_capacidad = MAXIMO(0, requeridos - capacidad_consola)

    PARA canal DESDE 1 HASTA capacidad_consola
        SUMAR la columna correspondiente
        SI la suma es 0 ENTONCES
            MOSTRAR canal y "LIBRE"
        SINO
            MOSTRAR canal y la fuente que lo utiliza
        FIN SI
    FIN PARA

    MOSTRAR capacidad, requeridos, asignados, pendientes y faltantes_por_capacidad
    SI no hay fuentes ENTONCES MOSTRAR "Registra al menos una fuente para planificar el montaje"
    LIBERAR los recursos de la consulta
FIN PROCEDIMIENTO
```

Pendientes y faltantes por capacidad no son lo mismo. Con 10 canales requeridos y una consola de 8, antes de asignar habrá 10 pendientes y una insuficiencia de capacidad de 2. Tras asignar correctamente 8, quedarán 2 pendientes.

Esta distribución alimentará la revisión general del montaje. El estado COMPLETO también exigirá revisar los equipos reservados y sus conflictos; tener todas las fuentes asignadas no bastará por sí solo.
Las reservas de equipos adicionales y el historial de reportes se detallarán en el siguiente bloque de diseño.

## 9. Comprobaciones previstas

1. Registrar una fuente, cerrar y abrir: debe conservarse en la presentación correspondiente.
2. Rechazar IDs repetidos, nombres vacíos, demandas de 0 o 65 y la fuente número 33 de un mismo evento.
3. Registrar demandas que sumen más de la capacidad de la consola: deben conservarse para mostrar los faltantes.
4. Asignar un canal libre a una fuente: debe reflejarse en la matriz y en SQLite.
5. Rechazar un canal ocupado, fuera de rango o una asignación que exceda la demanda de una fuente, conservando la distribución anterior.
6. Rechazar una fuente de otra presentación, aunque su ID exista.
7. Asignar el mismo número de canal en dos presentaciones distintas: debe admitirse cuando sus respectivas reservas de equipos sean compatibles.
8. Cambiar un canal por otro libre: debe liberarse el anterior y mantenerse el total asignado.
9. Intentar un cambio hacia un canal ocupado: el canal original debe conservarse.
10. Retirar un canal: debe quedar libre y aumentar en uno los pendientes de su fuente.
11. Demostración de 10 canales requeridos sobre consola de 8: tras asignar 8, deben quedar exactamente 2 pendientes.
12. Cambiar a una consola de 16 disponible y completar las asignaciones 9 y 10: deben quedar 0 pendientes de canales.
13. Rechazar una consola menor si alguna asignación existente queda fuera de su capacidad; conservar la consola y las reservas anteriores.
14. Rechazar el cambio hacia una consola ya reservada durante ese horario.
15. Simular un fallo SQL: las operaciones de cambio no deben quedar aplicadas a medias.
16. Dos procesos que intenten asignar un mismo canal: solo una operación podrá confirmarse.

Apoyo: ChatGPT para organizar el pseudocódigo, sujeto a mi revisión y comprensión.
