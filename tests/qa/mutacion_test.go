package main

import (
	"os"
	"path/filepath"
	"reflect"
	"slices"
	"testing"
)

func TestMutarSoloCodigoQueLlegaAlUsuario(t *testing.T) {
	texto := "#include <a.h>\n" +
		"/* a == b */ int f(P *p) { return p->x + y + z; } // a < b\n" +
		"#ifdef UNIT_TEST\nif (a == b) {}\n#else\nif (!a && s[\"<\"]) {}\n#endif\n" +
		"x <<= 2;\nreturn 1;\n"
	var claves []string
	for _, m := range mutar("m.c", []byte(texto)) {
		claves = append(claves, m.Clave[len("m.c|"):])
	}
	f := "/* a == b */ int f(P *p) { return p->x + y + z; } // a < b|"
	quiero := []string{f + "x + y->x - y|1", f + "y + z->y - z|1",
		`if (!a && s["<"]) {}|(!a->(a|1`, `if (!a && s["<"]) {}|&&->|||1`,
		"return 1;|return 1;->return 0;|1"}
	if !reflect.DeepEqual(claves, quiero) {
		t.Errorf("mutantes:\n%q\nquiero:\n%q", claves, quiero)
	}
}

// Cambiar la rama de otro sistema da un programa igual: nadie podria notarlo.
func TestMutarSoloLoQueSeCompilaAca(t *testing.T) {
	texto := "#ifdef _WIN32\nw = a == b;\n#else\nl = a == b;\n#endif\n" +
		"#ifndef _WIN32\nl = a < b;\n#endif\n" +
		"#if defined(_WIN32) && defined(_MSC_VER)\nm = a == b;\n#else\n#ifdef OTRA\nx = a == b;\n#endif\n#endif\n"
	propias, ajenas := "w = ", "l = "
	if !windows {
		propias, ajenas = ajenas, propias
	}
	vistas := map[string]bool{}
	for _, m := range mutar("m.c", []byte(texto)) {
		vistas[m.Clave[len("m.c|"):][:4]] = true
	}
	if !vistas[propias] || !vistas["x = "] || vistas[ajenas] || vistas["m = "] {
		t.Errorf("%v", vistas)
	}
}

func TestPartirRespetaComillas(t *testing.T) {
	if a := partir(`cc "-I a b" -o  "a b.o" ""`); len(a) != 5 || a[3] != "a b.o" {
		t.Errorf("%q", a)
	}
}

func TestIgnoradasSumaLosResumenesDeUnity(t *testing.T) {
	junit := "3 Tests 0 Failures 0 Ignored \nOK\n</system-out>\n9 Tests 0 Failures 2 Ignored \nOK\n12 Tests 1 Failures 10 Ignored \n"
	if n := ignoradas(junit); n != 12 {
		t.Error(n)
	}
}

func TestHuellaNotaLoQueSeCreaCambiaOBorra(t *testing.T) {
	dir := t.TempDir()
	escribir := func(nombre, texto string) {
		if err := os.WriteFile(filepath.Join(dir, nombre), []byte(texto), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	escribir("igual", "a")
	escribir("cambia", "a")
	escribir("borrado", "a")
	antes := huella([]string{dir})
	if d := diferencias(antes, huella([]string{dir})); len(d) != 0 {
		t.Fatal(d)
	}
	escribir("cambia", "ab")
	escribir("nuevo", "")
	os.Remove(filepath.Join(dir, "borrado"))
	quiero := []string{filepath.Join(dir, "borrado"), filepath.Join(dir, "cambia"), filepath.Join(dir, "nuevo")}
	if d := diferencias(antes, huella([]string{dir})); !slices.Equal(d, quiero) {
		t.Fatal(d)
	}
}

func TestVecesCorrigeEnterosDe32Bits(t *testing.T) {
	if veces(-147753472) != 4147213824 || veces(5) != 5 {
		t.Error("veces")
	}
}

func TestTotalEntiendeElResumenDeCadaCTest(t *testing.T) {
	for texto, espero := range map[string][2]string{
		"100% tests passed, 0 tests failed out of 87": {"0", "87"},
		"100% tests passed out of 85":                 {"", "85"}, // CMake 4.5
		"99% tests passed, 1 tests failed out of 85":  {"1", "85"},
	} {
		m := reTotal.FindStringSubmatch(texto)
		if m == nil || m[2] != espero[0] || m[3] != espero[1] {
			t.Errorf("%q: %q", texto, m)
		}
	}
}
