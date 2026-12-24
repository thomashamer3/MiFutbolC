package main

import (
	"reflect"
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

func TestPartirRespetaComillas(t *testing.T) {
	if a := partir(`cc "-I a b" -o  "a b.o" ""`); len(a) != 5 || a[3] != "a b.o" {
		t.Errorf("%q", a)
	}
}

func TestVecesCorrigeEnterosDe32Bits(t *testing.T) {
	if veces(-147753472) != 4147213824 || veces(5) != 5 {
		t.Error("veces")
	}
}
