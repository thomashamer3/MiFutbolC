// Ejecutor unico de las pruebas de MiFutbolC. Desde la raiz del repositorio:
//
//	go run -C tests/qa . quick        compilar + unit + regression (minutos)
//	go run -C tests/qa . standard     todas las funcionales + analisis estatico
//	go run -C tests/qa . full         todas las suites + sanitizers + cobertura
//	go run -C tests/qa . nightly      full + libFuzzer, mutacion y rendimiento extremo
//	go run -C tests/qa . herramientas que hay instalado
//	go run -C tests/qa . unit         una sola suite: el nombre de una carpeta de tests/
//	go run -C tests/qa . -pasos estatico,fuzz
//
// Con -cortar se detiene en la primera falla en lugar de dar el diagnostico completo.
//
// Deja build/qa/reporte.md con el resultado medido de cada paso y un registro por
// paso. Un paso sin su herramienta figura como OMITIDO, nunca como aprobado.
// Devuelve 1 si algo fallo.
package main

import (
	"errors"
	"flag"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"runtime"
	"sort"
	"strings"
	"sync"
	"time"
)

const windows = runtime.GOOS == "windows"
const funcionales = "unit|integration|regression|database|security|concurrency|portability|fuzz"

var (
	raiz     string
	dirQA    string
	terceros = regexp.MustCompile(`^(sqlite3|cJSON|pdfgen)`)
	perfiles = map[string][]string{
		"quick":    {"compilar", "rapidas"},
		"standard": {"compilar", "funcionales", "estatico"},
		"full":     {"compilar", "todas", "estatico", "sanitizers", "cobertura"},
		"nightly": {"compilar", "todas", "estatico", "sanitizers", "cobertura", "fuzz", "mutacion",
			"rendimiento"},
	}
	pasos = map[string]func(*corrida) error{
		"compilar": (*corrida).compilar, "rapidas": (*corrida).rapidas,
		"funcionales": (*corrida).funcionales, "todas": (*corrida).todas,
		"estatico": (*corrida).estatico, "sanitizers": (*corrida).sanitizers,
		"cobertura": (*corrida).cobertura, "fuzz": (*corrida).fuzz,
		"mutacion": (*corrida).mutacion, "rendimiento": (*corrida).rendimiento,
	}
)

type omitido string

func (o omitido) Error() string { return string(o) }

type corrida struct {
	build    string
	j        int
	segundos int
	mutantes int
	semilla  uint64
	limite   int
	modulos  string
	repetir  bool
	seguir   bool
	informar bool
	minimo   float64
	cortar   bool
	registro *os.File
	detalle  []string
}

func (c *corrida) anotar(formato string, a ...any) {
	c.detalle = append(c.detalle, fmt.Sprintf(formato, a...))
}

func existe(ruta string) bool {
	_, err := os.Stat(ruta)
	return err == nil
}

func conExe(nombre string) string {
	if windows {
		return nombre + ".exe"
	}
	return nombre
}

// buscar prefiere lo de build/herramientas (instalar_herramientas) a lo del PATH.
func buscar(nombre string) string {
	var carpetas []string
	if nombre == "gcc" || nombre == "gcov" {
		// CC=gcc-14 usa tambien gcov-14: tienen que ser de la misma version.
		if cc := os.Getenv("CC"); strings.HasPrefix(cc, "gcc") {
			if exe, err := exec.LookPath(strings.Replace(cc, "gcc", nombre, 1)); err == nil {
				return exe
			}
		}
		// llvm-mingw trae un "gcc" que es clang: no se busca ahi.
		carpetas = append(carpetas, `C:\ProgramData\mingw64\mingw64\bin`)
	} else {
		carpetas = append(carpetas, filepath.Join(raiz, "build", "herramientas", "llvm-mingw", "bin"))
	}
	if windows {
		for _, carpeta := range append(carpetas, `C:\msys64\mingw64\bin`) {
			if exe := filepath.Join(carpeta, nombre+".exe"); existe(exe) {
				return exe
			}
		}
	}
	exe, err := exec.LookPath(nombre)
	if err != nil {
		return ""
	}
	return exe
}

func exigir(nombre string) (string, error) {
	if exe := buscar(nombre); exe != "" {
		return exe, nil
	}
	return "", omitido("no esta instalado " + nombre + " (ver docs/testing/TESTING_DEPENDENCIES.md)")
}

func fuentes() []string {
	rutas, _ := filepath.Glob(filepath.Join(raiz, "*.c"))
	var nombres []string
	for _, r := range rutas {
		if n := filepath.Base(r); !terceros.MatchString(n) {
			nombres = append(nombres, n)
		}
	}
	return nombres
}

// enParalelo llama a f(0..n-1) con hasta j a la vez.
func enParalelo(j, n int, f func(i int)) {
	var espera sync.WaitGroup
	turnos := make(chan struct{}, max(1, j))
	for i := 0; i < n; i++ {
		espera.Add(1)
		turnos <- struct{}{}
		go func(i int) {
			defer func() { <-turnos; espera.Done() }()
			f(i)
		}(i)
	}
	espera.Wait()
}

// salida ejecuta, guarda la salida en el registro del paso y la devuelve.
func (c *corrida) salida(dir string, entorno []string, orden ...string) (string, error) {
	fmt.Fprintf(c.registro, "$ %s\n", strings.Join(orden, " "))
	cmd := exec.Command(orden[0], orden[1:]...)
	cmd.Dir = dir
	cmd.Env = append(os.Environ(), entorno...)
	b, err := cmd.CombinedOutput()
	c.registro.Write(b)
	return string(b), err
}

func (c *corrida) correr(entorno []string, orden ...string) error {
	texto, err := c.salida(raiz, entorno, orden...)
	if err != nil {
		lineas := strings.Split(strings.TrimSpace(texto), "\n")
		return fmt.Errorf("%s: %v\n%s", filepath.Base(orden[0]), err,
			strings.Join(lineas[max(0, len(lineas)-15):], "\n"))
	}
	return nil
}

func (c *corrida) configurar(build, tipo, cc string, entorno []string, opciones ...string) error {
	cmake, err := exigir("cmake")
	if err != nil {
		return err
	}
	if existe(filepath.Join(build, "CMakeCache.txt")) {
		return nil
	}
	compilador, err := exigir(cc)
	if err != nil {
		return err
	}
	return c.correr(entorno, append([]string{cmake, "-S", raiz, "-B", build, "-G", "Ninja",
		"-DCMAKE_BUILD_TYPE=" + tipo, "-DCMAKE_C_COMPILER=" + compilador, "-DMIFUTBOLC_BUILD_TESTS=ON"},
		opciones...)...)
}

func (c *corrida) construir(build string, entorno []string, objetivos ...string) error {
	orden := []string{buscar("cmake"), "--build", build, "-j", fmt.Sprint(c.j)}
	if len(objetivos) > 0 {
		orden = append(append(orden, "--target"), objetivos...)
	}
	return c.correr(entorno, orden...)
}

var (
	reTotal  = regexp.MustCompile(`(\d+)% tests passed(?:, (\d+) tests? failed)? out of (\d+)`)
	reUnity  = regexp.MustCompile(`(?m)^\d+ Tests \d+ Failures ([1-9]\d*) Ignored`)
	reFallas = regexp.MustCompile(`(?m)^\s+\d+ - (\S+) \((.*?)\)`)
)

func (c *corrida) ctest(build string, entorno []string, opciones ...string) error {
	ctest, err := exigir("ctest")
	if err != nil {
		return err
	}
	junit := filepath.Join(dirQA, fmt.Sprintf("junit-%s-%d.xml", filepath.Base(build), time.Now().Unix()))
	// El resumen de Unity va al final: si la salida es larga se recorta el principio.
	orden := []string{ctest, "--test-dir", build, "-j", fmt.Sprint(c.j),
		"--output-on-failure", "--output-junit", junit, "--test-output-truncation", "head"}
	if c.cortar {
		orden = append(orden, "--stop-on-failure")
	}
	texto, _ := c.salida(raiz, entorno, append(orden, opciones...)...)
	m := reTotal.FindStringSubmatch(texto)
	if m == nil {
		return errors.New("ctest no ejecuto ningun test")
	}
	var fallas, total int
	fmt.Sscan(m[2], &fallas)
	fmt.Sscan(m[3], &total)
	c.anotar("%d de %d tests", total-fallas, total)
	resultados, _ := os.ReadFile(junit)
	if n := ignoradas(string(resultados)); n > 0 {
		c.anotar("%d pruebas ignoradas (TEST_IGNORE)", n)
	}
	if fallas > 0 {
		var nombres []string
		for _, f := range reFallas.FindAllStringSubmatch(texto, -1) {
			nombres = append(nombres, f[1]+" ("+f[2]+")")
		}
		return errors.New("fallaron: " + strings.Join(nombres, ", "))
	}
	return nil
}

// ignoradas suma las pruebas que se saltearon solas: ctest las da por aprobadas.
func ignoradas(junit string) (total int) {
	for _, m := range reUnity.FindAllStringSubmatch(junit, -1) {
		var n int
		fmt.Sscan(m[1], &n)
		total += n
	}
	return total
}

// ---------- pasos ----------

func (c *corrida) compilar() error {
	if err := c.configurar(c.build, "Release", "gcc", nil); err != nil {
		return err
	}
	return c.construir(c.build, nil)
}

func (c *corrida) rapidas() error     { return c.ctest(c.build, nil, "-L", "^(unit|regression)$") }
func (c *corrida) funcionales() error { return c.ctest(c.build, nil, "-L", "^("+funcionales+")$") }
func (c *corrida) todas() error       { return c.ctest(c.build, nil) }
func (c *corrida) rendimiento() error {
	return c.ctest(c.build, []string{"MIFUTBOLC_PERF_TAMANO=extreme"}, "-L", "^performance$")
}

// leerRevisados devuelve las claves de un archivo "clave  # explicacion".
func leerRevisados(nombre string) map[string]bool {
	claves := map[string]bool{}
	b, _ := os.ReadFile(filepath.Join(raiz, "tests", nombre))
	for _, linea := range strings.Split(string(b), "\n") {
		clave, _, _ := strings.Cut(linea, "  # ")
		if clave = strings.TrimSpace(clave); clave != "" && !strings.HasPrefix(clave, "#") {
			claves[clave] = true
		}
	}
	return claves
}

var reAviso = regexp.MustCompile(
	`(?m)^([\w.]+\.[ch]):(\d+):(?:\d+:)? (?:warning|error): (.*?)(?: \[([^\]\[]+)\])?\r?$`)

type analizador struct {
	nombre string
	args   []string
	final  []string
}

// avisos corre el analizador en cada archivo. La clave es donde y que; el valor, la
// forma en que se lo acepta en estatico_aceptados.txt.
func (c *corrida) avisos(a analizador, exe string, archivos []string) map[string]string {
	salidas := make([][]byte, len(archivos))
	enParalelo(c.j, len(archivos), func(i int) {
		cmd := exec.Command(exe, append(append(append([]string{}, a.args...), archivos[i]), a.final...)...)
		cmd.Dir = raiz
		salidas[i], _ = cmd.CombinedOutput()
	})
	vistos := map[string]string{}
	for _, s := range salidas {
		c.registro.Write(s)
		for _, m := range reAviso.FindAllStringSubmatch(string(s), -1) {
			regla := m[4]
			if regla == "" {
				regla = m[3]
			}
			vistos[m[1]+":"+m[2]+" "+m[3]] = a.nombre + " " + m[1] + " " + strings.TrimLeft(regla, "-")
		}
	}
	return vistos
}

// estatico corre gcc, el analizador de clang y cppcheck. Falla con avisos que no
// esten en tests/estatico_aceptados.txt (revisados a mano, con el porque).
func (c *corrida) estatico() error {
	plataforma := []string{"--platform=unix64"}
	if windows {
		plataforma = []string{"--library=windows", "--platform=win64", "-D_WIN32",
			"-Dlocaltime_s(t,s)=(memset(t,0,sizeof(*(t))),0)"}
	}
	analizadores := []analizador{
		{"gcc", []string{"-std=c23", "-I.", "-O1", "-fanalyzer", "-Wall", "-Wextra", "-Wshadow", "-Wformat=2",
			"-Wno-format-nonliteral", "-c"}, []string{"-o", os.DevNull}},
		{"clang", []string{"--analyze", "-std=c23", "-I.", "-Xclang",
			"-analyzer-disable-checker=security.insecureAPI.DeprecatedOrUnsafeBufferHandling",
			"-Xclang", "-analyzer-disable-checker=deadcode", "--analyzer-output", "text"}, nil},
		{"cppcheck", append(append([]string{"--std=c23", "--enable=warning,performance,portability",
			"--inline-suppr", "--suppress=missingIncludeSystem"}, plataforma...),
			"--template={file}:{line}: warning: {message} [{id}]", "-q"), nil},
	}
	aceptados := leerRevisados("estatico_aceptados.txt")
	archivos := fuentes()
	var nuevos, faltan []string
	for _, a := range analizadores {
		exe := buscar(a.nombre)
		if exe == "" {
			faltan = append(faltan, a.nombre)
			continue
		}
		vistos := c.avisos(a, exe, archivos)
		sinRevisar := 0
		for _, donde := range ordenadas(vistos) {
			if !aceptados[vistos[donde]] {
				sinRevisar++
				nuevos = append(nuevos, a.nombre+" "+donde)
			}
		}
		c.anotar("%s: %d avisos, %d sin revisar", a.nombre, len(vistos), sinRevisar)
	}
	if len(faltan) == len(analizadores) {
		return omitido("no hay ningun analizador")
	}
	if len(faltan) > 0 {
		c.anotar("sin %s", strings.Join(faltan, ", "))
	}
	if len(nuevos) > 0 {
		return errors.New("avisos nuevos:\n" + strings.Join(nuevos[:min(30, len(nuevos))], "\n"))
	}
	return nil
}

func ordenadas[V any](m map[string]V) []string {
	claves := make([]string, 0, len(m))
	for k := range m {
		claves = append(claves, k)
	}
	sort.Strings(claves)
	return claves
}

func entornoClang() ([]string, error) {
	clang, err := exigir("clang")
	if err != nil || !windows {
		return nil, err
	}
	if !strings.Contains(clang, "llvm-mingw") {
		return nil, omitido("en Windows los sanitizers necesitan llvm-mingw (tests/instalar_herramientas.ps1)")
	}
	bin := filepath.Dir(clang)
	return []string{"PATH=" + strings.Join([]string{bin,
		filepath.Join(filepath.Dir(bin), "x86_64-w64-mingw32", "bin"), os.Getenv("PATH")},
		string(os.PathListSeparator))}, nil
}

func (c *corrida) sanitizers() error {
	entorno, err := entornoClang()
	if err != nil {
		return err
	}
	// En Windows no hay LeakSanitizer: las fugas las cuenta la suite memory.
	fugas := "1"
	if windows {
		fugas = "0"
	}
	entorno = append(entorno, "ASAN_OPTIONS=abort_on_error=0:detect_leaks="+fugas,
		"UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1")
	build := filepath.Join(raiz, "build", "asan")
	if err := c.configurar(build, "None", "clang", entorno, "-DCMAKE_C_FLAGS=-g -O1 -fno-omit-frame-pointer "+
		"-fsanitize=address,undefined -fno-sanitize-recover=undefined"); err != nil {
		return err
	}
	if err := c.construir(build, entorno); err != nil {
		return err
	}
	return c.ctest(build, entorno, "-L", "^("+funcionales+"|system|memory)$")
}

var reFuzz = regexp.MustCompile(`#(\d+)\s+DONE\s+cov: (\d+)`)

func (c *corrida) fuzz() error {
	entorno, err := entornoClang()
	if err != nil {
		return err
	}
	build := filepath.Join(raiz, "build", "fuzz")
	if err := c.configurar(build, "None", "clang", entorno, "-DMIFUTBOLC_LIBFUZZER=ON",
		"-DCMAKE_C_FLAGS=-g -O1 -fno-omit-frame-pointer -fsanitize=address "+
			"-fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp"); err != nil {
		return err
	}
	var objetivos, malos []string
	rutas, _ := filepath.Glob(filepath.Join(raiz, "tests", "fuzz", "fuzz_*.c"))
	for _, r := range rutas {
		if n := strings.TrimSuffix(filepath.Base(r), ".c"); n != "fuzz_comun" && n != "fuzz_main" {
			objetivos = append(objetivos, n)
		}
	}
	if err := c.construir(build, entorno, objetivos...); err != nil {
		return err
	}
	caidas := carpeta("fuzz-caidas")
	for _, o := range objetivos {
		exe := filepath.Join(build, conExe(o))
		texto, _ := c.salida(build, entorno, exe, fmt.Sprintf("-max_total_time=%d", c.segundos), "-timeout=25",
			"-rss_limit_mb=4096", "-close_fd_mask=1", "-artifact_prefix="+filepath.Join(caidas, o)+"-",
			carpeta("fuzz-corpus", o), filepath.Join(raiz, "tests", "fuzz", "corpus", o))
		if m := reFuzz.FindStringSubmatch(texto); m != nil {
			c.anotar("%s: %s ejecuciones, cobertura %s", o, m[1], m[2])
			continue
		}
		malos = append(malos, o)
		if entradas, _ := filepath.Glob(filepath.Join(caidas, o+"-*")); len(entradas) > 0 {
			ultima := entradas[len(entradas)-1]
			c.salida(build, entorno, exe, "-minimize_crash=1", "-max_total_time=60",
				"-exact_artifact_path="+filepath.Join(caidas, "minimo-"+filepath.Base(ultima)), ultima)
		}
	}
	if len(malos) > 0 {
		return fmt.Errorf("fallaron %s: entradas en %s. Copie la minima a tests/fuzz/corpus/<objetivo>/ "+
			"para que quede como regresion", strings.Join(malos, ", "), caidas)
	}
	return nil
}

func carpeta(partes ...string) string {
	ruta := filepath.Join(append([]string{dirQA}, partes...)...)
	os.MkdirAll(ruta, 0o755)
	return ruta
}

func commit() string {
	b, err := exec.Command("git", "-C", raiz, "rev-parse", "--short", "HEAD").Output() // NOSONAR: el git de quien corre las pruebas
	if err != nil {
		return "?"
	}
	return strings.TrimSpace(string(b))
}

func herramientas() {
	version := regexp.MustCompile(`\d+\.\d+`)
	for _, nombre := range []string{"cmake", "ctest", "ninja", "gcc", "gcov", "clang", "cppcheck", "clang-tidy",
		"valgrind", "afl-fuzz", "gdb", "go"} {
		exe, cual := buscar(nombre), "no instalado"
		if exe != "" {
			cual = "?"
			opcion := "--version"
			if nombre == "go" {
				opcion = "version"
			}
			b, _ := exec.Command(exe, opcion).CombinedOutput()
			for _, linea := range strings.Split(string(b), "\n") {
				if version.MatchString(linea) {
					cual = strings.TrimSpace(linea)
					break
				}
			}
		}
		fmt.Printf("%-12s %-60s %s\n", nombre, cual, exe)
	}
}

func (c *corrida) ejecutar(lista []string) (fallo bool) {
	var filas strings.Builder
	personales := carpetasPersonales()
	antes := huella(personales)
	for _, paso := range lista {
		c.detalle = nil
		inicio := time.Now()
		fmt.Printf("== %s\n", paso)
		var err error
		if c.registro, err = os.Create(filepath.Join(carpeta(), paso+".log")); err == nil {
			err = pasos[paso](c)
			c.registro.Close()
		}
		estado, motivo := "OK", ""
		var o omitido
		if errors.As(err, &o) {
			estado, motivo = "OMITIDO", err.Error()
		} else if err != nil {
			estado, motivo, fallo = "FALLA", err.Error(), true
		}
		segundos := time.Since(inicio).Round(time.Second).Seconds()
		detalle := strings.Join(c.detalle, "; ")
		fmt.Printf("   %s en %.0f s  %s\n", estado, segundos, detalle)
		if motivo != "" {
			fmt.Println("   " + strings.ReplaceAll(motivo, "\n", "\n   "))
			if detalle != "" {
				detalle += " — "
			}
		}
		celda := strings.NewReplacer("\r", "", "\n", "<br>", "|", `\|`).Replace(detalle + motivo)
		fmt.Fprintf(&filas, "| %s | %s | %.0f s | %s |\n", paso, estado, segundos, celda)
		if (paso == "compilar" && estado != "OK") || (c.cortar && fallo) {
			break
		}
	}
	if tocados := diferencias(antes, huella(personales)); len(tocados) > 0 {
		fallo = true
		aviso := "Cambiaron archivos del usuario durante las pruebas (o la app estaba abierta): " + strings.Join(tocados, ", ")
		fmt.Println(aviso)
		fmt.Fprintf(&filas, "| datos del usuario | FALLA | | %s |\n", aviso)
	}
	reporte := filepath.Join(carpeta(), "reporte.md")
	if err := os.WriteFile(reporte, []byte(fmt.Sprintf("# Reporte de pruebas\n\n%s, %s, commit %s\n\n"+
		"| Paso | Resultado | Tiempo | Detalle |\n|---|---|---|---|\n%s",
		time.Now().Format("2006-01-02 15:04"), runtime.GOOS, commit(), filas.String())), 0o644); err != nil {
		fmt.Println(err)
		return true
	}
	fmt.Println("Reporte:", reporte)
	return fallo
}

// carpetasPersonales son las que usa la app instalada en Windows. En Linux los
// datos van en la carpeta actual y las pruebas corren en la suya.
func carpetasPersonales() (dirs []string) {
	if local := os.Getenv("LOCALAPPDATA"); windows && local != "" {
		dirs = append(dirs, filepath.Join(local, "MiFutbolC"))
	}
	if casa, err := os.UserHomeDir(); windows && err == nil {
		dirs = append(dirs, filepath.Join(casa, "Documents", "MiFutbolC"))
	}
	return dirs
}

// huella guarda tamano y fecha de cada archivo.
func huella(dirs []string) map[string]string {
	h := map[string]string{}
	for _, dir := range dirs {
		filepath.WalkDir(dir, func(ruta string, d os.DirEntry, err error) error {
			if err == nil && !d.IsDir() {
				if info, err := d.Info(); err == nil {
					h[ruta] = fmt.Sprint(info.Size(), info.ModTime().UnixNano())
				}
			}
			return nil
		})
	}
	return h
}

func diferencias(antes, despues map[string]string) (rutas []string) {
	for ruta, valor := range antes {
		if despues[ruta] != valor {
			rutas = append(rutas, ruta)
		}
	}
	for ruta := range despues {
		if _, estaba := antes[ruta]; !estaba {
			rutas = append(rutas, ruta)
		}
	}
	sort.Strings(rutas)
	return rutas
}

// suite dice si nombre es una carpeta de tests/ con pruebas.
func suite(nombre string) bool {
	rutas, _ := filepath.Glob(filepath.Join(raiz, "tests", nombre, "test_*.c"))
	return len(rutas) > 0
}

func buscarRaiz() string {
	dir, _ := os.Getwd()
	for !existe(filepath.Join(dir, "tests", "qa", "go.mod")) {
		padre := filepath.Dir(dir)
		if padre == dir {
			salir("ejecutar dentro del repositorio de MiFutbolC")
		}
		dir = padre
	}
	return dir
}

func salir(motivo string) {
	fmt.Fprintln(os.Stderr, motivo)
	os.Exit(2)
}

func main() {
	raiz = buscarRaiz()
	dirQA = filepath.Join(raiz, "build", "qa")
	args, perfil := os.Args[1:], ""
	if len(args) > 0 && !strings.HasPrefix(args[0], "-") {
		perfil, args = args[0], args[1:]
	}
	var c corrida
	sueltos := flag.String("pasos", "", "lista separada por comas en lugar de un perfil")
	flag.StringVar(&c.build, "build", "build/qa-release", "carpeta de compilacion, desde la raiz")
	flag.IntVar(&c.j, "j", max(2, runtime.NumCPU()/2), "procesos a la vez")
	flag.IntVar(&c.segundos, "segundos", 300, "libFuzzer, por objetivo")
	flag.IntVar(&c.mutantes, "mutantes", 25, "por modulo (0: todos)")
	flag.StringVar(&c.modulos, "modulos", strings.Join(modulosMutados, ","), "modulos que se mutan, o todos")
	flag.BoolVar(&c.repetir, "repetir", false, "solo los mutantes que sobrevivieron en la corrida anterior")
	flag.BoolVar(&c.seguir, "seguir", false, "solo los mutantes que todavia no se probaron (corrida cortada)")
	flag.BoolVar(&c.informar, "informar", false, "cobertura: no corre las pruebas, informa lo ya contado en build/cobertura")
	flag.Uint64Var(&c.semilla, "semilla", 1, "eleccion de los mutantes")
	flag.IntVar(&c.limite, "limite", 90, "segundos por test y mutante")
	flag.Float64Var(&c.minimo, "minimo-lineas", 0, "cobertura de lineas exigida")
	flag.BoolVar(&c.cortar, "cortar", false, "detenerse en la primera falla")
	flag.CommandLine.Parse(args)
	if perfil == "herramientas" {
		herramientas()
		return
	}
	if !filepath.IsAbs(c.build) {
		c.build = filepath.Join(raiz, c.build)
	}
	lista := perfiles[perfil]
	if lista == nil && perfil != "" && suite(perfil) {
		pasos[perfil] = func(c *corrida) error { return c.ctest(c.build, nil, "-L", "^"+perfil+"$") }
		lista = []string{"compilar", perfil}
	}
	if *sueltos != "" {
		lista = strings.Split(*sueltos, ",")
	}
	if len(lista) == 0 {
		salir("falta el perfil (quick, standard, full, nightly o herramientas), una suite o -pasos")
	}
	for _, p := range lista {
		if pasos[p] == nil {
			salir("no existe el paso " + p)
		}
	}
	if c.ejecutar(lista) {
		os.Exit(1)
	}
}
