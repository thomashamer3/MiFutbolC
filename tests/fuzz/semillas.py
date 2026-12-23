"""Vuelve a escribir el corpus inicial de fuzzing (tests/fuzz/corpus).

Las entradas que encontraron un defecto se guardan aparte, con nombre
"defecto_*", y este script no las toca.
"""
import json
import pathlib

AQUI = pathlib.Path(__file__).resolve().parent
CORPUS = AQUI / "corpus"
SYNC = AQUI.parent / "fixtures" / "sync_v2"


def guardar(objetivo, nombre, datos, selector=None):
    if isinstance(datos, (dict, list)):
        datos = json.dumps(datos, ensure_ascii=False)
    if isinstance(datos, str):
        datos = datos.encode("utf-8")
    if selector is not None:
        datos = bytes([selector]) + datos
    carpeta = CORPUS / objetivo
    carpeta.mkdir(parents=True, exist_ok=True)
    (carpeta / nombre).write_bytes(datos)


for i, texto in enumerate([
        "2024-02-29 18:30", "29/02/2024 18:30", "31/12/1999", "2024-13-45 99:99", "",
        "1, Titular azul", "1 - Titular azul", "https://sync.ejemplo.org:8443/api/",
        "http://127.0.0.1", "C:\\Users\\x\\imagen.png", "/tmp/a b/c.jpeg", "archivo.tar.gz",
        "Ñandú áéíóú ü", "<b>\"1\" & '2'</b>", "a;b|c&d`e$(f)", "   espacios   ", "\t\r\n",
        "%s%n%x", "x" * 700, "../../etc/passwd"]):
    guardar("fuzz_textos", f"texto_{i:02}", texto, selector=(63, 10, 0, 16)[i % 4])

clima = {
    "daily": {"sunrise": ["2024-02-02T06:12"], "sunset": ["2024-02-02T19:48"]},
    "hourly": {
        "time": [f"2024-02-02T{h:02}:00" for h in range(24)],
        "temperature_2m": [20.5 + h / 10 for h in range(24)],
        "apparent_temperature": [21.0] * 24,
        "precipitation": [0.0] * 23 + [1.5],
        "weather_code": [3] * 24,
        "wind_speed_10m": [11.2] * 24,
    },
}
guardar("fuzz_clima", "completo", clima)
guardar("fuzz_clima", "con_nulos", {"hourly": dict(clima["hourly"], temperature_2m=[None] * 24)})
guardar("fuzz_clima", "corto", {"hourly": {"time": ["2024-02-02T00:00"], "temperature_2m": []}})
guardar("fuzz_clima", "error", {"error": True, "reason": "Parameter out of range"})
guardar("fuzz_clima", "vacio", "")

partido = {
    "cancha": "Cancha 1", "fecha": "02/02/2024 11:30", "goles": 2, "asistencias": 1,
    "camiseta": "nombre 1", "resultado": "VICTORIA", "clima": "Despejado", "dia": "Tarde",
    "rendimiento_general": 8, "cansancio": 4, "estado_animo": 9, "comentario_personal": "Bien"}
lesion = {"id": 90, "jugador": "Yo", "tipo": "Esguince", "descripcion": "Tobillo", "fecha": "02/02/2024"}
estadistica = {"camiseta": "nombre 1", "goles": 3, "asistencias": 2, "partidos": 4,
               "victorias": 2, "empates": 1, "derrotas": 1}
for selector, (nombre, filas) in enumerate([
        ("camisetas", [{"id": 91, "nombre": "Nueva"}, {"id": 1, "nombre": "Repetida"}]),
        ("partidos", [partido, dict(partido, cancha="Otra", goles=-1, resultado="?")]),
        ("lesiones", [lesion]),
        ("estadisticas", [estadistica])]):
    guardar("fuzz_import_json", nombre, filas, selector)
    guardar("fuzz_import_json", nombre + "_objeto", {nombre: filas}, selector)
    guardar("fuzz_import_json", nombre + "_tipos", [{k: [v] for k, v in filas[0].items()}, None, 7], selector)

lineas = [
    ("camisetas_txt", "LISTADO\n91 - Nueva\n1 - Repetida\n"),
    ("partidos_txt", "LISTADO\nCancha 1 | 02/02/2024 11:30 | G:2 A:1 | nombre 1 | VICTORIA | "
                     "Clima: Despejado Dia: Tarde Rendimiento: 8\n"),
    ("lesiones_txt", "LISTADO\n90 - Yo | Esguince | Tobillo | 02/02/2024\n"),
    ("estadisticas_txt", "ESTADISTICAS\n\nnombre 1 | G:3 A:2 P:4 V:2 E:1 D:1\n"),
    ("camisetas_csv", "id,nombre\n91,Nueva\n1,Repetida\n"),
    ("partidos_csv", "Cancha,Fecha,Goles,Asistencias,Camiseta,Resultado,Clima,Dia,Rend,Cans,Animo,Com\n"
                     "Cancha 1,02/02/2024 11:30,2,1,nombre 1,VICTORIA,Despejado,Tarde,8,4,9,Bien\n"),
    ("lesiones_csv", "id,jugador,tipo,descripcion,fecha\n90,Yo,Esguince,Tobillo,02/02/2024\n"),
    ("estadisticas_csv", "camiseta,g,a,p,v,e,d\nnombre 1,3,2,4,2,1,1\n"),
]
for nombre, celdas in [
        ("camisetas_html", ["91", "Nueva"]),
        ("partidos_html", ["Cancha 1", "02/02/2024 11:30", "2", "1", "nombre 1", "VICTORIA",
                           "Despejado", "Tarde", "8", "4", "9", "Bien"]),
        ("lesiones_html", ["90", "Yo", "Esguince", "Tobillo", "02/02/2024"]),
        ("estadisticas_html", ["nombre 1", "3", "2", "4", "2", "1", "1"])]:
    fila = "<tr>" + "".join(f"<td>{c}</td>" for c in celdas) + "</tr>"
    lineas.append((nombre, f"<table><tr><th>x</th></tr>{fila}{fila}</table>"))
for selector, (nombre, texto) in enumerate(lineas):
    guardar("fuzz_import_texto", nombre, texto, selector)
    guardar("fuzz_import_texto", nombre + "_cortado", texto[:len(texto) * 2 // 3], selector)

entidades = ["partido", "camiseta", "cancha", "botin"]
for archivo in sorted(SYNC.glob("*.json")):
    selector = next((i for i, e in enumerate(entidades) if archivo.stem.startswith(e)), None)
    if selector is not None:
        texto = archivo.read_text(encoding="utf-8")
        guardar("fuzz_sync", archivo.stem, texto, selector)
        pagina = {"items": [json.loads(texto)], "next_cursor": None, "has_more": False}
        guardar("fuzz_sync", archivo.stem + "_pagina", pagina, 0x80 | selector)

historial = [
    {"id": 1, "tipo": t, "tabla": "camiseta", "registro_id": 2, "descripcion": "x",
     "snapshot_before": json.dumps({"id": 2, "nombre": "Vieja", "sorteada": 0}),
     "snapshot_after": "", "timestamp": "2024-02-02 11:30:00"} for t in (0, 1, 2)]
for t, entrada in enumerate(historial):
    guardar("fuzz_guardados", f"deshacer_{t}", [entrada], 0)
guardar("fuzz_guardados", "recordatorios", [
    {"id": 1, "fecha": "02/02/2024", "nota": "Pagar cancha", "tematica": "Pagos",
     "periodicidad": 1, "fecha_fin": "02/03/2024"}, 5], 1)
guardar("fuzz_guardados", "colecciones", {
    "colecciones": [{"id": 1, "nombre": "Retro", "descripcion": "x", "fecha_creacion": "2024-02-02"}],
    "inventario": [{"id": 1, "tipo": 1, "nombre": "Botines", "estado": 1, "valor": 10.5,
                    "fecha_compra": "2024-02-02", "camiseta_id": 1}],
    "relaciones": [{"coleccion_id": 1, "inventario_id": 1}]}, 2)
guardar("fuzz_guardados", "idioma", {"menu_exit": "Salir %s", "otra": 3, "": "vacia"}, 3)
