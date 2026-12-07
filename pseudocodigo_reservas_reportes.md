# Pseudocódigo de reservas y reporte del montaje

Autor: Eliezer Daniels Santana
Matrícula: 2025-0442
Fecha: 07/12/2026

## Reservar equipo

INICIO
    Leer ID de la presentación e ID del equipo
    Iniciar transacción
    Comprobar que existen presentación y equipo
    Rechazar si el equipo no está activo y operativo
    Rechazar si ya está reservado para la misma presentación
    Buscar otras reservas del mismo equipo en la misma fecha
    SI inicio_otro < fin_actual Y fin_otro > inicio_actual
        Rechazar por horario coincidente
        Cancelar transacción
    SINO
        Insertar reserva y confirmar transacción
    FIN SI
FIN

El final de una presentación puede ser igual al inicio de la siguiente sin producir conflicto.

## Retirar reserva

- Leer el identificador del equipo reservado.
- Rechazar si corresponde a la consola principal o no existe.
- Retirar la reserva adicional en una transacción.

## Reporte del montaje

INICIO
    Cargar presentación, consola, fuentes, matriz y reservas en una transacción de lectura
    Sumar la demanda de las fuentes
    Sumar las asignaciones por fila
    pendientes = requeridos - asignados
    libres = capacidad - asignados
    faltantes = máximo(0, requeridos - capacidad)
    PARA cada equipo reservado
        Verificar activo, estado operativo y cruce de horarios
        Mostrar todos los conflictos encontrados
    FIN PARA
    Verificar que la reserva de la consola principal existe
    SI existen fuentes Y pendientes = 0 Y faltantes = 0 Y no hay conflictos
        Estado = COMPLETO
    SINO
        Estado = CON_FALTANTES
    FIN SI
    Mostrar reporte por consola, fuente, canal y equipo reservado
    Guardar en reporte_ID.txt
    Liberar memoria
FIN

## Pruebas

- Rechazar una reserva repetida, de un equipo inactivo o no operativo.
- Rechazar una reserva con horarios coincidentes.
- Admitir horarios consecutivos.
- Proteger la reserva de la consola principal.
- Detectar en el reporte un equipo reservado que pasa a FUERA_SERVICIO.
- Retirar una reserva adicional y comprobar el nuevo reporte.
- Verificar que el archivo de reporte y la base de datos conservan la información.

Apoyo: ChatGPT para organizar y revisar el algoritmo y la implementación.
