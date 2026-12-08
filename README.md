# AudioPlan

Planificador de montaje y canales de audio para presentaciones musicales.

**Autor:** Eliezer Daniels Santana | **Matrícula:** 2025-0442
Programación para Mecatrónicos, ITLA. Proyecto final en C11.

## Qué hace

- Registra, consulta, busca, ordena y edita equipos, conservando el historial de reservas.
- Registra presentaciones con fecha, horario y consola; detecta cruces de reservas.
- Registra fuentes de audio y distribuye sus entradas en una matriz de canales.
- Rechaza canales repetidos y asignaciones fuera de capacidad.
- Reserva equipos adicionales y valida disponibilidad, cruces y faltantes.
- Genera reportes en consola y archivos de texto.
- Guarda los datos y las revisiones de reportes en SQLite.
- Importa un catálogo CSV con HTTP GET y envía un resumen JSON con HTTP POST.
- Conserva reportes pendientes y permite reintentar sin cambiar su ID ni revisión.
- Publica estados de montaje y recibe avisos de equipos por MQTT, con historial y reconexión.

AudioPlan no mezcla ni procesa audio, no controla físicamente una consola y no predice automáticamente el equipo necesario. El usuario organiza su propio montaje.

## Dependencias y compilación

GCC con C11, SQLite3, libcurl, libmosquitto y GNU Make. Python 3 y un broker Mosquitto sirven para las pruebas de red locales.

### Windows: MSYS2 UCRT64

Abrir la terminal **UCRT64**, no MINGW32 ni MSYS, e instalar las dependencias que falten:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-curl mingw-w64-ucrt-x86_64-mosquitto mingw-w64-ucrt-x86_64-python make
```

Entrar a la carpeta del repositorio y ejecutar:

```bash
make
./audioplan.exe
```

También se puede compilar desde PowerShell si GCC y las bibliotecas UCRT64 están en PATH:

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic src/main.c src/entrada.c src/datos.c src/equipos.c src/eventos.c src/montaje.c src/reportes.c src/red.c src/mqtt.c -lsqlite3 -lcurl -lmosquitto -o audioplan.exe
.\audioplan.exe
```

### Linux (Debian/Ubuntu)

```bash
sudo apt install build-essential libsqlite3-dev libcurl4-openssl-dev libmosquitto-dev mosquitto mosquitto-clients python3
make
./audioplan
```

La base se crea como `audioplan.db` en el directorio desde el que se ejecuta. Ejecutar ambas instancias desde la raíz del proyecto para que usen la misma base. No se necesita internet para la demostración una vez instaladas las dependencias.

## Demostración local

### Montaje

1. Registrar una consola activa y operativa con capacidad de 8 entradas y un micrófono.
2. Crear una presentación y seleccionar la consola.
3. En Montaje y canales, registrar una voz (1 canal) y un teclado (2 canales).
4. Asignar canal 1 a la voz y 2 y 3 al teclado.
5. Reservar el micrófono, consultar el reporte y exportarlo.
6. Intentar asignar un canal ocupado y reservar en horarios superpuestos.
7. Cambiar el estado de un equipo reservado y consultar el reporte otra vez.

Si existe una base anterior, conservarla. Para una demostración nueva se puede trabajar desde una carpeta distinta, ejecutando el binario por su ruta completa, para que se cree una base separada.

### HTTP

En una terminal UCRT64 (o una que tenga Python 3), desde el repositorio:

```bash
python tools/servidor_http.py --fallar-una-vez
```

En AudioPlan, menú 4:

1. Importar catálogo: deben recibirse 3 equipos y HTTP 200.
2. Enviar un reporte de una presentación registrada: el primer POST devuelve HTTP 503; SQL guarda la revisión como PENDIENTE.
3. Esperar los segundos indicados, elegir reintentar y usar el mismo ID.
4. Consultar historial: la misma revisión debe estar ENVIADO.

El servidor de demostración usa `127.0.0.1:8080`. Las opciones `--csv-invalido` y `--csv-conflicto` permiten probar rechazos (la segunda presupone una consola reservada con ID 70 y canales asignados incompatibles). Su memoria de IDs recibidos dura mientras esté ejecutándose. El cliente conserva revisiones en SQLite.

### MQTT

Usar terminales UCRT64 o PowerShell con sus ejecutables disponibles. Si el broker ya está activo en el puerto local 1883, no iniciar otro.

Terminal 1:

```bash
mosquitto -c tools/mosquitto-local.conf -v
```

Terminal 2, en la raíz del repositorio:

```bash
./audioplan.exe --escuchar
```

Esperar el aviso de suscripción. En Linux sustituir `./audioplan.exe` por `./audioplan`.

Terminal 3 (ejemplo con un equipo existente de ID 70):

```bash
mosquitto_pub -h 127.0.0.1 -t audioplan/equipos -m "EQUIPO;70;FUERA_SERVICIO"
```

Repetir el comando: el segundo aviso no debe duplicar el registro. Consultar el reporte del montaje y el historial de avisos (menú Comunicaciones, opción 6). Recuperar el estado cuando corresponda:

```bash
mosquitto_pub -h 127.0.0.1 -t audioplan/equipos -m "EQUIPO;70;OPERATIVO"
```

Para recibir el resultado de la publicación de un montaje:

```bash
mosquitto_sub -h 127.0.0.1 -t audioplan/montajes -v
```

En AudioPlan (instancia del menú), elegir Comunicaciones → 5 y el ID de la presentación. El suscriptor debe mostrar `MONTAJE;ID;COMPLETO` o `MONTAJE;ID;CON_FALTANTES`.

Detener el broker con Ctrl+C y reiniciarlo; la instancia de escucha reintenta cada 2 segundos y recupera su suscripción. Para cerrar la escucha presionar Ctrl+C.

El broker de ejemplo solo escucha en loopback y acepta conexiones locales anónimas; no utilizar esta configuración como servicio expuesto a internet. MQTT QoS 0 no garantiza la entrega ni recupera mensajes perdidos mientras un cliente está desconectado.

## Organización del código

| Módulo | Responsabilidad |
|---|---|
| main | Menús y selección del modo de escucha |
| entrada | Lectura y validación de datos |
| equipos | Catálogo, búsqueda y ordenamiento |
| eventos | Presentaciones y horarios |
| montaje | Fuentes, matriz de asignaciones y reservas |
| datos | Sentencias SQL parametrizadas, persistencia y transacciones |
| reportes | Cálculo, validación y exportación del montaje |
| red | HTTP, interpretación CSV y revisiones/envíos |
| mqtt | Publicación, recepción, validación y reconexión |

Los pseudocódigos documentan cada avance. Consultar PRUEBAS.md para los casos de verificación.

## Fuentes y apoyo

- [SQLite: documentación C](https://www.sqlite.org/c3ref/intro.html)
- [libcurl](https://curl.se/libcurl/c/)
- [Eclipse Mosquitto: API C](https://mosquitto.org/api/)
- [MSYS2](https://www.msys2.org/)
- [Python: http.server](https://docs.python.org/3/library/http.server.html)

Se utilizó ChatGPT como apoyo para el pseudocódigo, revisión de errores y pruebas.
