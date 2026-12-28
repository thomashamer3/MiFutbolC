package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"runtime"
	"slices"
	"sort"
	"strings"
	"time"
)

var suitesCobertura = []string{"unit", "integration", "system", "regression", "database", "error_handling",
	"memory", "security", "concurrency", "portability", "fuzz"}

// Lo que se usa del JSON de "gcov --json-format".
type gcovSalida struct {
	Files []gcovArchivo
}

type gcovArchivo struct {
	File      string
	Functions []struct {
		Name           string
		StartLine      int   `json:"start_line"`
		ExecutionCount int64 `json:"execution_count"`
	}
	Lines []struct {
		LineNumber int `json:"line_number"`
		Count      int64
		Branches   []struct {
			Count int64
		}
	}
}

type rama struct{ linea, numero int }

type funcion struct {
	nombre string
	suites map[string]bool
}

type modulo struct {
	lineas    map[int]int64
	ramas     map[rama]int64
	funciones map[int]*funcion // por linea donde empieza
}

// veces corrige a gcov: en Windows escribe en 32 bits lo que cuenta en 64, y las
// vueltas de PBKDF2 pasan de 2^31.
func veces(n int64) int64 {
	if n < 0 {
		return n + 1<<32
	}
	return n
}

// notasDe busca en build las notas de gcov de los .c de la app. Los test_interno_* y
// test_arranque (main.c) incluyen el .c que prueban: ahi las notas son las del test.
func notasDe(build string) (notas []string, err error) {
	propios := map[string]bool{"test_arranque.c": true}
	for _, f := range fuentes() {
		propios[f] = true
	}
	err = filepath.WalkDir(build, func(ruta string, d fs.DirEntry, err error) error {
		if err == nil && strings.HasSuffix(ruta, ".gcno") &&
			(propios[strings.TrimSuffix(d.Name(), ".gcno")] || strings.HasPrefix(d.Name(), "test_interno_")) {
			notas = append(notas, ruta)
		}
		return err
	})
	return notas, err
}

func leerGcov(gcov, build string, notas []string) (salidas []gcovSalida, err error) {
	cmd := exec.Command(gcov, append([]string{"--json-format", "--stdout", "--branch-probabilities"}, notas...)...)
	cmd.Dir = build
	tubo, err := cmd.StdoutPipe()
	if err == nil {
		err = cmd.Start()
	}
	if err != nil {
		return nil, err
	}
	for d := json.NewDecoder(tubo); d.More(); {
		var s gcovSalida
		if err = d.Decode(&s); err != nil {
			break
		}
		salidas = append(salidas, s)
	}
	return salidas, errors.Join(err, cmd.Wait())
}

func (m *modulo) sumar(f gcovArchivo, suite string) {
	for _, fn := range f.Functions {
		if m.funciones[fn.StartLine] == nil {
			m.funciones[fn.StartLine] = &funcion{fn.Name, map[string]bool{}}
		}
		if fn.ExecutionCount != 0 {
			m.funciones[fn.StartLine].suites[suite] = true
		}
	}
	for _, l := range f.Lines {
		m.lineas[l.LineNumber] += veces(l.Count)
		for i, b := range l.Branches {
			m.ramas[rama{l.LineNumber, i}] += veces(b.Count)
		}
	}
}

// sumar agrega a modulos lo que gcov cuenta en build para una suite. Cada .c se
// compila dos veces (la app y los tests, con UNIT_TEST): se juntan por linea.
func (c *corrida) sumar(build, suite string, modulos map[string]*modulo) error {
	gcov, err := exigir("gcov")
	if err != nil {
		return err
	}
	notas, err := notasDe(build)
	if err != nil {
		return err
	}
	const lote = 20
	lotes := (len(notas) + lote - 1) / lote
	salidas, errores := make([][]gcovSalida, lotes), make([]error, lotes)
	enParalelo(c.j, lotes, func(i int) {
		salidas[i], errores[i] = leerGcov(gcov, build, notas[i*lote:min(len(notas), (i+1)*lote)])
	})
	if err := errors.Join(errores...); err != nil {
		return fmt.Errorf("gcov: %w", err)
	}
	for _, salida := range slices.Concat(salidas...) {
		for _, f := range salida.Files {
			rel, err := filepath.Rel(raiz, filepath.FromSlash(f.File))
			if err != nil || strings.ContainsAny(rel, `/\`) || terceros.MatchString(rel) {
				continue
			}
			if modulos[rel] == nil {
				modulos[rel] = &modulo{map[int]int64{}, map[rama]int64{}, map[int]*funcion{}}
			}
			modulos[rel].sumar(f, suite)
		}
	}
	return nil
}

type cuenta struct{ Cubiertas, Total int }

func (c cuenta) porcentaje() float64 {
	if c.Total == 0 {
		return 100
	}
	return 100 * float64(c.Cubiertas) / float64(c.Total)
}

func (c cuenta) String() string { return fmt.Sprintf("%.1f", c.porcentaje()) }

func (c *cuenta) agregar(o cuenta) { c.Cubiertas += o.Cubiertas; c.Total += o.Total }

func contar[K comparable](m map[K]int64) (c cuenta) {
	for _, n := range m {
		c.Total++
		if n > 0 {
			c.Cubiertas++
		}
	}
	return c
}

type resumen struct{ Lineas, Ramas, Funciones cuenta }

func (m *modulo) resumen() resumen {
	r := resumen{Lineas: contar(m.lineas), Ramas: contar(m.ramas)}
	for _, f := range m.funciones {
		r.Funciones.Total++
		if len(f.suites) > 0 {
			r.Funciones.Cubiertas++
		}
	}
	return r
}

func (c *corrida) buildCobertura() (string, error) {
	build := filepath.Join(raiz, "build", "cobertura")
	if err := c.configurar(build, "None", "gcc", nil, "-DCMAKE_C_FLAGS=--coverage -O0 -g"); err != nil {
		return "", err
	}
	return build, c.construir(build, nil)
}

func (c *corrida) cobertura() error {
	build, err := c.buildCobertura()
	if err != nil {
		return err
	}
	modulos := map[string]*modulo{}
	if c.informar {
		if err := c.sumar(build, "unit", modulos); err != nil {
			return err
		}
		return c.informarCobertura(modulos)
	}
	for _, suite := range suitesCobertura {
		if err := borrarConteos(build); err != nil {
			return err
		}
		if err := c.ctest(build, nil, "-L", "^"+suite+"$"); err != nil {
			return err
		}
		if err := c.sumar(build, suite, modulos); err != nil {
			return err
		}
	}
	c.detalle = nil
	return c.informarCobertura(modulos)
}

func borrarConteos(build string) error {
	return filepath.WalkDir(build, func(ruta string, d fs.DirEntry, err error) error {
		if err == nil && strings.HasSuffix(ruta, ".gcda") {
			return os.Remove(ruta)
		}
		return err
	})
}

func (c *corrida) informarCobertura(modulos map[string]*modulo) error {
	var total resumen
	por := map[string]resumen{}
	for nombre, m := range modulos {
		r := m.resumen()
		por[nombre] = r
		total.Lineas.agregar(r.Lineas)
		total.Ramas.agregar(r.Ramas)
		total.Funciones.agregar(r.Funciones)
		if err := anotarFuente(nombre, m); err != nil {
			return err
		}
	}
	b, _ := json.MarshalIndent(map[string]any{"total": total, "modulos": por}, "", " ")
	if err := os.WriteFile(filepath.Join(carpeta(), "cobertura.json"), b, 0o644); err != nil {
		return err
	}
	if err := matriz(modulos, por, total); err != nil {
		return err
	}
	c.anotar("lineas %v %%, funciones %v %%, ramas %v %%", total.Lineas, total.Funciones, total.Ramas)
	if total.Lineas.porcentaje() < c.minimo {
		return fmt.Errorf("la cobertura de lineas bajo de %v %%", c.minimo)
	}
	return nil
}

// ramasSinTomar cuenta, por linea, las ramas que nunca se tomaron. En una linea que
// no corrio no hace falta: ya figura con #####.
func (m *modulo) ramasSinTomar() map[int]int {
	faltan := map[int]int{}
	for r, n := range m.ramas {
		if n == 0 && m.lineas[r.linea] > 0 {
			faltan[r.linea]++
		}
	}
	return faltan
}

// anotarFuente escribe build/qa/cobertura/<modulo>.txt: veces que corrio cada linea
// y, con "!", cuantas de sus ramas no se tomaron nunca.
func anotarFuente(nombre string, m *modulo) error {
	b, err := os.ReadFile(filepath.Join(raiz, nombre))
	if err != nil {
		return err
	}
	var s strings.Builder
	faltan := m.ramasSinTomar()
	for i, texto := range strings.Split(strings.ReplaceAll(string(b), "\r\n", "\n"), "\n") {
		cuantas := "-"
		if n, hay := m.lineas[i+1]; hay && n == 0 {
			cuantas = "#####"
		} else if hay {
			cuantas = fmt.Sprint(n)
		}
		ramas := ""
		if n := faltan[i+1]; n > 0 {
			ramas = fmt.Sprintf("!%d", n)
		}
		fmt.Fprintf(&s, "%12s %4s %5d  %s\n", cuantas, ramas, i+1, texto)
	}
	return os.WriteFile(filepath.Join(carpeta("cobertura"), nombre+".txt"), []byte(s.String()), 0o644)
}

var (
	reInclude = regexp.MustCompile(`#include "(\w+)\.h"`)
	reAncla   = regexp.MustCompile(`[^a-z0-9_-]`)
)

// inclusiones dice que tests incluyen el .h de cada modulo.
func inclusiones() (map[string][]string, error) {
	incluyen := map[string][]string{}
	err := filepath.WalkDir(filepath.Join(raiz, "tests"), func(ruta string, d fs.DirEntry, err error) error {
		if err != nil || !strings.HasSuffix(ruta, ".c") {
			return err
		}
		b, err := os.ReadFile(ruta)
		for _, m := range reInclude.FindAllStringSubmatch(string(b), -1) {
			incluyen[m[1]+".c"] = append(incluyen[m[1]+".c"], strings.TrimSuffix(d.Name(), ".c"))
		}
		return err
	})
	return incluyen, err
}

// marcar devuelve la fila de una funcion en la matriz.
func (f *funcion) marcar() string {
	fila := "| `" + f.nombre + "` |"
	if len(f.suites) == 0 {
		fila = "| **sin test** `" + f.nombre + "` |"
	}
	for _, suite := range suitesCobertura {
		if f.suites[suite] {
			fila += " X |"
		} else {
			fila += "  |"
		}
	}
	return fila + "\n"
}

// matriz escribe que suites ejecutan cada funcion, segun lo medido.
func matriz(modulos map[string]*modulo, por map[string]resumen, total resumen) error {
	incluyen, err := inclusiones()
	if err != nil {
		return err
	}
	var s strings.Builder
	fmt.Fprintf(&s, `# Matriz de cobertura

Generada por `+"`go run -C tests/qa . -pasos cobertura`"+` el %s en %s, commit %s.
No se edita a mano: copiar `+"`build/qa/TEST_COVERAGE_MATRIX.md`"+`.

Total: líneas %v %% (%d de %d), ramas %v %% (%d de %d), funciones %v %% (%d de %d).

Una X significa que la suite **ejecuta** la función, no que compruebe todo su resultado: para eso están las
pruebas de mutación. Las suites `+"`stress` y `performance`"+` recorren las mismas pantallas y no se miden acá.

## Módulos

| Módulo | Líneas %% | Ramas %% | Funciones | Sin ejecutar | Tests que lo incluyen |
|---|---|---|---|---|---|
`, time.Now().Format("2006-01-02"), runtime.GOOS, commit(),
		total.Lineas, total.Lineas.Cubiertas, total.Lineas.Total,
		total.Ramas, total.Ramas.Cubiertas, total.Ramas.Total,
		total.Funciones, total.Funciones.Cubiertas, total.Funciones.Total)
	for _, n := range ordenadas(modulos) {
		r := por[n]
		tests := strings.Join(incluyen[n], ", ")
		if tests == "" {
			tests = "por los menús (system)"
		}
		fmt.Fprintf(&s, "| [%s](#%s) | %v | %v | %d | %d | %s |\n", n,
			reAncla.ReplaceAllString(strings.ToLower(n), ""), r.Lineas, r.Ramas, r.Funciones.Total,
			r.Funciones.Total-r.Funciones.Cubiertas, tests)
	}
	s.WriteString("\n## Funciones\n")
	for _, n := range ordenadas(modulos) {
		fmt.Fprintf(&s, "\n### %s\n\n| Función | %s |\n|---|%s\n", n, strings.Join(suitesCobertura, " | "),
			strings.Repeat("---|", len(suitesCobertura)))
		var inicios []int
		for l := range modulos[n].funciones {
			inicios = append(inicios, l)
		}
		sort.Ints(inicios)
		for _, l := range inicios {
			s.WriteString(modulos[n].funciones[l].marcar())
		}
	}
	return os.WriteFile(filepath.Join(carpeta(), "TEST_COVERAGE_MATRIX.md"), []byte(s.String()), 0o644)
}
