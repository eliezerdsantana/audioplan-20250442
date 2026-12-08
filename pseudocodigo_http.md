# Pseudocódigo de comunicación HTTP - AudioPlan

Autor: Eliezer Daniels Santana | 2025-0442
Fecha: 07/12/2026

## Importar catálogo (GET)

INICIO
    Iniciar libcurl
    GET http://127.0.0.1:8080/equipos.csv
    Acumular respuesta mediante callback con límite de bytes
    Validar conexión, transferencia y código HTTP 2xx
    Validar encabezado CSV y todos los campos de cada fila
    Rechazar IDs duplicados, categorías, estados o capacidades inválidos
    Iniciar transacción SQLite
    POR cada equipo
        Comprobar límite de catálogo y reservas existentes
        Rechazar cambio de categoría reservada, estado no operativo nuevo
        o reducción que deje canales asignados fuera de rango
        Insertar o actualizar conservando marca de activo
    FIN PARA
    Confirmar todos los cambios o cancelar la totalidad ante un error
    Liberar recursos libcurl
FIN

## Enviar reporte (POST)

INICIO
    Cargar reporte completo de la presentación
    Guardar resumen y número de revisión en SQLite como pendiente
    Obtener ID único del reporte
    Construir JSON con ID, evento, revisión, canales, conflictos y estado
    POST http://127.0.0.1:8080/reportes
    SI transferencia correcta, código HTTP 2xx y respuesta exacta OK;ID
        Marcar revisión como ENVIADO
    SINO
        Conservar la revisión PENDIENTE
        Registrar el próximo intento según Retry-After o espera de 5 segundos
    FIN SI
FIN

## Reintentar

- Buscar el ID pendiente en SQLite.
- Rechazar si ya fue confirmado o todavía no termina la espera.
- Reenviar exactamente el resumen guardado, sin generar otra revisión.
- Actualizar la confirmación solo si el servidor devuelve OK con el mismo ID.

## Pruebas

- GET de catálogo válido; CSV inválido y conflicto con una reserva sin cambios parciales.
- POST correcto y verificación de la confirmación.
- Simular HTTP 503 con Retry-After y reintentar exactamente el mismo ID.
- Apagar el servidor y comprobar que se guarda la revisión pendiente.
- Consultar el historial y comprobar persistencia.

Apoyo: ChatGPT para organizar el algoritmo.
