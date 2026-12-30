package main

import (
	"os"
	"path/filepath"
	"reflect"
	"slices"
	"strings"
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

func TestPartirConservaUnaComillaEscapada(t *testing.T) {
	quiero := []string{"cc", `-DDIR="D:/Lenguaje C/t"`, "a/b.c"}
	if got := partir(`cc "-DDIR=\"D:/Lenguaje C/t\"" a\b.c`); !reflect.DeepEqual(got, quiero) {
		t.Errorf("%q", got)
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

func TestMapaUsaLaUltimaLineaConCodigo(t *testing.T) {
	a := prueba{nombre: "a"}
	m := &mapa{map[string]map[int][]prueba{"m.c": {10: {a}, 12: nil}}}
	if l := m.deLinea("m.c", 11); len(l) != 1 || l[0] != a {
		t.Errorf("la 11 continua la 10: %v", l)
	}
	if l := m.deLinea("m.c", 12); len(l) != 0 {
		t.Errorf("por la 12 no pasa ninguno: %v", l)
	}
	if l := m.deLinea("m.c", 9); l != nil {
		t.Errorf("antes no hay codigo: %v", l)
	}
	if l := m.testsDelModulo("m.c"); len(l) != 1 {
		t.Errorf("%v", l)
	}
}

func TestRepetirConservaLosDemasResultados(t *testing.T) {
	anteriores := []mutante{{Clave: "a", Estado: sobrevive}, {Clave: "b", Estado: muerto}, {Clave: "c", Estado: sobrevive}}
	otra := soloSobrevivientes([]mutante{{Clave: "a"}, {Clave: "b"}, {Clave: "nuevo"}}, anteriores)
	if len(otra) != 1 || otra[0].Clave != "a" {
		t.Fatalf("se repiten %v", otra)
	}
	otra[0].Estado = muerto
	if faltan := sinProbar([]mutante{{Clave: "a"}, {Clave: "b"}, {Clave: "nuevo"}}, anteriores); len(faltan) != 1 ||
		faltan[0].Clave != "nuevo" {
		t.Fatalf("faltan %v", faltan)
	}
	estados := map[string]string{}
	for _, m := range juntar(anteriores, otra) {
		estados[m.Clave] += m.Estado
	}
	if len(estados) != 3 || estados["a"] != muerto || estados["b"] != muerto || estados["c"] != sobrevive {
		t.Fatalf("queda %v", estados)
	}
}

func TestLaPruebaQueIncluyeElModuloSeEnlazaMutada(t *testing.T) {
	orden := []string{"cc", "soporte.dir/unity.c.obj", "tests/test_interno_x.dir/unit/test_interno_x.c.obj", "libcore.a", "-o", "x.exe"}
	if got := strings.Join(ordenEnlace(orden, "M.o", "m.exe", "test_interno_x"), " "); got !=
		"cc M.o soporte.dir/unity.c.obj libcore.a -o m.exe" {
		t.Error(got)
	}
	if got := strings.Join(ordenEnlace(orden, "M.o", "m.exe", ""), " "); !strings.Contains(got, "test_interno_x.c.obj") {
		t.Error(got)
	}
}

func TestLasPruebasInternasSoloEstanEnWindows(t *testing.T) {
	defer func(antes string) { raiz = antes }(raiz)
	raiz = filepath.Join("..", "..")
	interna := map[bool]string{true: "test_interno_utils"}[windows]
	if nombre, _ := quienIncluye("utils.c"); nombre != interna {
		t.Errorf("utils.c: %q", nombre)
	}
	if nombre, _ := quienIncluye("main.c"); nombre != "test_arranque" {
		t.Errorf("main.c: %q", nombre)
	}
	if hay := slices.Contains(testsDeMutacion(), "test_interno_utils"); hay != windows {
		t.Errorf("test_interno_utils en la lista: %v", hay)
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
