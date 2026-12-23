"""Ejecutor unico de las pruebas de MiFutbolC.

    python tests/qa.py quick       compilar + unit + regression (minutos)
    python tests/qa.py standard    todas las funcionales + analisis estatico
    python tests/qa.py full        todas las suites + sanitizers + cobertura
    python tests/qa.py nightly     full + libFuzzer, mutacion y rendimiento extremo
    python tests/qa.py herramientas          que hay instalado
    python tests/qa.py --pasos estatico,fuzz pasos sueltos

Deja build/qa/reporte.md con el resultado medido de cada paso y un registro por
paso. Un paso sin su herramienta figura como OMITIDO, nunca como aprobado.
Devuelve 1 si algo fallo.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
QA = RAIZ / "build" / "qa"
WINDOWS = os.name == "nt"
LOCALES = RAIZ / "build" / "herramientas"
VENDOR = re.compile(r"^(sqlite3|cJSON|pdfgen)")
FUNCIONALES = "unit|integration|regression|database|security|concurrency|portability|fuzz"
PERFILES = {
    "quick": ["compilar", "rapidas"],
    "standard": ["compilar", "funcionales", "estatico"],
    "full": ["compilar", "todas", "estatico", "sanitizers", "cobertura"],
    "nightly": ["compilar", "todas", "estatico", "sanitizers", "cobertura", "fuzz", "mutacion",
                "rendimiento"],
}


SUITES_COBERTURA = ("unit", "integration", "system", "regression", "database", "error_handling", "memory",
                    "security", "concurrency", "portability", "fuzz")


class Omitido(Exception):
    pass


def buscar(nombre):
    """El de build/herramientas (instalar_herramientas) antes que el del PATH."""
    carpetas = [LOCALES / "venv" / ("Scripts" if WINDOWS else "bin")]
    if nombre.startswith(("gcc", "gcov")) and nombre != "gcovr":
        # llvm-mingw trae un "gcc" que es clang; gcov tiene que ser el de ese gcc.
        carpetas = [Path(r"C:\ProgramData\mingw64\mingw64\bin")]
    else:
        carpetas.append(LOCALES / "llvm-mingw" / "bin")
    if WINDOWS:
        carpetas.append(Path(r"C:\msys64\mingw64\bin"))
    for c in carpetas:
        exe = c / (nombre + (".exe" if WINDOWS else ""))
        if exe.exists():
            return str(exe)
    return shutil.which(nombre)


def exigir(nombre):
    exe = buscar(nombre)
    if not exe:
        raise Omitido(f"no esta instalado {nombre} (ver docs/testing/TESTING_DEPENDENCIES.md)")
    return exe


def fuentes():
    return sorted(p.name for p in RAIZ.glob("*.c") if not VENDOR.match(p.name))


class Corrida:
    def __init__(self, args):
        self.args = args
        self.registro = None
        self.detalle = []

    def correr(self, orden, entorno=None, ok=(0,), cwd=RAIZ):
        """Ejecuta, guarda la salida en el registro del paso y la devuelve."""
        self.registro.write("$ " + " ".join(map(str, orden)) + "\n")
        self.registro.flush()
        r = subprocess.run([str(o) for o in orden], cwd=cwd, stdin=subprocess.DEVNULL, text=True,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="utf-8",
                           errors="replace", env={**os.environ, **(entorno or {})})
        self.registro.write(r.stdout)
        self.registro.flush()
        if ok is not None and r.returncode not in ok:
            ultimas = "\n".join(r.stdout.strip().splitlines()[-15:])
            raise RuntimeError(f"{Path(str(orden[0])).name} devolvio {r.returncode}\n{ultimas}")
        return r.stdout

    def configurar(self, build, *opciones, tipo="Release", cc="gcc", entorno=None):
        if not (build / "CMakeCache.txt").exists():
            self.correr([exigir("cmake"), "-S", RAIZ, "-B", build, "-G", "Ninja",
                         f"-DCMAKE_BUILD_TYPE={tipo}", f"-DCMAKE_C_COMPILER={exigir(cc)}",
                         "-DMIFUTBOLC_BUILD_TESTS=ON", *opciones], entorno)
        self.correr([exigir("cmake"), "--build", build], entorno)

    def ctest(self, build, *opciones, entorno=None):
        junit = QA / f"junit-{build.name}-{int(time.time())}.xml"
        salida = self.correr([exigir("ctest"), "--test-dir", build, "-j", self.args.j,
                              "--output-on-failure", "--output-junit", junit, *opciones],
                             entorno, ok=None)
        m = re.search(r"(\d+)% tests passed, (\d+) tests? failed out of (\d+)", salida)
        if not m:
            raise RuntimeError("ctest no ejecuto ningun test")
        self.detalle.append(f"{int(m.group(3)) - int(m.group(2))} de {m.group(3)} tests")
        fallas = re.findall(r"^\s+\d+ - (\S+) \((.*?)\)", salida, flags=re.M)
        if m.group(2) != "0":
            raise RuntimeError("fallaron: " + ", ".join(f"{n} ({e})" for n, e in fallas))

    # ---------- pasos ----------

    def compilar(self):
        self.configurar(self.args.build)

    def rapidas(self):
        self.ctest(self.args.build, "-L", "^(unit|regression)$")

    def funcionales(self):
        self.ctest(self.args.build, "-L", f"^({FUNCIONALES})$")

    def todas(self):
        self.ctest(self.args.build)

    def estatico(self):
        """gcc, cppcheck y el analizador de clang. Falla con avisos que no esten en
        tests/estatico_aceptados.txt (revisados a mano, con el porque)."""
        aceptados = set()
        for linea in (RAIZ / "tests" / "estatico_aceptados.txt").read_text(encoding="utf-8").splitlines():
            if linea.strip() and not linea.startswith("#"):
                aceptados.add(linea.split("  # ")[0].strip())
        comunes = ["-std=c23", "-I.", "-w"]
        analizadores = {}
        if buscar("gcc"):
            analizadores["gcc"] = lambda f: [
                buscar("gcc"), "-std=c23", "-I.", "-O1", "-fanalyzer", "-Wall", "-Wextra", "-Wshadow",
                "-Wformat=2", "-Wno-format-nonliteral", "-c", f, "-o", os.devnull]
        if buscar("clang"):
            analizadores["clang"] = lambda f: [
                buscar("clang"), "--analyze", *comunes[:2], "-Xclang",
                "-analyzer-disable-checker=security.insecureAPI.DeprecatedOrUnsafeBufferHandling",
                "-Xclang", "-analyzer-disable-checker=deadcode", "--analyzer-output", "text", f]
        if buscar("cppcheck"):
            plataforma = ["--library=windows", "--platform=win64", "-D_WIN32",
                          "-Dlocaltime_s(t,s)=(memset(t,0,sizeof(*(t))),0)"] if WINDOWS else ["--platform=unix64"]
            analizadores["cppcheck"] = lambda f: [
                buscar("cppcheck"), "--std=c23", "--enable=warning,performance,portability",
                "--inline-suppr", "--suppress=missingIncludeSystem", *plataforma,
                "--template={file}:{line}: warning: {message} [{id}]", "-q", f]
        faltan = {"gcc", "clang", "cppcheck"} - analizadores.keys()
        if faltan:
            self.detalle.append("sin " + ", ".join(sorted(faltan)))
        if not analizadores:
            raise Omitido("no hay ningun analizador")
        nuevos = []
        for nombre, orden in analizadores.items():
            vistos = set()
            with ThreadPoolExecutor(self.args.j) as grupo:
                salidas = grupo.map(lambda f: subprocess.run(
                    orden(f), cwd=RAIZ, capture_output=True, text=True, encoding="utf-8",
                    errors="replace"), fuentes())
                for r in salidas:
                    texto = r.stdout + r.stderr
                    self.registro.write(texto)
                    for m in re.finditer(r"^([\w.]+\.[ch]):(\d+):(?:\d+:)? (?:warning|error): (.*?)(?: \[([^\]\[]+)\])?$",
                                         texto, flags=re.M):
                        vistos.add((f"{nombre} {m.group(1)} {(m.group(4) or m.group(3)).lstrip('-')}",
                                    f"{m.group(1)}:{m.group(2)} {m.group(3)}"))
            sin_revisar = [d for clave, d in sorted(vistos) if clave not in aceptados]
            self.detalle.append(f"{nombre}: {len(vistos)} avisos, {len(sin_revisar)} sin revisar")
            nuevos += [f"{nombre} {d}" for d in sin_revisar]
        if nuevos:
            raise RuntimeError("avisos nuevos:\n" + "\n".join(nuevos[:30]))

    def entorno_clang(self):
        clang = exigir("clang")
        if not WINDOWS:
            return {}
        if "llvm-mingw" not in clang:
            raise Omitido("en Windows los sanitizers necesitan llvm-mingw (tests/instalar_herramientas.ps1)")
        base = Path(clang).parent
        return {"PATH": os.pathsep.join([str(base), str(base.parent / "x86_64-w64-mingw32" / "bin"),
                                         os.environ["PATH"]])}

    def sanitizers(self):
        entorno = self.entorno_clang()
        # Un exe con ASan recuerda lo liberado: sin LeakSanitizer en Windows, las
        # fugas las cuenta la suite memory.
        entorno |= {"ASAN_OPTIONS": "abort_on_error=0:detect_leaks=" + ("0" if WINDOWS else "1"),
                    "UBSAN_OPTIONS": "print_stacktrace=1:halt_on_error=1"}
        build = RAIZ / "build" / "asan"
        self.configurar(build, "-DCMAKE_C_FLAGS=-g -O1 -fno-omit-frame-pointer "
                        "-fsanitize=address,undefined -fno-sanitize-recover=undefined",
                        tipo="None", cc="clang", entorno=entorno)
        self.ctest(build, "-L", f"^({FUNCIONALES}|system|memory)$", entorno=entorno)

    def cobertura(self):
        gcovr = exigir("gcovr")
        build = RAIZ / "build" / "cobertura"
        self.configurar(build, "-DCMAKE_C_FLAGS=--coverage -O0 -g", tipo="None")
        comunes = [gcovr, "-r", ".", "-e", "sqlite3.*", "-e", "cJSON.c", "-e", "pdfgen.c", "-e", "tests/",
                   "-e", "build/", "--merge-mode-functions", "merge-use-line-0",
                   # gcov desborda el contador de rotr() con las vueltas de PBKDF2 (GCC bug 68080).
                   "--gcov-ignore-parse-errors", "negative_hits.warn_once_per_file"]
        por_suite = {}
        for suite in SUITES_COBERTURA:
            for f in build.rglob("*.gcda"):
                f.unlink()
            self.ctest(build, "-L", f"^{suite}$")
            por_suite[suite] = self.carpeta("cobertura-suites") / f"{suite}.json"
            self.correr([*comunes, "--object-directory", build, "--gcov-executable", Path(exigir("gcov")).as_posix(),
                         "-j", self.args.j, "--json", por_suite[suite]])
        self.detalle = []
        self.correr([*comunes, *[x for r in por_suite.values() for x in ("-a", r)],
                     "--json", QA / "cobertura.json", "--json-summary", QA / "cobertura-resumen.json",
                     "--html-details", self.carpeta("cobertura-html") / "index.html",
                     "--cobertura", QA / "cobertura.xml"])
        matriz(por_suite)
        d = json.loads((QA / "cobertura-resumen.json").read_text(encoding="utf-8"))
        self.detalle.append(f"lineas {d['line_percent']} %, funciones {d['function_percent']} %, "
                            f"ramas {d['branch_percent']} %")
        if d["line_percent"] < self.args.minimo_lineas:
            raise RuntimeError(f"la cobertura de lineas bajo de {self.args.minimo_lineas} %")

    def carpeta(self, nombre):
        c = QA / nombre
        c.mkdir(parents=True, exist_ok=True)
        return c

    def fuzz(self):
        entorno = self.entorno_clang()
        build = RAIZ / "build" / "fuzz"
        objetivos = sorted(f.stem for f in (RAIZ / "tests" / "fuzz").glob("fuzz_*.c")
                           if f.stem not in ("fuzz_comun", "fuzz_main"))
        if not (build / "CMakeCache.txt").exists():
            self.correr([exigir("cmake"), "-S", RAIZ, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=None",
                         "-DMIFUTBOLC_BUILD_TESTS=ON", "-DMIFUTBOLC_LIBFUZZER=ON",
                         f"-DCMAKE_C_COMPILER={exigir('clang')}",
                         "-DCMAKE_C_FLAGS=-g -O1 -fno-omit-frame-pointer -fsanitize=address "
                         "-fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp"], entorno)
        self.correr([exigir("cmake"), "--build", build, "--target", *objetivos], entorno)
        caidas = self.carpeta("fuzz-caidas")
        malos = []
        for o in objetivos:
            propio = self.carpeta(f"fuzz-corpus/{o}")
            exe = build / (o + (".exe" if WINDOWS else ""))
            salida = self.correr([exe, f"-max_total_time={self.args.segundos}", "-timeout=25",
                                  "-rss_limit_mb=4096", "-close_fd_mask=1", f"-artifact_prefix={caidas / o}-",
                                  propio, RAIZ / "tests" / "fuzz" / "corpus" / o], entorno, ok=None, cwd=build)
            hecho = re.search(r"#(\d+)\s+DONE\s+cov: (\d+)", salida)
            if hecho:
                self.detalle.append(f"{o}: {hecho.group(1)} ejecuciones, cobertura {hecho.group(2)}")
                continue
            malos.append(o)
            for entrada in sorted(caidas.glob(f"{o}-*"))[-1:]:
                minimo = caidas / f"minimo-{entrada.name}"
                self.correr([exe, "-minimize_crash=1", "-max_total_time=60", f"-exact_artifact_path={minimo}",
                             entrada], entorno, ok=None, cwd=build)
        if malos:
            raise RuntimeError(f"fallaron {', '.join(malos)}: entradas en {caidas}. Copie la minima a "
                               "tests/fuzz/corpus/<objetivo>/ para que quede como regresion")

    def mutacion(self):
        salida = self.correr([sys.executable, "tests/mutacion.py", "--build", self.args.build, "-j",
                              max(1, self.args.j // 2), "--cantidad", self.args.mutantes],
                             {"PYTHONIOENCODING": "utf-8"})
        m = re.search(r"^TOTAL\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\S+)", salida, flags=re.M)
        self.detalle.append(f"{m.group(1)} mutantes, {m.group(2)} muertos, {m.group(3)} sobreviven, "
                            f"{m.group(4)} equivalentes, puntaje {m.group(6)}")

    def rendimiento(self):
        self.ctest(self.args.build, "-L", "^performance$",
                   entorno={"MIFUTBOLC_PERF_TAMANO": "extreme"})

    def ejecutar(self, pasos):
        QA.mkdir(parents=True, exist_ok=True)
        filas = []
        for paso in pasos:
            self.detalle = []
            inicio = time.time()
            ruta = QA / f"{paso}.log"
            print(f"== {paso}", flush=True)
            with ruta.open("w", encoding="utf-8") as self.registro:
                try:
                    getattr(self, paso)()
                    estado, motivo = "OK", ""
                except Omitido as e:
                    estado, motivo = "OMITIDO", str(e)
                except RuntimeError as e:
                    estado, motivo = "FALLA", str(e)
            segundos = round(time.time() - inicio)
            filas.append((paso, estado, segundos, "; ".join(self.detalle), motivo))
            print(f"   {estado} en {segundos} s  {'; '.join(self.detalle)}")
            if motivo:
                print("   " + motivo.replace("\n", "\n   "))
            if paso == "compilar" and estado != "OK":
                break
        with (QA / "reporte.md").open("w", encoding="utf-8") as f:
            f.write(f"# Reporte de pruebas\n\n{time.strftime('%Y-%m-%d %H:%M')}, {sys.platform}, "
                    f"commit {commit()}\n\n| Paso | Resultado | Tiempo | Detalle |\n|---|---|---|---|\n")
            for paso, estado, segundos, detalle, motivo in filas:
                junto = " — ".join(x for x in (detalle, motivo) if x).replace("\n", "<br>").replace("|", "\\|")
                f.write(f"| {paso} | {estado} | {segundos} s | {junto} |\n")
        print(f"Reporte: {QA / 'reporte.md'}")
        return 1 if any(estado == "FALLA" for _, estado, *_ in filas) else 0


def matriz(por_suite):
    """Que suites ejecutan cada funcion, segun la cobertura medida."""
    total = {f["file"]: f for f in json.loads((QA / "cobertura.json").read_text(encoding="utf-8"))["files"]}
    resumen = {f["filename"]: f for f in
               json.loads((QA / "cobertura-resumen.json").read_text(encoding="utf-8"))["files"]}
    corre = {}
    for suite, ruta in por_suite.items():
        for f in json.loads(ruta.read_text(encoding="utf-8"))["files"]:
            for fn in f["functions"]:
                if fn["execution_count"]:
                    corre.setdefault((f["file"], fn["lineno"]), set()).add(suite)
    incluyen = {}
    for t in sorted((RAIZ / "tests").glob("**/*.c")):
        for cabecera in re.findall(r'#include "([\w]+)\.h"', t.read_text(encoding="utf-8")):
            incluyen.setdefault(cabecera + ".c", []).append(t.stem)
    with (QA / "TEST_COVERAGE_MATRIX.md").open("w", encoding="utf-8", newline="\n") as s:
        d = json.loads((QA / "cobertura-resumen.json").read_text(encoding="utf-8"))
        funciones = [(f, fn) for f in sorted(total) for fn in total[f]["functions"]]
        sin_test = [x for x in funciones if (x[0], x[1]["lineno"]) not in corre]
        s.write(f"""# Matriz de cobertura

Generada por `python tests/qa.py --pasos cobertura` el {time.strftime('%Y-%m-%d')} en {sys.platform},
commit {commit()}. No se edita a mano: copiar `build/qa/TEST_COVERAGE_MATRIX.md`.

Total: líneas {d['line_percent']} % ({d['line_covered']} de {d['line_total']}), ramas {d['branch_percent']} %
({d['branch_covered']} de {d['branch_total']}), funciones {d['function_percent']} %
({len(funciones) - len(sin_test)} de {len(funciones)}).

Una X significa que la suite **ejecuta** la función, no que compruebe todo su resultado: para eso están las
pruebas de mutación. Las suites `stress` y `performance` recorren las mismas pantallas y no se miden acá.

## Módulos

| Módulo | Líneas % | Ramas % | Funciones | Sin ejecutar | Tests que lo incluyen |
|---|---|---|---|---|---|
""")
        for f in sorted(total):
            fns = total[f]["functions"]
            n = sum((f, fn["lineno"]) not in corre for fn in fns)
            s.write(f"| [{f}](#{re.sub(r'[^a-z0-9_-]', '', f.lower())}) | {resumen[f]['line_percent']} | "
                    f"{resumen[f]['branch_percent']} | {len(fns)} | {n} | "
                    f"{', '.join(incluyen.get(f, [])) or 'por los menús (system)'} |\n")
        s.write("\n## Funciones\n")
        for f in sorted(total):
            s.write(f"\n### {f}\n\n| Función | {' | '.join(por_suite)} |\n|---|{'---|' * len(por_suite)}\n")
            for fn in sorted(total[f]["functions"], key=lambda x: x["lineno"]):
                en = corre.get((f, fn["lineno"]), set())
                nombre = fn.get("name") or fn.get("demangled_name")
                s.write(f"| {'' if en else '**sin test** '}`{nombre}` | "
                        f"{' | '.join('X' if x in en else '' for x in por_suite)} |\n")


def commit():
    r = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=RAIZ, capture_output=True, text=True)
    return r.stdout.strip() or "?"


def herramientas():
    for nombre in ("cmake", "ctest", "ninja", "gcc", "gcov", "gcovr", "clang", "cppcheck", "clang-tidy",
                   "valgrind", "afl-fuzz", "gdb"):
        exe = buscar(nombre)
        version = ""
        if exe:
            r = subprocess.run([exe, "--version"], capture_output=True, text=True, errors="replace",
                               stdin=subprocess.DEVNULL)
            lineas = [l.strip() for l in (r.stdout + r.stderr).splitlines() if re.search(r"\d+\.\d+", l)]
            version = lineas[0] if lineas else "?"
        print(f"{nombre:12} {version or 'no instalado':60} {exe or ''}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("perfil", nargs="?", choices=[*PERFILES, "herramientas"])
    p.add_argument("--pasos", help="lista separada por comas en lugar de un perfil")
    p.add_argument("--build", type=lambda s: (RAIZ / s).resolve(), default=RAIZ / "build" / "qa-release")
    p.add_argument("-j", type=int, default=max(2, (os.cpu_count() or 4) // 2))
    p.add_argument("--segundos", type=int, default=300, help="libFuzzer, por objetivo")
    p.add_argument("--mutantes", type=int, default=25, help="por modulo")
    p.add_argument("--minimo-lineas", type=float, default=0, help="cobertura de lineas exigida")
    a = p.parse_args()
    if a.perfil == "herramientas":
        herramientas()
        return 0
    pasos = a.pasos.split(",") if a.pasos else PERFILES.get(a.perfil)
    if not pasos:
        p.error("falta el perfil o --pasos")
    for paso in pasos:
        if paso not in PERFILES["nightly"] + PERFILES["quick"] + PERFILES["standard"]:
            p.error(f"no existe el paso {paso}")
    return Corrida(a).ejecutar(pasos)


if __name__ == "__main__":
    sys.exit(main())
