package main

import (
	"bytes"
	"cmp"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"math/rand/v2"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"slices"
	"strings"
	"sync"
	"time"
)

// Pruebas de mutacion: cambia un operador del modulo y mira si algun test falla.
//
// No toca el codigo fuente: compila la version mutada aparte y la enlaza antes que
// la biblioteca. A cada mutante lo prueban los tests que pasan por esa linea (ver
// lineas.go). Un mutante que no cambia el comportamiento se anota en
// tests/mutantes_equivalentes.txt con la clave que muestra el registro y una
// explicacion, y no cuenta en el puntaje.

var modulosMutados = []string{"utils.c", "usuarios.c", "db.c", "import.c", "undo.c", "recordatorios.c", "clima_diferido.c",
	"torneo.c", "temporada.c", "financiamiento.c", "partido.c", "equipo.c", "export_ods.c"}

var suitesMutacion = map[string]bool{"tests": true, "unit": true, "integration": true, "regression": true,
	"database": true, "security": true, "portability": true}

const (
	muerto      = "muerto"
	sobrevive   = "sobrevive"
	equivalente = "equivalente"
	noCompila   = "no compila"
)

type mutante struct {
	Modulo string `json:"modulo"`
	Linea  int    `json:"linea"`
	Clave  string `json:"clave"`
	Estado string `json:"estado"`
	Test   string `json:"test"`
	texto  []byte
}

// Los que no se mutan estan primero para que "->" no se tome como "-" y ">".
var reOperador = regexp.MustCompile(`->|<<=?|>>=?|==|!=|<=|>=|&&|\|\||\+\+|\+=|-=|--` +
	`|<|>|[\w)\]] [-+*/] [\w(]|return [01];|\(![\w(]|\bbreak;`)

var cambios = map[string][]string{
	"==": {"!="}, "!=": {"=="}, "<=": {"<", ">"}, ">=": {">", "<"}, "<": {"<=", ">="}, ">": {">=", "<="},
	"&&": {"||"}, "||": {"&&"}, "++": {"--"}, "+=": {"-="}, "-=": {"+="}, "break;": {";"},
	"return 1;": {"return 0;"}, "return 0;": {"return 1;"},
}

var contrarios = map[byte]string{'+': "-", '-': "+", '*': "/", '/': "*"}

// reemplazos devuelve con que se cambia un operador encontrado.
func reemplazos(op string) []string {
	switch {
	case strings.HasPrefix(op, "(!"):
		return []string{"(" + op[2:]}
	case len(op) == 5 && op[1] == ' ' && op[3] == ' ':
		return []string{op[:2] + contrarios[op[2]] + op[3:]}
	}
	return cambios[op]
}

var reNoCodigo = regexp.MustCompile(`(?sm)/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'` +
	`|^[ \t]*#(?:\\\n|[^\n])*`)

// seCompila dice si la rama de un #if (sin "#") y la de su #else llegan al programa
// en este sistema. Una condicion que no se conoce cuenta como que si.
func seCompila(condicion string) (rama, siNo bool) {
	switch condicion {
	case "ifdef UNIT_TEST", "ifdef _MSC_VER", "if defined(_WIN32) && defined(_MSC_VER)":
		return false, true
	case "ifdef _WIN32", "if defined(_WIN32)":
		return windows, !windows
	case "ifndef _WIN32", "if !defined(_WIN32)":
		return !windows, windows
	}
	return true, true
}

// tapar deja en blanco el texto, con los mismos saltos de linea.
func tapar(b []byte) []byte {
	s := bytes.Repeat([]byte(" "), len(b))
	for i, c := range b {
		if c == '\n' {
			s[i] = c
		}
	}
	return s
}

type condicional struct {
	desde int // donde empieza lo que no se compila, o -1
	siNo  bool
}

func desde(compila bool, pos int) int {
	if compila {
		return -1
	}
	return pos
}

// aplicarDirectiva sigue los #if anidados y tapa en codigo cada rama que no se
// compila cuando termina, en pos.
func aplicarDirectiva(codigo []byte, pila []condicional, d string, pos int) []condicional {
	if strings.HasPrefix(d, "if") {
		rama, siNo := seCompila(d)
		return append(pila, condicional{desde(rama, pos), siNo})
	}
	fin := strings.HasPrefix(d, "endif")
	if len(pila) == 0 || !fin && !strings.HasPrefix(d, "el") {
		return pila
	}
	tope := &pila[len(pila)-1]
	if tope.desde >= 0 {
		copy(codigo[tope.desde:pos], tapar(codigo[tope.desde:pos]))
	}
	if fin {
		return pila[:len(pila)-1]
	}
	tope.desde = desde(tope.siNo, pos)
	return pila
}

// soloCodigo devuelve el texto con el mismo largo, pero en blanco los comentarios,
// las cadenas, las directivas y lo que no se compila en la app de este sistema.
func soloCodigo(texto []byte) []byte {
	codigo := reNoCodigo.ReplaceAllFunc(texto, tapar)
	var pila []condicional
	pos := 0
	for _, linea := range bytes.SplitAfter(texto, []byte("\n")) {
		if d, ok := strings.CutPrefix(strings.TrimSpace(string(linea)), "#"); ok {
			pila = aplicarDirectiva(codigo, pila, strings.Join(strings.Fields(d), " "), pos)
		}
		pos += len(linea)
	}
	return codigo
}

func mutar(nombre string, texto []byte) []mutante {
	texto = bytes.ReplaceAll(texto, []byte("\r\n"), []byte("\n"))
	codigo := soloCodigo(texto)
	lineas := strings.Split(string(texto), "\n")
	vistos := map[string]int{}
	var lista []mutante
	for desde := 0; desde < len(codigo); {
		m := reOperador.FindIndex(codigo[desde:])
		if m == nil {
			break
		}
		a, z := desde+m[0], desde+m[1]
		op := string(codigo[a:z])
		linea := bytes.Count(texto[:a], []byte("\n"))
		for _, cambio := range reemplazos(op) {
			base := fmt.Sprintf("%s|%s|%s->%s", nombre, strings.TrimSpace(lineas[linea]), op, cambio)
			vistos[base]++
			mutado := append(append(append([]byte{}, texto[:a]...), cambio...), texto[z:]...)
			lista = append(lista, mutante{Modulo: nombre, Linea: linea + 1,
				Clave: fmt.Sprintf("%s|%d", base, vistos[base]), texto: mutado})
		}
		desde = z
		if strings.Contains(op, " ") {
			desde-- // "a + b + c": la b es parte de los dos
		}
	}
	return lista
}

// orden devuelve la llamada al compilador que ninja usa para un objetivo.
func ordenNinja(build, objetivo string) ([]string, error) {
	ninja, err := exigir("ninja")
	if err != nil {
		return nil, err
	}
	b, err := exec.Command(ninja, "-C", build, "-t", "commands", "-s", objetivo).Output()
	if err != nil {
		return nil, fmt.Errorf("ninja no conoce %s: %w", objetivo, err)
	}
	// CMake la envuelve en: cmd /C "cd . && cc ... && cd ."
	texto := strings.TrimSpace(string(b))
	if _, resto, hay := strings.Cut(texto, ` /C "`); hay {
		texto = strings.TrimSuffix(resto, `"`)
	}
	for _, parte := range strings.Split(texto, "&&") {
		if strings.Contains(parte, " -o ") {
			return partir(parte), nil
		}
	}
	return nil, fmt.Errorf("no se entiende la orden de %s", objetivo)
}

// partir separa los argumentos por espacios, respetando las comillas. Una comilla
// escapada es parte del argumento; las demas barras invertidas son de una ruta.
func partir(orden string) (args []string) {
	const escapada = '\x00'
	orden = strings.ReplaceAll(strings.ReplaceAll(orden, `\"`, string(escapada)), `\`, "/")
	var actual strings.Builder
	comilla, hay := rune(0), false
	for _, r := range orden + " " {
		switch {
		case r == escapada:
			actual.WriteRune('"')
			hay = true
		case comilla != 0 && r == comilla:
			comilla = 0
		case comilla == 0 && (r == '"' || r == '\''):
			comilla, hay = r, true
		case comilla == 0 && r == ' ':
			if hay {
				args = append(args, actual.String())
			}
			actual.Reset()
			hay = false
		default:
			actual.WriteRune(r)
			hay = true
		}
	}
	return args
}

func cambiar(orden []string, bandera, valor string) []string {
	nueva := append([]string{}, orden...)
	for i := range nueva[:len(nueva)-1] {
		if nueva[i] == bandera {
			nueva[i+1] = valor
		}
	}
	return nueva
}

// quienIncluye devuelve la prueba que incluye el .c del modulo entero, si hay. No se
// enlaza con la version mutada: se la compila con ella adentro.
func quienIncluye(modulo string) (nombre, ruta string) {
	nombre, carpeta := "test_interno_"+strings.TrimSuffix(modulo, ".c"), "unit"
	if modulo == "main.c" {
		nombre, carpeta = "test_arranque", "integration"
	} else if !windows { // tests/CMakeLists.txt solo las compila en Windows
		return "", ""
	}
	ruta = filepath.Join("tests", carpeta, nombre+".c")
	if _, err := os.Stat(filepath.Join(raiz, ruta)); err != nil {
		return "", ""
	}
	return nombre, ruta
}

type banco struct {
	build    string
	limite   time.Duration
	compilar map[string][]string // de un modulo o de una prueba que incluye uno
	enlazar  map[string][]string
	mapa     *mapa
}

func (c *corrida) prepararBanco(modulos []string, libres chan string) (*banco, error) {
	b := &banco{c.build, time.Duration(c.limite) * time.Second, map[string][]string{}, map[string][]string{}, nil}
	sufijo := ".o"
	if windows {
		sufijo = ".obj"
	}
	var err error
	for _, m := range modulos {
		if m != "main.c" {
			if b.compilar[m], err = ordenNinja(c.build,
				"tests/CMakeFiles/mifutbolc_core_test.dir/__/"+m+sufijo); err != nil {
				return nil, err
			}
		}
		if t, ruta := quienIncluye(m); t != "" {
			objeto := "tests/CMakeFiles/" + t + ".dir/" + filepath.Base(filepath.Dir(ruta)) + "/" + t + ".c" + sufijo
			if b.compilar[t], err = ordenNinja(c.build, objeto); err != nil {
				return nil, err
			}
		}
	}
	for _, t := range testsDeMutacion() {
		if b.enlazar[t], err = ordenNinja(c.build, conExe(t)); err != nil {
			return nil, err
		}
	}
	b.mapa, err = c.mapear(modulos, libres)
	return b, err
}

var reObjeto = regexp.MustCompile(`\.(obj|o|a)$`)

// compilarMutante compila el modulo mutado, o la prueba que lo incluye.
func (b *banco) compilarMutante(nombre, fuente, objeto, dir string) error {
	orden := b.compilar[nombre]
	for bandera, valor := range map[string]string{"-o": objeto, "-c": fuente, "-MF": filepath.Join(dir, "dep"),
		"-MT": "dep"} {
		orden = cambiar(orden, bandera, valor)
	}
	// Sin optimizar compila mucho mas rapido, y es lo que mas se repite.
	compilar := exec.Command(orden[0], append(orden[1:], "-I", raiz, "-w", "-O0")...)
	compilar.Dir = b.build
	if texto, err := compilar.CombinedOutput(); err != nil {
		return fmt.Errorf("%w: %s", err, texto[:min(len(texto), 300)])
	}
	return nil
}

// ordenEnlace es la orden que enlaza la prueba con el objeto mutado: antes que los
// demas, o en el lugar del de la propia prueba si es la que incluye el modulo.
func ordenEnlace(orden []string, objeto, exe, incluye string) (nueva []string) {
	puesto := false
	for _, a := range cambiar(orden, "-o", exe) {
		if strings.HasPrefix(a, "-Wl,--out-implib") {
			continue
		}
		if !puesto && reObjeto.MatchString(a) {
			nueva, puesto = append(nueva, objeto), true
		}
		if incluye == "" || !strings.Contains(a, "/"+incluye+".c.o") {
			nueva = append(nueva, a)
		}
	}
	return nueva
}

// probar devuelve el estado y el test que detecto el cambio.
func (b *banco) probar(m mutante, tests []prueba, dir string) (string, string) {
	if len(tests) == 0 {
		return sobrevive, "(ninguna prueba pasa por esa linea)"
	}
	// Con el nombre original para que __FILE__ y los .h relativos sean iguales.
	fuente := filepath.Join(dir, m.Modulo)
	if err := os.WriteFile(fuente, m.texto, 0o644); err != nil {
		return noCompila, err.Error()
	}
	interna, ruta := quienIncluye(m.Modulo)
	objetos := map[bool]string{}
	for _, p := range tests {
		t := p.nombre
		incluye := t == interna
		if objetos[incluye] == "" {
			objetos[incluye] = filepath.Join(dir, fmt.Sprintf("%s.%v.o", m.Modulo, incluye))
			nombre, desde := m.Modulo, fuente
			if incluye {
				// Desde una copia en la misma posicion relativa, "../../modulo.c" es el mutado.
				texto, err := os.ReadFile(filepath.Join(raiz, ruta))
				nombre, desde = t, filepath.Join(dir, ruta)
				if err = errors.Join(err, os.MkdirAll(filepath.Dir(desde), 0o755), os.WriteFile(desde, texto, 0o644)); err != nil {
					return noCompila, err.Error()
				}
			}
			if err := b.compilarMutante(nombre, desde, objetos[incluye], dir); err != nil {
				return noCompila, strings.Join(strings.Fields(err.Error()), " ")
			}
		}
		exe := filepath.Join(dir, conExe(t))
		propia := ""
		if incluye {
			propia = t
		}
		orden := ordenEnlace(b.enlazar[t], objetos[incluye], exe, propia)
		enlazar := exec.Command(orden[0], orden[1:]...)
		enlazar.Dir = b.build
		if texto, err := enlazar.CombinedOutput(); err != nil {
			return noCompila, string(texto[max(0, len(texto)-300):])
		}
		// Un mutante puede dejar un bucle sin fin: no hace falta esperar el limite.
		ctx, cancelar := context.WithTimeout(context.Background(), min(b.limite, 10*time.Second+10*p.tarda))
		correr := exec.CommandContext(ctx, exe)
		correr.Dir = dir
		correr.WaitDelay = 5 * time.Second
		err := correr.Run()
		vencio := ctx.Err() != nil
		cancelar()
		os.Remove(exe)
		if vencio {
			return muerto, t + " (tiempo)"
		}
		if err != nil {
			return muerto, t
		}
	}
	return sobrevive, ""
}

// obreros prepara n carpetas de trabajo.
func obreros(temporal string, n int) (chan string, error) {
	libres := make(chan string, n)
	for i := 0; i < n; i++ {
		dir := filepath.Join(temporal, fmt.Sprintf("obrero%d", i))
		// test_utils supone que corre en la carpeta de compilacion.
		if err := errors.Join(os.MkdirAll(filepath.Join(dir, "CMakeFiles"), 0o755),
			os.CopyFS(filepath.Join(dir, "langs"), os.DirFS(filepath.Join(raiz, "langs")))); err != nil {
			return nil, err
		}
		libres <- dir
	}
	return libres, nil
}

// elegirMutantes sortea los mutantes de cada modulo. base son los modulos sin cambiar.
func (c *corrida) elegirMutantes(modulos []string) (elegidos, base []mutante, err error) {
	azar := rand.New(rand.NewPCG(c.semilla, 0))
	for _, nombre := range modulos {
		texto, err := os.ReadFile(filepath.Join(raiz, nombre))
		if err != nil {
			return nil, nil, err
		}
		todos := mutar(nombre, texto)
		azar.Shuffle(len(todos), func(i, k int) { todos[i], todos[k] = todos[k], todos[i] })
		cuantos := len(todos)
		if c.mutantes > 0 {
			cuantos = min(cuantos, c.mutantes)
		}
		fmt.Fprintf(c.registro, "%s: %d de %d mutantes\n", nombre, cuantos, len(todos))
		elegidos = append(elegidos, todos[:cuantos]...)
		base = append(base, mutante{Modulo: nombre, texto: texto})
	}
	return elegidos, base, nil
}

func (c *corrida) informarMutacion(elegidos []mutante) {
	var modulos []string
	cuentas := map[string]map[string]int{"TOTAL": {}}
	for _, m := range elegidos {
		if cuentas[m.Modulo] == nil {
			cuentas[m.Modulo] = map[string]int{}
			modulos = append(modulos, m.Modulo)
		}
		cuentas[m.Modulo][m.Estado]++
		cuentas["TOTAL"][m.Estado]++
		fmt.Fprintf(c.registro, "%-12s%s:%d  %s  %s\n", m.Estado, m.Modulo, m.Linea, m.Clave, m.Test)
	}
	fmt.Fprintf(c.registro, "\n%-24s%9s%12s%14s%13s%9s\n", "modulo", "muertos", "sobreviven", "equivalentes",
		"no compilan", "puntaje")
	for _, n := range append(modulos, "TOTAL") {
		k := cuentas[n]
		fmt.Fprintf(c.registro, "%-24s%9d%12d%14d%13d%8v%%\n", n, k[muerto], k[sobrevive], k[equivalente],
			k[noCompila], cuenta{k[muerto], k[muerto] + k[sobrevive]})
	}
	k := cuentas["TOTAL"]
	c.anotar("%d mutantes, %d muertos, %d sobreviven, %d equivalentes, %d no compilan, puntaje %v %%",
		len(elegidos), k[muerto], k[sobrevive], k[equivalente], k[noCompila],
		cuenta{k[muerto], k[muerto] + k[sobrevive]})
}

// testsDelModulo devuelve los que pasan por alguna linea del modulo.
func (m *mapa) testsDelModulo(modulo string) (lista []prueba) {
	for _, tests := range m.lineas[modulo] {
		for _, t := range tests {
			if !slices.Contains(lista, t) {
				lista = append(lista, t)
			}
		}
	}
	return lista
}

// mutantesAnteriores lee la corrida anterior, sin los que ya no existen en el codigo.
func mutantesAnteriores() (lista []mutante) {
	var anterior struct{ Mutantes []mutante }
	b, err := os.ReadFile(filepath.Join(carpeta(), "mutacion.json"))
	if err != nil || json.Unmarshal(b, &anterior) != nil {
		return nil
	}
	lineas := map[string]int{}
	leidos := map[string]bool{}
	for _, m := range anterior.Mutantes {
		if !leidos[m.Modulo] {
			leidos[m.Modulo] = true
			texto, _ := os.ReadFile(filepath.Join(raiz, m.Modulo))
			for _, actual := range mutar(m.Modulo, texto) {
				lineas[actual.Clave] = actual.Linea
			}
		}
		if m.Linea = lineas[m.Clave]; m.Linea > 0 {
			lista = append(lista, m)
		}
	}
	return lista
}

// soloSobrevivientes deja los que no detecto nadie en la corrida anterior.
func soloSobrevivientes(elegidos, anteriores []mutante) []mutante {
	vivos := map[string]bool{}
	for _, m := range anteriores {
		vivos[m.Clave] = m.Estado == sobrevive
	}
	return slices.DeleteFunc(elegidos, func(m mutante) bool { return !vivos[m.Clave] })
}

// sinProbar deja los que no estan en la corrida anterior.
func sinProbar(elegidos, anteriores []mutante) []mutante {
	probados := map[string]bool{}
	for _, m := range anteriores {
		probados[m.Clave] = true
	}
	return slices.DeleteFunc(elegidos, func(m mutante) bool { return probados[m.Clave] })
}

func (c *corrida) guardarMutantes(lista []mutante) error {
	texto, _ := json.MarshalIndent(map[string]any{"semilla": c.semilla, "mutantes": lista}, "", " ")
	return os.WriteFile(filepath.Join(carpeta(), "mutacion.json"), texto, 0o644)
}

// juntar suma a los recien probados lo que se sabia de los demas.
func juntar(anteriores, nuevos []mutante) []mutante {
	probados := map[string]bool{}
	for _, m := range nuevos {
		probados[m.Clave] = true
	}
	return append(slices.DeleteFunc(slices.Clone(anteriores), func(m mutante) bool { return probados[m.Clave] }), nuevos...)
}

func (c *corrida) mutacion() error {
	modulos := strings.Split(c.modulos, ",")
	if c.modulos == "todos" {
		modulos = fuentes()
	}
	if err := c.compilar(); err != nil {
		return err
	}
	// En la carpeta temporal: suele estar en el disco mas rapido, y cada mutante
	// enlaza de nuevo todos sus tests.
	temporal, err := os.MkdirTemp("", "mifutbolc-mutacion-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(temporal)
	libres, err := obreros(temporal, c.j)
	if err != nil {
		return err
	}
	b, err := c.prepararBanco(modulos, libres)
	if err != nil {
		return err
	}
	probar := func(m *mutante, tests []prueba) {
		dir := <-libres
		m.Estado, m.Test = b.probar(*m, tests, dir)
		libres <- dir
	}

	elegidos, base, err := c.elegirMutantes(modulos)
	if err != nil {
		return err
	}
	anteriores := mutantesAnteriores()
	if c.repetir {
		elegidos = soloSobrevivientes(elegidos, anteriores)
	}
	if c.seguir {
		elegidos = sinProbar(elegidos, anteriores)
	}
	// Sin cambios tienen que pasar; si no, todos los mutantes "mueren".
	enParalelo(c.j, len(base), func(i int) { probar(&base[i], b.mapa.testsDelModulo(base[i].Modulo)) })
	for _, m := range base {
		if m.Estado != sobrevive {
			return fmt.Errorf("%s: los tests ya fallan sin mutar (%s: %s)", m.Modulo, m.Estado, m.Test)
		}
	}
	equivalentes := leerRevisados("mutantes_equivalentes.txt")
	var turno sync.Mutex
	var listos []mutante
	enParalelo(c.j, len(elegidos), func(i int) {
		m := &elegidos[i]
		probar(m, b.mapa.deLinea(m.Modulo, m.Linea))
		if m.Estado == sobrevive && equivalentes[m.Clave] {
			m.Estado = equivalente
		}
		m.texto = nil
		// Puede tardar horas: lo hecho no se pierde si se corta.
		turno.Lock()
		defer turno.Unlock()
		if listos = append(listos, *m); len(listos)%100 == 0 {
			fmt.Printf("%d de %d\n", len(listos), len(elegidos))
			if err := c.guardarMutantes(juntar(anteriores, listos)); err != nil {
				fmt.Println(err)
			}
		}
	})

	elegidos = juntar(anteriores, elegidos)
	slices.SortStableFunc(elegidos, func(a, b mutante) int {
		return cmp.Or(strings.Compare(a.Modulo, b.Modulo), a.Linea-b.Linea)
	})
	c.informarMutacion(elegidos)
	return c.guardarMutantes(elegidos)
}
