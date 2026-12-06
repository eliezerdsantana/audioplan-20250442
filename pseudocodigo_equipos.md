# Pseudocódigo de edición, disponibilidad y búsqueda de equipos - AudioPlan

Autor: Eliezer Daniels Santana  
Matrícula: 2025-0442  
Fecha: 06/12/2026

## 1. Objetivo

Completar el catálogo de equipos sin perder la información que ya pertenece a una presentación. El identificador se mantiene fijo. La categoría y las entradas se pueden editar siempre que el cambio no invalide las reservas o las asignaciones existentes.

## 2. Menú de equipos

```text
REPETIR
    MOSTRAR "1. Registrar equipo"
    MOSTRAR "2. Consultar equipos"
    MOSTRAR "3. Editar equipo"
    MOSTRAR "4. Cambiar estado"
    MOSTRAR "5. Activar o dar de baja equipo"
    MOSTRAR "6. Buscar equipo por ID"
    MOSTRAR "7. Consultar equipos por nombre"
    MOSTRAR "0. Volver al menú principal"

    LEER opción
    SEGÚN opción HACER
        1: Registrar equipo
        2: Consultar equipos ordenados por ID
        3: Editar equipo
        4: Cambiar estado
        5: Cambiar marca de activo
        6: Buscar equipo por ID
        7: Consultar equipos ordenados por nombre
        0: Volver
        OTRO: Mostrar opción no válida
    FIN SEGÚN
HASTA QUE opción sea 0 o termine la entrada
```

## 3. Buscar y editar equipo

```text
PROCEDIMIENTO EditarEquipo
    LEER ID positivo
    CARGAR catálogo ordenado por ID
    BUSCAR ID mediante búsqueda binaria

    SI no existe
        MOSTRAR mensaje
        RETORNAR
    FIN SI

    MOSTRAR ficha encontrada
    LEER nombre y categoría válidos

    SI categoría es CONSOLA
        LEER capacidad entre 1 y 64
    SINO
        ASIGNAR capacidad = 0
    FIN SI

    INICIAR transacción
    CONSULTAR categoría actual, si tiene reservas y mayor canal asignado

    SI el equipo tiene reservas Y cambia de categoría
        CANCELAR transacción
        MOSTRAR motivo
        RETORNAR
    FIN SI

    SI capacidad nueva es menor al mayor canal asignado
        CANCELAR transacción
        MOSTRAR motivo
        RETORNAR
    FIN SI

    ACTUALIZAR nombre, categoría y capacidad mediante parámetros SQL
    SI la actualización se confirma
        CONFIRMAR transacción
        MOSTRAR equipo actualizado
    SINO
        CANCELAR transacción
        MOSTRAR error
    FIN SI
FIN PROCEDIMIENTO
```

La validación utiliza el número del mayor canal que tiene una asignación, no la cantidad de entradas ocupadas. Por ejemplo, si están ocupados los canales 1 y 8, una consola de 4 entradas no admite esa distribución.

## 4. Cambiar estado y dar de baja

```text
PROCEDIMIENTO CambiarEstado
    BUSCAR equipo por ID
    SI existe
        LEER estado (OPERATIVO, REVISION o FUERA_SERVICIO)
        INICIAR transacción
        ACTUALIZAR únicamente el estado
        CONFIRMAR si se actualizó correctamente
        SINO CANCELAR transacción
    FIN SI
FIN PROCEDIMIENTO

PROCEDIMIENTO CambiarActivo
    BUSCAR equipo por ID
    SI existe
        LEER 0 (dar de baja) o 1 (activar)
        INICIAR transacción
        ACTUALIZAR únicamente la marca de activo
        CONFIRMAR si se actualizó correctamente
        SINO CANCELAR transacción
    FIN SI
FIN PROCEDIMIENTO
```

Un equipo dado de baja permanece en el catálogo. Cambiar el estado o la marca de activo no elimina las reservas. Si una consola reservada deja de estar operativa o activa, la distribución debe avisar que no está disponible. La validación general de los demás equipos reservados se completará en el siguiente avance.

## 5. Búsqueda y ordenamiento

```text
FUNCIÓN BuscarID(arreglo ordenado por ID, ID)
    izquierda = 0
    derecha = cantidad - 1
    MIENTRAS izquierda <= derecha
        medio = izquierda + (derecha - izquierda) / 2
        SI arreglo[medio].ID == ID
            RETORNAR medio
        SINO SI arreglo[medio].ID < ID
            izquierda = medio + 1
        SINO
            derecha = medio - 1
        FIN SI
    FIN MIENTRAS
    RETORNAR -1
FIN FUNCIÓN

PROCEDIMIENTO ConsultarPorNombre
    CARGAR fichas
    ORDENAR con qsort y una función de comparación de nombres
    SI dos nombres coinciden, ordenar por ID
    RECORRER y mostrar fichas
FIN PROCEDIMIENTO
```

## 6. Pruebas previstas

- Buscar un ID que exista y uno inexistente.
- Editar un nombre y comprobar su persistencia al reiniciar.
- Rechazar una capacidad menor que el número de un canal ocupado.
- Rechazar el cambio de categoría de un equipo reservado.
- Cambiar el estado de la consola a FUERA_SERVICIO y consultar el montaje.
- Dar de baja y reactivar un equipo conservando sus reservas.
- Ampliar la capacidad de una consola y verificar que no se pierdan canales asignados.
- Mostrar el catálogo por ID y por nombre.
- Rechazar un nombre vacío y comprobar que la ficha anterior se conserva.

Apoyo: ChatGPT para organizar el pseudocódigo, sujeto a mi revisión y comprensión.
