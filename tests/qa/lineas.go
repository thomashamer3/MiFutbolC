package main

import (
	"context"
	"errors"
	"fmt"
	"io/fs"
	"maps"
	"os"
	"os/exec"
	"path/filepath"
	"slices"
	"strings"
	"sync"
	"time"
)

// Que tests pasan por cada linea: la mutacion solo corre los que pueden notar el
// cambio, y una linea por la que no pasa ninguno se sabe sin compilar nada.

type prueba struct {
	nombre string
	tarda  time.Duration
}

type mapa struct {
	// modulo -> linea -> tests, del mas rapido al mas lento. Las lineas con codigo
	// por las que no pasa ninguno estan, con la lista vacia.
	lineas map[string]map[int][]prueba
}

// testsDeMutacion son los ejecutables de las suites que comprueban resultados.
func testsDeMutacion() (nombres []string) {
	for suite := range suitesMutacion {
		patron := filepath.Join(raiz, "tests", suite, "test_*.c")
		if suite == "tests" {
			patron = filepath.Join(raiz, "tests", "test_*.c")
		}
		rutas, _ := filepath.Glob(patron)
		for _, r := range rutas {
			nombre := strings.TrimSuffix(filepath.Base(r), ".c")
			if windows || !strings.HasPrefix(nombre, "test_interno_") { // las demas no se compilan
				nombres = append(nombres, nombre)
			}
		}
	}
	slices.Sort(nombres)
	return nombres
}

// mapear corre cada test en el build de cobertura, con sus conteos aparte.
func (c *corrida) mapear(modulos []string, libres chan string) (*mapa, error) {
	gcov, err := exigir("gcov")
	if err != nil {
		return nil, err
	}
	build, err := c.buildCobertura()
	if err != nil {
		return nil, err
	}
	notas := map[string]string{}
	err = filepath.WalkDir(filepath.Join(build, "tests"), func(ruta string, d fs.DirEntry, err error) error {
		if m := strings.TrimSuffix(d.Name(), ".gcno"); err == nil && slices.Contains(modulos, m) {
			notas[m] = ruta
		}
		return err
	})
	if err != nil {
		return nil, err
	}
	m := &mapa{map[string]map[int][]prueba{}}
	incluidos := map[string]string{} // prueba -> su nota, que cuenta el modulo que incluye
	for _, modulo := range modulos {
		if t, ruta := quienIncluye(modulo); t != "" {
			incluidos[t] = filepath.Join(build, "tests", "CMakeFiles", t+".dir", filepath.Base(filepath.Dir(ruta)), t+".c.gcno")
		}
	}
	tests := testsDeMutacion()
	errores := make([]error, len(tests))
	var candado sync.Mutex
	enParalelo(c.j, len(tests), func(i int) {
		dir := <-libres
		defer func() { libres <- dir }()
		p, salidas, err := correrContando(gcov, build, tests[i], dir, notas, incluidos[tests[i]])
		if err != nil {
			errores[i] = fmt.Errorf("%s: %w", tests[i], err)
			return
		}
		candado.Lock()
		defer candado.Unlock()
		m.agregar(p, salidas)
	})
	for _, lineas := range m.lineas {
		for _, lista := range lineas {
			slices.SortFunc(lista, func(a, b prueba) int { return int(a.tarda - b.tarda) })
		}
	}
	return m, errors.Join(errores...)
}

func correrContando(gcov, build, test, dir string, notas map[string]string, propia string) (p prueba,
	s []gcovSalida, err error) {
	conteos, err := os.MkdirTemp(dir, "gcov")
	if err != nil {
		return p, nil, err
	}
	defer os.RemoveAll(conteos)
	var propias []string
	usadas := slices.Collect(maps.Values(notas))
	if propia != "" {
		usadas = append(usadas, propia)
	}
	for _, nota := range usadas {
		b, err := os.ReadFile(nota)
		if err != nil {
			return p, nil, err
		}
		copia := filepath.Join(conteos, filepath.Base(nota))
		if err := os.WriteFile(copia, b, 0o644); err != nil {
			return p, nil, err
		}
		propias = append(propias, copia)
	}
	ctx, cancelar := context.WithTimeout(context.Background(), 10*time.Minute)
	defer cancelar()
	cmd := exec.CommandContext(ctx, filepath.Join(build, conExe(test)))
	cmd.Dir = dir
	// Los conteos quedan sueltos en esa carpeta, junto a sus notas.
	cmd.Env = append(os.Environ(), "GCOV_PREFIX="+conteos, "GCOV_PREFIX_STRIP=99")
	empezo := time.Now()
	if texto, err := cmd.CombinedOutput(); err != nil {
		return p, nil, fmt.Errorf("%w: %s", err, texto[max(0, len(texto)-300):])
	}
	p = prueba{test, time.Since(empezo)}
	s, err = leerGcov(gcov, conteos, propias)
	return p, s, err
}

func (m *mapa) agregar(p prueba, salidas []gcovSalida) {
	for _, s := range salidas {
		for _, f := range s.Files {
			modulo := filepath.Base(filepath.FromSlash(f.File))
			if m.lineas[modulo] == nil {
				m.lineas[modulo] = map[int][]prueba{}
			}
			for _, l := range f.Lines {
				lista := m.lineas[modulo][l.LineNumber]
				if l.Count != 0 && !slices.Contains(lista, p) {
					lista = append(lista, p)
				}
				m.lineas[modulo][l.LineNumber] = lista
			}
		}
	}
}

// deLinea devuelve los tests que pasan por una linea. gcov no cuenta las que
// continuan una expresion: valen los de la ultima linea con codigo antes de esa.
func (m *mapa) deLinea(modulo string, linea int) []prueba {
	for l := linea; l > 0; l-- {
		if lista, hay := m.lineas[modulo][l]; hay {
			return lista
		}
	}
	return nil
}
