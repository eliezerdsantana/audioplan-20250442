"""Servidor local de demostracion HTTP de AudioPlan (Python 3, sin dependencias)."""
import argparse
import json
from http.server import BaseHTTPRequestHandler, HTTPServer

CATALOGO = """id,nombre,categoria,entradas,estado
501,Consola digital 16,CONSOLA,16,OPERATIVO
502,Microfono vocal,MICROFONO,0,OPERATIVO
503,"DI, estereo",DI,0,OPERATIVO
"""
parser = argparse.ArgumentParser()
parser.add_argument("--fallar-una-vez", action="store_true")
parser.add_argument("--csv-invalido", action="store_true")
parser.add_argument("--csv-conflicto", action="store_true")
args = parser.parse_args()
recibidos = {}
fallo = args.fallar_una_vez

class Handler(BaseHTTPRequestHandler):
    def responder(self, codigo, texto, tipo="text/plain", espera=None):
        cuerpo = texto.encode("utf-8")
        self.send_response(codigo)
        self.send_header("Content-Type", tipo + "; charset=utf-8")
        self.send_header("Content-Length", str(len(cuerpo)))
        if espera is not None:
            self.send_header("Retry-After", str(espera))
        self.end_headers()
        self.wfile.write(cuerpo)

    def do_GET(self):
        if self.path != "/equipos.csv":
            return self.responder(404, "Ruta inexistente")
        cuerpo = CATALOGO
        if args.csv_invalido:
            cuerpo += "504,Consola invalida,CONSOLA,0,OPERATIVO\n"
        if args.csv_conflicto:
            cuerpo += "70,Consola reducida,CONSOLA,1,OPERATIVO\n"
        self.responder(200, cuerpo, "text/csv")

    def do_POST(self):
        global fallo
        if self.path != "/reportes":
            return self.responder(404, "Ruta inexistente")
        try:
            n = int(self.headers.get("Content-Length", "0"))
            if not 1 <= n <= 4096:
                raise ValueError
            dato = json.loads(self.rfile.read(n))
            campos = ("id","evento_id","revision","requeridos","asignados","capacidad","conflictos")
            if not all(type(dato[k]) is int for k in campos):
                raise ValueError
            if dato["id"] < 1 or dato["evento_id"] < 1 or dato["revision"] < 1:
                raise ValueError
            if dato["estado"] not in ("COMPLETO","CON_FALTANTES"):
                raise ValueError
        except (ValueError, KeyError, TypeError):
            return self.responder(400, "Reporte invalido")
        id_ = dato["id"]
        if fallo:
            fallo = False
            return self.responder(503, "Intenta nuevamente", espera=3)
        if id_ in recibidos and recibidos[id_] != dato:
            return self.responder(409, "ID asociado a otro contenido")
        recibidos[id_] = dato
        print("Reporte confirmado:", dato, flush=True)
        self.responder(200, f"OK;{id_}")

print("AudioPlan HTTP: http://127.0.0.1:8080", flush=True)
try:
    HTTPServer(("127.0.0.1", 8080), Handler).serve_forever()
except KeyboardInterrupt:
    print("\nServidor detenido.")
