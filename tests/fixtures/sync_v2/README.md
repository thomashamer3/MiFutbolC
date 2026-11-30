# Fixtures del contrato de sincronización v2

Copia literal de `MiFutbolServidor/fixtures/*.json` (repo hub, rama
`feat/sync-contrato-v2`, T1). Son los ejemplos normativos de
`MiFutbolServidor/CONTRATO_SYNC.md` (sección 7): el cuerpo de un registro de
PocketBase sin `owner`. Si el hub cambia un fixture, se vuelve a copiar acá;
no se editan en este repo.

Los usa `tests/test_sync.c`: `serializar(parsear(F)) == F.payload`, LWW,
conflictos, lápidas y cursor.
