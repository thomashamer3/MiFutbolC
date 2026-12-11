# Fixtures del contrato de sincronización v2

Copia literal de `MiFutbolServidor/fixtures/*.json` (repo hub, rama
`feat/sync-contrato-v2`, T1). Son los ejemplos normativos de
`MiFutbolServidor/CONTRATO_SYNC.md` (sección 7): el cuerpo de un registro de
PocketBase sin `owner`. Si el hub cambia un fixture, se vuelve a copiar acá;
no se editan en este repo.

Los usa `tests/test_sync.c`: `serializar(parsear(F)) == F.payload`, LWW,
conflictos, lápidas y cursor.

## Requisito del servidor

Cada colección `*_sync` necesita el índice `UNIQUE(owner, uuid)` (regla 1 del
contrato; lo crea `MiFutbolServidor/pb_migrations/1795564800_sync_v2.js`).
La subida lo usa: un registro que nunca se subió va directo al POST, y si ya
existía en el servidor, el 400 `validation_not_unique` hace que se consulte y
se concilie. Sin ese índice, ese caso duplicaría el registro.
