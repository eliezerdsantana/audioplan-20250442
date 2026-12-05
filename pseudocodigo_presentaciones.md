# Pseudocódigo de presentaciones - AudioPlan

Proyecto final de Programación para Mecatrónicos - ITLA.
Fecha: 5 de diciembre de 2026.

Este bloque desarrolla ADMINISTRAR_PRESENTACIONES del algoritmo general.
Se implementará por avances, con revisión y pruebas antes de cada commit.

## 1. Datos y reglas

- Hasta 20 presentaciones guardadas, con identificadores positivos, únicos y que quepan en un int.
- Nombre de 1 a 80 bytes: sin caracteres de control ni contenido formado solo por espacios.
- Fecha con formato AAAA-MM-DD, año entre 1 y 9999 y día válido para su mes.
- Inicio y fin con formato HH:MM. Las horas van de 00:00 a 23:59.
- Cada presentación pertenece a un mismo día: el fin debe ser posterior al inicio.
- La consola debe existir, estar activa, ser CONSOLA y tener estado OPERATIVO.
- La creación guardará la presentación y la reserva de su consola en una misma transacción.
- Una reserva del mismo equipo y fecha se cruza con otra cuando:
  inicio_nuevo < fin_existente Y fin_nuevo > inicio_existente.
- Un evento que termina a las 20:00 es compatible con otro que comienza a las 20:00.

## 2. Menú de presentaciones

```text
PROCEDIMIENTO ADMINISTRAR_PRESENTACIONES
    REPETIR
        MOSTRAR "1. Registrar presentación"
        MOSTRAR "2. Consultar presentaciones"
        MOSTRAR "0. Volver al menú principal"
        LEER opcion

        SI terminó la entrada ENTONCES
            VOLVER
        FIN SI

        SEGÚN opcion
            1: REGISTRAR_PRESENTACION
            2: CONSULTAR_PRESENTACIONES
            0: VOLVER
            OTRA: MOSTRAR "Opción no válida"
        FIN SEGÚN
    HASTA elegir 0
FIN PROCEDIMIENTO
```

## 3. Registrar una presentación

```text
PROCEDIMIENTO REGISTRAR_PRESENTACION
    CONSULTAR las consolas activas y operativas
    SI falló la consulta ENTONCES
        MOSTRAR el motivo y VOLVER
    FIN SI
    SI no hay consolas que cumplan estas condiciones ENTONCES
        MOSTRAR "Registra una consola activa y operativa antes de continuar"
        VOLVER
    FIN SI
    MOSTRAR sus identificadores, nombres y cantidades de entradas

    LEER id, nombre, fecha, inicio, fin y consola_id
    SI terminó la entrada ENTONCES
        MOSTRAR el motivo y VOLVER sin guardar
    FIN SI

    COMPROBAR que id y consola_id sean enteros positivos que quepan en un int
    COMPROBAR que el nombre cumpla las reglas del catálogo
    VALIDAR la fecha con FECHA_VALIDA
    VALIDAR inicio y fin con HORA_VALIDA y convertirlos a minutos
    SI alguna comprobación falló O fin_minutos <= inicio_minutos ENTONCES
        MOSTRAR el motivo y VOLVER sin guardar
    FIN SI

    INICIAR una transacción
    SI no se pudo iniciar ENTONCES
        MOSTRAR el motivo y VOLVER
    FIN SI

    CONSULTAR si existe el id y cuántas presentaciones hay
    CONSULTAR el estado actual de la consola elegida
    CONSULTAR las reservas de esa consola en la misma fecha
    SI falló alguna consulta ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER
    FIN SI

    SI el id ya existe O se alcanzó el límite de 20 presentaciones ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER
    FIN SI
    SI la consola no existe, está inactiva, no es CONSOLA o no está OPERATIVO ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER
    FIN SI
    SI alguna reserva cumple inicio_nuevo < fin_existente Y fin_nuevo > inicio_existente ENTONCES
        CANCELAR la transacción
        MOSTRAR "La consola ya está reservada durante ese horario"
        VOLVER
    FIN SI

    GUARDAR la presentación y la reserva de su consola
    SI falló alguna escritura ENTONCES
        CANCELAR la transacción, MOSTRAR el motivo y VOLVER
    FIN SI

    CONFIRMAR la transacción
    SI se confirmó ENTONCES
        MOSTRAR "Presentación registrada"
    SINO
        CANCELAR la transacción y MOSTRAR el motivo
    FIN SI
FIN PROCEDIMIENTO
```

## 4. Validar fecha y horas

```text
FUNCIÓN FECHA_VALIDA(fecha)
    EXIGIR 10 caracteres, guiones en las posiciones de AAAA-MM-DD y dígitos en las demás
    SI el formato no coincide ENTONCES DEVOLVER 0

    EXTRAER año, mes y día
    SI año no está entre 1 y 9999 O mes no está entre 1 y 12 ENTONCES DEVOLVER 0

    dias_por_mes = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    SI año es divisible entre 400 O (es divisible entre 4 Y no entre 100) ENTONCES
        CAMBIAR los días de febrero a 29
    FIN SI

    DEVOLVER 1 si día está entre 1 y dias_por_mes[mes - 1]; en otro caso, 0
FIN FUNCIÓN

FUNCIÓN HORA_VALIDA(texto, minutos)
    EXIGIR 5 caracteres, dos puntos en la posición de HH:MM y dígitos en las demás
    SI el formato no coincide ENTONCES DEVOLVER 0

    EXTRAER hora y minuto
    SI hora no está entre 0 y 23 O minuto no está entre 0 y 59 ENTONCES DEVOLVER 0

    ESCRIBIR hora * 60 + minuto en minutos
    DEVOLVER 1
FIN FUNCIÓN
```

## 5. Consultar presentaciones

```text
PROCEDIMIENTO CONSULTAR_PRESENTACIONES
    CONSULTAR las presentaciones, ordenadas por fecha, hora de inicio e id
    SI ocurrió un error ENTONCES
        MOSTRAR el motivo y VOLVER
    FIN SI

    SI no hay presentaciones ENTONCES
        MOSTRAR "Todavía no hay presentaciones registradas"
    SINO
        PARA CADA presentación
            MOSTRAR id, nombre, fecha, inicio, fin e identificador y nombre de la consola
        FIN PARA
        MOSTRAR la cantidad total
    FIN SI
FIN PROCEDIMIENTO
```

## 6. Comprobaciones previstas

- Registrar "Ensayo de la banda", ID 1, fecha 2026-12-07, de 18:00 a 20:00 y consola 70: debe guardarse si está disponible.
- Repetir el ID 1: debe rechazarse y conservar la ficha anterior.
- Aceptar 2028-02-29 y rechazar 2026-02-29 y 2026-04-31.
- Rechazar horas como 25:00 o 18:60 y un fin igual o anterior al inicio.
- Intentar reservar la consola 70 el mismo día de 19:00 a 21:00: debe rechazarse por cruce.
- Reservarla de 20:00 a 21:00: debe aceptarse si no hay otra reserva incompatible.
- Rechazar consolas inexistentes, inactivas o no operativas y equipos de otra categoría.
- Rechazar la presentación número 21.
- Cerrar y abrir el programa: las presentaciones y reservas deben seguir disponibles.
- Simular un error de escritura en una base de prueba: no debe quedar una presentación o reserva guardada a medias.

Apoyo: ChatGPT para organizar el pseudocódigo, sujeto a mi revisión y comprensión.