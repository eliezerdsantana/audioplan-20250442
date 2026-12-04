# Pseudocódigo inicial de AudioPlan

Proyecto final de Programación para Mecatrónicos - ITLA.
Fecha: 4 de diciembre de 2026.

Este es el diseño inicial para trabajar por etapas. El primer avance de código se centrará en abrir la base, registrar equipos y consultarlos. Las funciones posteriores se muestran como llamadas generales: su algoritmo se detallará antes de implementarlas.

## 1. Algoritmo general

```text
INICIO AUDIOPLAN
    ABRIR la base de datos local

    SI no se pudo abrir la base ENTONCES
        MOSTRAR el motivo del error
        FINALIZAR con resultado de error
    FIN SI

    CREAR las tablas necesarias si todavía no existen

    SI ocurrió un error al preparar las tablas ENTONCES
        MOSTRAR el motivo del error
        CERRAR la base
        FINALIZAR con resultado de error
    FIN SI

    opcion = -1

    MIENTRAS opcion sea diferente de 0
        MOSTRAR el menú principal
        LEER opcion

        SI terminó la entrada de datos ENTONCES
            opcion = 0
        SINO
            SI opcion no es una opción válida ENTONCES
                MOSTRAR "Opción no válida"
            SINO
                SEGÚN opcion
                    1: ADMINISTRAR_EQUIPOS
                    2: ADMINISTRAR_PRESENTACIONES
                    3: PLANIFICAR_CANALES
                    4: REVISAR_MONTAJE
                    5: CONSULTAR_REPORTES
                    6: IMPORTAR_CATALOGO_HTTP
                    7: ENVIAR_REPORTES_HTTP
                    8: PUBLICAR_ESTADO_MQTT
                    9: ESCUCHAR_ESTADOS_MQTT
                    0: MOSTRAR "Cerrando AudioPlan"
                FIN SEGÚN
            FIN SI
        FIN SI
    FIN MIENTRAS

    CERRAR la base de datos
    SI ocurrió un error al cerrar ENTONCES
        MOSTRAR el motivo
        FINALIZAR con resultado de error
    FIN SI
    FINALIZAR correctamente
FIN AUDIOPLAN
```

## 2. Primera parte: catálogo de equipos

```text
PROCEDIMIENTO ADMINISTRAR_EQUIPOS
    MOSTRAR "1. Registrar equipo"
    MOSTRAR "2. Consultar equipos"
    MOSTRAR "0. Volver al menú principal"
    LEER opcion_equipos

    SEGÚN opcion_equipos
        1: REGISTRAR_EQUIPO
        2: CONSULTAR_EQUIPOS
        0: VOLVER
        OTRA: MOSTRAR "Opción no válida"
    FIN SEGÚN
FIN PROCEDIMIENTO

PROCEDIMIENTO REGISTRAR_EQUIPO
    LEER id, nombre, categoria, canales y estado

    SI id no es un entero positivo ENTONCES
        MOSTRAR "Identificador no válido"
        VOLVER sin guardar
    FIN SI

    SI nombre está vacío, contiene solo espacios,
       tiene caracteres de control o supera 80 bytes ENTONCES
        MOSTRAR "Nombre no válido"
        VOLVER sin guardar
    FIN SI

    SI categoria no pertenece a las categorías permitidas ENTONCES
        MOSTRAR "Categoría no válida"
        VOLVER sin guardar
    FIN SI

    SI categoria = "CONSOLA" ENTONCES
        SI canales no es un entero entre 1 y 64 ENTONCES
            MOSTRAR "La consola necesita de 1 a 64 entradas"
            VOLVER sin guardar
        FIN SI
    SINO
        SI canales es diferente de 0 ENTONCES
            MOSTRAR "Solo las consolas declaran entradas"
            VOLVER sin guardar
        FIN SI
    FIN SI

    SI estado no pertenece a los estados permitidos ENTONCES
        MOSTRAR "Estado no válido"
        VOLVER sin guardar
    FIN SI

    INICIAR una transacción
    SI no se pudo iniciar ENTONCES
        MOSTRAR el motivo del error
        VOLVER
    FIN SI

    CONSULTAR si ya existe el id y cuántos equipos hay registrados
    SI la consulta falló, el id ya existe o se alcanzaron 100 equipos ENTONCES
        CANCELAR la transacción
        MOSTRAR el motivo
        VOLVER sin guardar
    FIN SI

    GUARDAR el equipo como activo

    SI se guardó correctamente ENTONCES
        CONFIRMAR la transacción
        SI se confirmó correctamente ENTONCES
            MOSTRAR "Equipo registrado"
        SINO
            CANCELAR la transacción
            MOSTRAR el motivo del error
        FIN SI
    SINO
        CANCELAR la transacción
        MOSTRAR el motivo del error
    FIN SI
FIN PROCEDIMIENTO

PROCEDIMIENTO CONSULTAR_EQUIPOS
    CONSULTAR los equipos guardados, ordenados por id
    SI ocurrió un error ENTONCES
        MOSTRAR el motivo
        VOLVER
    FIN SI

    SI no hay equipos ENTONCES
        MOSTRAR "Todavía no hay equipos registrados"
    SINO
        PARA CADA equipo consultado
            MOSTRAR id, nombre, categoria, canales, estado y activo
        FIN PARA
    FIN SI
FIN PROCEDIMIENTO
```

Categorías: CONSOLA, MICROFONO, DI, INSTRUMENTO y OTRO.
Estados: OPERATIVO, REVISION y FUERA_SERVICIO.

## 3. Comprobaciones del primer algoritmo

- Registrar una consola con ID 1, nombre «Consola de ensayo», 8 entradas y estado OPERATIVO: debe guardarse y aparecer en la consulta.
- Intentar registrar de nuevo el ID 1: debe rechazarse y conservar el registro original.
- Registrar una consola con 0 entradas: debe rechazarse.
- Cerrar y volver a abrir el programa: los equipos guardados deben seguir disponibles.

## 4. Forma de trabajo

1. Revisar y comprender este pseudocódigo.
2. Registrar este diseño como primer avance en Git.
3. Implementar únicamente la primera parte en C.
4. Compilar, probarla en la computadora del estudiante y explicar su funcionamiento.
5. Registrar ese avance en otro commit.
6. Detallar el algoritmo de la siguiente parte cuando corresponda y repetir el proceso.

Los cambios posteriores del diseño también se registrarán. Las subopciones de edición, bajas y búsqueda se incorporarán en avances posteriores del catálogo.

Apoyo: ChatGPT para organizar y redactar el pseudocódigo, sujeto a revisión y comprensión del estudiante.
