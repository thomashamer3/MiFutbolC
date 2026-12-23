"""Pruebas de mutacion: cambia un operador del modulo y mira si algun test falla.

    python tests/mutacion.py --build build/release import.c db.c --cantidad 30

No toca el codigo fuente: compila la version mutada aparte y la enlaza antes que
la biblioteca. Los tests de un modulo son los que incluyen su .h. Un mutante que
no cambia el comportamiento se anota en tests/mutantes_equivalentes.txt con la
clave que muestra el informe y una explicacion, y no cuenta en el puntaje.
"""
import argparse
import json
import os
import random
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
EQUIVALENTES = RAIZ / "tests" / "mutantes_equivalentes.txt"
SUITES = ("unit", "integration", "regression", "database", "security", "portability")
MODULOS = ("utils.c", "db.c", "import.c", "undo.c", "recordatorios.c", "clima_diferido.c", "torneo.c",
           "temporada.c", "financiamiento.c", "partido.c", "equipo.c", "export_ods.c")

REGLAS = (
    (r"==", ("!=",)), (r"!=", ("==",)), (r"<=", ("<", ">")), (r">=", (">", "<")),
    (r"(?<![<\-])<(?![<=])", ("<=", ">=")), (r"(?<![>\-])>(?![>=])", (">=", "<=")),
    (r"&&", ("||",)), (r"\|\|", ("&&",)),
    (r"(?<=[\w)\]] )\+(?= [\w(])", ("-",)), (r"(?<=[\w)\]] )-(?= [\w(])", ("+",)),
    (r"(?<=[\w)\]] )\*(?= [\w(])", ("/",)), (r"(?<=[\w)\]] )/(?= [\w(])", ("*",)),
    (r"\+\+", ("--",)), (r"\+=", ("-=",)), (r"-=", ("+=",)),
    (r"(?<=return )1(?=;)", ("0",)), (r"(?<=return )0(?=;)", ("1",)),
    (r"(?<=\()!(?=[\w(])", ("",)), (r"\bbreak;(?=\s*$)", (";",)),
)


def solo_codigo(texto):
    """Mismo largo, con comentarios, cadenas y directivas en blanco."""
    patron = r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|^[ \t]*#(?:\\\n|[^\n])*'
    return re.sub(patron, lambda m: re.sub(r"[^\n]", " ", m.group(0)), texto, flags=re.S | re.M)


def sin_ganchos(texto):
    """Rangos entre #ifdef UNIT_TEST y su #endif: no llegan al usuario."""
    rangos, pila, pos = [], [], 0
    for linea in texto.splitlines(keepends=True):
        limpia = linea.strip()
        if re.match(r"#\s*if", limpia):
            pila.append(pos if re.match(r"#\s*ifdef\s+(UNIT_TEST|_MSC_VER)", limpia) else None)
        elif re.match(r"#\s*(endif|else|elif)", limpia) and pila:
            inicio = pila.pop()
            if inicio is not None:
                rangos.append((inicio, pos))
            if not limpia.startswith("#endif"):
                pila.append(None)
        pos += len(linea)
    return rangos


def mutantes(modulo):
    texto = (RAIZ / modulo).read_bytes().decode("utf-8").replace("\r\n", "\n")
    codigo = solo_codigo(texto)
    fuera = sin_ganchos(texto)
    lineas = texto.split("\n")
    vistos = {}
    for patron, cambios in REGLAS:
        for m in re.finditer(patron, codigo, flags=re.M):
            if any(a <= m.start() < b for a, b in fuera):
                continue
            numero = texto.count("\n", 0, m.start())
            for cambio in cambios:
                base = f"{modulo}|{lineas[numero].strip()}|{m.group(0)}->{cambio or 'nada'}"
                vistos[base] = vistos.get(base, 0) + 1
                clave = f"{base}|{vistos[base]}"
                yield {"modulo": modulo, "linea": numero + 1, "clave": clave,
                       "texto": texto[:m.start()] + cambio + texto[m.end():]}


def ninja(build, objetivo):
    salida = subprocess.run(["ninja", "-C", str(build), "-t", "commands", objetivo], check=True,
                            capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    return [l for l in salida.splitlines() if l.strip()]


def limpiar_orden(orden):
    """Deja solo la llamada al compilador que CMake envuelve en cmd o sh."""
    envuelta = re.match(r'^.*?cmd(?:\.exe)? /C "(.*)"\s*$', orden)
    orden = envuelta.group(1) if envuelta else orden
    partes = [p.strip() for p in orden.split("&&")]
    con_o = [p for p in partes if " -o " in p]
    return (con_o or partes)[0]


def partir(orden):
    return [p.strip('"') for p in shlex.split(orden.replace("\\", "/"), posix=True)]


class Preparacion:
    def __init__(self, build, modulos):
        self.build = build
        self.compilar = {}
        self.enlazar = {}
        self.tests = {}
        for m in modulos:
            cabecera = f'#include "{Path(m).stem}.h"'
            self.tests[m] = [
                f.stem for f in sorted((RAIZ / "tests").glob("**/test_*.c"))
                if (f.parent.name in SUITES or f.parent.name == "tests")
                and f.stem != "test_recorrido_menus" and cabecera in f.read_text(encoding="utf-8")]
            # Primero los que llevan el nombre del modulo: suelen detectarlo antes.
            self.tests[m].sort(key=lambda t: Path(m).stem not in t)
        for m in modulos:
            for orden in ninja(build, f"tests/CMakeFiles/mifutbolc_core_test.dir/__/{m}.obj"
                               if os.name == "nt" else f"tests/CMakeFiles/mifutbolc_core_test.dir/__/{m}.o"):
                self.compilar[m] = partir(limpiar_orden(orden))
            for t in self.tests[m]:
                if t not in self.enlazar:
                    exe = t + (".exe" if os.name == "nt" else "")
                    self.enlazar[t] = partir(limpiar_orden(ninja(build, exe)[-1]))

    def argumento(self, orden, bandera, valor):
        orden = list(orden)
        orden[orden.index(bandera) + 1] = valor
        return orden

    def probar(self, mutante, carpeta, limite):
        """(estado, test que lo detecto)"""
        m = mutante["modulo"]
        # Con el nombre original para que __FILE__ y los .h relativos sean iguales.
        fuente = carpeta / m
        objeto = carpeta / (m + ".o")
        fuente.write_text(mutante["texto"], encoding="utf-8", newline="\n")
        orden = self.argumento(self.compilar[m], "-o", str(objeto))
        orden[orden.index("-c") + 1] = str(fuente)
        for bandera in ("-MF", "-MT"):
            if bandera in orden:
                orden = self.argumento(orden, bandera, str(carpeta / "dep"))
        orden += ["-I", str(RAIZ), "-w"]
        if subprocess.run(orden, cwd=self.build, capture_output=True).returncode != 0:
            return "no compila", ""
        for t in self.tests[m]:
            exe = carpeta / (t + ".exe")
            orden = self.argumento(self.enlazar[t], "-o", str(exe))
            orden = [a for a in orden if not a.startswith("-Wl,--out-implib")]
            primero = next(i for i, a in enumerate(orden) if re.search(r"\.(obj|o|a)$", a))
            orden.insert(primero, str(objeto))
            r = subprocess.run(orden, cwd=self.build, capture_output=True, text=True, errors="replace")
            if r.returncode != 0:
                return "no compila", r.stderr[-300:]
            try:
                r = subprocess.run([str(exe)], cwd=carpeta, stdin=subprocess.DEVNULL,
                                   capture_output=True, timeout=limite)
                if r.returncode != 0:
                    return "muerto", t
            except subprocess.TimeoutExpired:
                return "muerto", t + " (tiempo)"
            finally:
                exe.unlink(missing_ok=True)
        return "sobrevive", ""


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("modulos", nargs="*", default=list(MODULOS))
    p.add_argument("--build", default="build/release")
    p.add_argument("--cantidad", type=int, default=25, help="mutantes por modulo (0: todos)")
    p.add_argument("--semilla", type=int, default=1)
    p.add_argument("--limite", type=int, default=90, help="segundos por test")
    p.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    p.add_argument("--minimo", type=float, default=0, help="falla si el puntaje es menor")
    a = p.parse_args()

    build = (RAIZ / a.build).resolve()
    destino = build / "mutacion"
    shutil.rmtree(destino, ignore_errors=True)
    destino.mkdir()
    equivalentes = set()
    if EQUIVALENTES.exists():
        equivalentes = {l.split("  # ")[0].rstrip() for l in EQUIVALENTES.read_text(encoding="utf-8").splitlines()
                        if l.strip() and not l.startswith("#")}
    for m in a.modulos:
        if not (RAIZ / m).exists():
            p.error(f"no existe {m}")
    prep = Preparacion(build, a.modulos)
    # En la carpeta temporal: suele estar en el disco mas rapido, y cada mutante
    # enlaza de nuevo todos sus tests.
    temporal = tempfile.TemporaryDirectory(prefix="mifutbolc-mutacion-", ignore_cleanup_errors=True)
    libres = [Path(temporal.name) / f"obrero{i}" for i in range(a.j)]
    for c in libres:
        # test_utils supone que corre en la carpeta de compilacion.
        (c / "CMakeFiles").mkdir(parents=True, exist_ok=True)
        shutil.copytree(RAIZ / "langs", c / "langs")

    azar = random.Random(a.semilla)
    trabajos = []
    for m in a.modulos:
        if not prep.tests[m]:
            print(f"{m}: ningun test incluye su .h, no se puede medir")
            continue
        todos = list(mutantes(m))
        elegidos = todos if not a.cantidad else azar.sample(todos, min(a.cantidad, len(todos)))
        print(f"{m}: {len(elegidos)} de {len(todos)} mutantes, tests: {', '.join(prep.tests[m])}", flush=True)
        # Sin cambios tienen que pasar; si no, todos los mutantes "mueren".
        texto = (RAIZ / m).read_text(encoding="utf-8")
        estado, quien = prep.probar({"modulo": m, "texto": texto}, libres[0], a.limite)
        if estado != "sobrevive":
            sys.exit(f"{m}: los tests ya fallan sin mutar ({estado}: {quien})")
        trabajos += elegidos

    def uno(mutante):
        carpeta = libres.pop()
        try:
            estado, quien = prep.probar(mutante, carpeta, a.limite)
        finally:
            libres.append(carpeta)
        if estado == "sobrevive" and mutante["clave"] in equivalentes:
            estado = "equivalente"
        print(f"  {estado:12}{mutante['clave'][:110]}  {quien[:60]}", flush=True)
        return {k: mutante[k] for k in ("modulo", "linea", "clave")} | {"estado": estado, "test": quien}

    with ThreadPoolExecutor(a.j) as grupo:
        resultados = list(grupo.map(uno, trabajos))

    print(f"\n{'modulo':24}{'generados':>10}{'muertos':>9}{'sobreviven':>12}{'equivalentes':>14}"
          f"{'no compilan':>13}{'puntaje':>9}")
    total = {}
    puntaje = 0.0
    for m in [*dict.fromkeys(r["modulo"] for r in resultados), "TOTAL"]:
        del_modulo = [r["estado"] for r in resultados if m in (r["modulo"], "TOTAL")]
        n = {e: del_modulo.count(e) for e in ("muerto", "sobrevive", "equivalente", "no compila")}
        validos = n["muerto"] + n["sobrevive"]
        puntaje = 100 * n["muerto"] / validos if validos else 0
        total[m] = {"generados": len(del_modulo), **n, "puntaje": round(puntaje, 1)}
        print(f"{m:24}{len(del_modulo):>10}{n['muerto']:>9}{n['sobrevive']:>12}{n['equivalente']:>14}"
              f"{n['no compila']:>13}{puntaje:>8.1f}%")
    print("\nSobreviven:")
    for r in resultados:
        if r["estado"] == "sobrevive":
            print(f"  {r['modulo']}:{r['linea']}  {r['clave'].split('|', 1)[1]}")
    (destino / "mutacion.json").write_text(
        json.dumps({"semilla": a.semilla, "total": total, "mutantes": resultados}, ensure_ascii=False, indent=1),
        encoding="utf-8")
    return 1 if puntaje < a.minimo else 0


if __name__ == "__main__":
    sys.exit(main())
