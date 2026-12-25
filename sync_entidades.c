/*
 * Sincronizacion v2 (MiFutbolServidor/CONTRATO_SYNC.md) de cancha, camiseta,
 * botin y partido con PocketBase. Cada entidad es una tabla de campos: la
 * misma tabla alimenta la migracion, el parseo (payload -> fila local), la
 * serializacion (fila local -> payload, con la regla de no degradar), la
 * bajada con cursor del servidor y la subida con deteccion de conflicto.
 */
#include "sync_entidades.h"
#include "sync_internal.h"

#include "cJSON.h"
#include "db.h"
#include "partido.h"
#include "utils.h"

#include <ctype.h>
#include <math.h>
#include <stdckdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PB_PAGINA 200
#define SQL_TAM 8192

#define SQL_UUID                                                          \
    "lower(hex(randomblob(4)) || '-' || hex(randomblob(2)) || '-4' ||"    \
    " substr(hex(randomblob(2)), 2) || '-' ||"                            \
    " substr('89ab', abs(random()) % 4 + 1, 1) ||"                        \
    " substr(hex(randomblob(2)), 2) || '-' || hex(randomblob(6)))"
#define SQL_AHORA "strftime('%Y-%m-%dT%H:%M:%fZ','now')"
#define SQL_LIBRE                                                         \
    "COALESCE((SELECT valor FROM sync_config WHERE clave = 'aplicando'),"  \
    " '0') <> '1'"
#define SQL_MARCA                                                         \
    "[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:"   \
    "[0-9][0-9].[0-9][0-9][0-9]Z"

/* ------------------------------------------------------------------ Campos */

typedef enum
{
    C_TEXTO,       /* string <-> TEXT (defecto "") */
    C_FECHA_HORA,  /* "YYYY-MM-DDTHH:MM" <-> "YYYY-MM-DD HH:MM:SS" */
    C_ENTERO,      /* integer <-> INTEGER */
    C_ENTERO_NEG,  /* integer|null <-> INTEGER, -1 = sin dato */
    C_ENTERO_NULL, /* integer|null <-> INTEGER NULL */
    C_NUMERO_NULL, /* number|null <-> REAL NULL */
    C_BOOL,        /* boolean <-> 0/1 */
    C_TRI,         /* boolean|null <-> 1 si, 2 no, 0 no especificado */
    C_ENUM,        /* enum <-> codigo INTEGER */
    C_FORMATO,     /* enum <-> texto local "Futbol N" */
    C_MASCARA,     /* array<enum> <-> codigo simple o base + mascara */
    C_PESOS,       /* *_centavos <-> pesos enteros */
    C_RELACION     /* *_uuid <-> id local de la fila con ese uuid */
} TipoCampo;

typedef struct
{
    int codigo;
    const char *texto; /* NULL termina la tabla */
} EnumValor;

typedef struct
{
    const char *clave;      /* clave JSON */
    const char *columna;    /* columna SQL */
    TipoCampo tipo;
    int defecto;            /* en C_MASCARA: base del codigo multiple */
    const EnumValor *tabla; /* C_ENUM, C_FORMATO y C_MASCARA */
    const char *rel_tabla;  /* C_RELACION: tabla referida */
    const char *rel_sin;    /* C_RELACION: fila "Sin X" si la FK es NOT NULL */
    int obligatorio;
} Campo;

#define CAMPO(k, c, t, d, e) {k, c, t, d, e, NULL, NULL, 0}
#define TXT(k) CAMPO(k, k, C_TEXTO, 0, NULL)
#define ENT(k, d) CAMPO(k, k, C_ENTERO, d, NULL)
#define NEG(k) CAMPO(k, k, C_ENTERO_NEG, -1, NULL)
#define NUM(k) CAMPO(k, k, C_NUMERO_NULL, 0, NULL)
#define BOOLEANO(k, d) CAMPO(k, k, C_BOOL, d, NULL)
#define TRI(k) CAMPO(k, k, C_TRI, 0, NULL)
#define ENUMERADO(k, c, e, d) CAMPO(k, c, C_ENUM, d, e)
#define REL(k, c, t, sin) {k, c, C_RELACION, 0, NULL, t, sin, 0}
#define OBLIGATORIO(k, t) {k, k, t, 0, NULL, NULL, NULL, 1}

static const EnumValor E_RESULTADO[] = {{1, "victoria"}, {2, "empate"}, {3, "derrota"}, {0, NULL}};
static const EnumValor E_TIPO_PARTIDO[] = {{1, "amistoso"}, {2, "torneo"},
    {3, "entrenamiento"}, {0, NULL}
};
static const EnumValor E_TARJETA[] = {{1, "ninguna"}, {2, "amarilla"}, {3, "roja"}, {0, NULL}};
static const EnumValor E_ESTADO_CANCHA[] = {{1, "excelente"}, {2, "buena"}, {3, "regular"},
    {4, "mala"}, {5, "pesima"}, {0, NULL}
};
static const EnumValor E_CLIMA[] =
{
    {1, "despejado"}, {2, "nublado"}, {3, "lluvia"}, {4, "ventoso"},
    {5, "mucho_calor"}, {6, "mucho_frio"}, {7, "frio"}, {8, "calor"},
    {9, "llovizna_leve"}, {10, "lluvia_moderada"}, {11, "lluvia_fuerte"},
    {12, "cancha_inundada"}, {0, NULL}
};
static const EnumValor E_DIA[] = {{1, "madrugada"}, {2, "manana"}, {3, "mediodia"},
    {4, "tarde"}, {5, "atardecer"}, {6, "noche"}, {0, NULL}
};
static const EnumValor E_FORMATO[] = {{5, "futbol_5"}, {7, "futbol_7"}, {8, "futbol_8"},
    {11, "futbol_11"}, {0, NULL}
};
/* Los alias van despues del canonico: al serializar gana el primero. */
static const EnumValor E_TECHADA[] = {{1, "si"}, {0, "no"}, {2, "no_se"}, {2, "parcial"},
    {0, NULL}
};
/* En las mascaras el bit de cada valor es la posicion de su primera aparicion. */
static const EnumValor E_TIPO_CANCHA[] = {{5, "futbol_5"}, {7, "futbol_7"}, {8, "futbol_8"},
    {11, "futbol_11"}, {99, "otro"}, {0, NULL}
};
static const EnumValor E_SUPERFICIE[] = {{1, "natural"}, {2, "sintetico"}, {3, "cemento"},
    {4, "otra"}, {4, "tierra"}, {0, NULL}
};

static const Campo CAMPOS_CANCHA[] =
{
    OBLIGATORIO("nombre", C_TEXTO),
    TXT("telefono"), TXT("direccion"), TXT("localidad"),
    NUM("latitud"), NUM("longitud"),
    CAMPO("tipo_cancha", "tipo_cancha_codigo", C_MASCARA, 1000, E_TIPO_CANCHA),
    CAMPO("superficie", "superficie_codigo", C_MASCARA, 2000, E_SUPERFICIE),
    ENUMERADO("techada_estado", "techada_estado_codigo", E_TECHADA, 2),
    BOOLEANO("tiene_iluminacion", 0),
    NEG("horario_apertura_min"), NEG("horario_cierre_min"),
    ENT("precio_hora_dia_centavos", 0), ENT("precio_hora_noche_centavos", 0),
    BOOLEANO("tiene_vestuarios", 0), BOOLEANO("tiene_duchas", 0),
    BOOLEANO("tiene_buffet", 0), BOOLEANO("tiene_estacionamiento", 0),
    ENT("cantidad_canchas", 1), BOOLEANO("tiene_grabacion", 0),
    TRI("tiene_marcador"),
    TXT("estado"), TXT("descripcion"), TXT("contacto_alt"),
    BOOLEANO("activa", 1),
};

static const Campo CAMPOS_CAMISETA[] =
{
    OBLIGATORIO("nombre", C_TEXTO),
    TXT("color_principal"), TXT("color_secundario"), TXT("marca"), TXT("modelo"),
    TXT("temporada"), TXT("estado_fisico"), TXT("fecha_compra"),
    ENT("costo_centavos", 0), TXT("observaciones"), TXT("proveedor"),
    BOOLEANO("fue_regalo", 0), TXT("regalo_de"), BOOLEANO("activa", 1),
};

static const Campo CAMPOS_BOTIN[] =
{
    OBLIGATORIO("nombre", C_TEXTO),
    TXT("marca"), TXT("modelo"), TXT("talla"), TXT("superficie"),
    TXT("estado_fisico"), TXT("fecha_compra"), ENT("costo_centavos", 0),
    BOOLEANO("activa", 1),
};

static const Campo CAMPOS_PARTIDO[] =
{
    OBLIGATORIO("fecha_hora", C_FECHA_HORA),
    OBLIGATORIO("goles", C_ENTERO),
    OBLIGATORIO("asistencias", C_ENTERO),
    REL("cancha_uuid", "cancha_id", "cancha", "Sin cancha"),
    REL("camiseta_uuid", "camiseta_id", "camiseta", "Sin camiseta"),
    REL("botin_uuid", "botin_id", "botin", NULL),
    ENUMERADO("resultado", "resultado", E_RESULTADO, 0),
    NEG("goles_equipo"), NEG("goles_rival"),
    ENT("diferencia_gol", 0), ENT("goles_en_contra", 0),
    TRI("atajaste_todo_el_partido"),
    ENUMERADO("tipo_partido", "tipo_partido", E_TIPO_PARTIDO, 1),
    TXT("rival_nombre"), TXT("tipo_rival"),
    CAMPO("formato_partido", "formato_partido", C_FORMATO, 0, E_FORMATO),
    TXT("posicion_jugada"),
    ENT("minutos_jugados", 0), ENT("rendimiento_general", 0), ENT("cansancio", 0),
    ENT("estado_animo", 0), ENT("intensidad", 0), ENT("esfuerzo_percibido", 0),
    ENT("rating_tecnico", 0), ENT("rating_fisico", 0), ENT("rating_mental", 0),
    ENT("dolor_fisico", 0), ENT("arbitraje_score", 0),
    TXT("arbitraje"), TXT("condicion_cancha"),
    ENUMERADO("estado_cancha", "estado_cancha", E_ESTADO_CANCHA, 0),
    ENUMERADO("clima", "clima", E_CLIMA, 0),
    ENUMERADO("dia", "dia", E_DIA, 0),
    ENUMERADO("tarjeta", "tarjeta", E_TARJETA, 1),
    CAMPO("precio_centavos", "precio", C_PESOS, 0, NULL),
    TXT("comentario_personal"), TXT("lo_mejor"), TXT("que_mejorar"),
    TXT("eventos_clave"), TXT("tags"), TXT("goles_detalle"),
    TXT("asistencias_detalle"),
    NUM("temperatura_c"), NUM("apparent_temp_c"), NUM("precip_mm"), NUM("wind_kmh"),
    CAMPO("weather_code", "weather_code", C_ENTERO_NULL, 0, NULL),
    TXT("clima_json"),
    BOOLEANO("favorito", 0),
};

typedef struct
{
    const char *tabla;           /* tabla local; tambien es la entidad en la cola */
    const char *coleccion;       /* coleccion de PocketBase */
    const Campo *campos;
    int total;
    const char *sql_referencias; /* fila con 1 si otra tabla la usa (?1 = id) */
    const char *sin_nombre;      /* fila "Sin X" local que nunca se sube */
    const char *const *sql_post; /* se ejecutan tras escribir un remoto (?1 = uuid) */
} Entidad;

#define TOTAL(c) ((int)(sizeof(c) / sizeof((c)[0])))

static const char *const POST_CAMISETA[] =
{
    "UPDATE camiseta SET creado_en = actualizado_en WHERE uuid = ?1"
    " AND (creado_en IS NULL OR TRIM(creado_en) = '');",
    NULL
};
static const char *const POST_BOTIN[] =
{
    "UPDATE botin SET creado_en = actualizado_en WHERE uuid = ?1"
    " AND (creado_en IS NULL OR TRIM(creado_en) = '');",
    NULL
};
/* mes_anio se deriva de fecha_hora y el favorito de la UI vive en partido_meta. */
static const char *const POST_PARTIDO[] =
{
    "UPDATE partido SET mes_anio = substr(fecha_hora, 1, 7) WHERE uuid = ?1;",
    "INSERT INTO partido_meta (partido_id, favorito) SELECT id, favorito FROM partido"
    " WHERE uuid = ?1 ON CONFLICT(partido_id) DO UPDATE SET favorito = excluded.favorito;",
    NULL
};

static const Entidad ENTIDADES[] =
{
    {
        "cancha", "canchas_sync", CAMPOS_CANCHA, TOTAL(CAMPOS_CANCHA),
        "SELECT 1 FROM partido WHERE cancha_id = ?1 LIMIT 1;", "Sin cancha", NULL
    },
    {
        "camiseta", "camisetas_sync", CAMPOS_CAMISETA, TOTAL(CAMPOS_CAMISETA),
        "SELECT 1 FROM partido WHERE camiseta_id = ?1"
        " UNION ALL SELECT 1 FROM lesion WHERE camiseta_id = ?1 LIMIT 1;",
        "Sin camiseta", POST_CAMISETA
    },
    {
        "botin", "botines_sync", CAMPOS_BOTIN, TOTAL(CAMPOS_BOTIN),
        "SELECT 1 FROM partido WHERE botin_id = ?1 LIMIT 1;", NULL, POST_BOTIN
    },
    {
        "partido", "partidos_sync", CAMPOS_PARTIDO, TOTAL(CAMPOS_PARTIDO),
        NULL, NULL, POST_PARTIDO
    },
};

#define TOTAL_ENTIDADES TOTAL(ENTIDADES)

static const Entidad *entidad_por_nombre(const char *nombre)
{
    for (int i = 0; nombre && i < TOTAL_ENTIDADES; i++)
    {
        if (strcmp(ENTIDADES[i].tabla, nombre) == 0)
        {
            return &ENTIDADES[i];
        }
    }
    return NULL;
}

/* ------------------------------------------------------------- Utilidades */

static int ejecutar(const char *sql)
{
    return sync_sql_ejecutar(sql, "SYNC");
}

static void aplicando(int activo)
{
    sync_config_set("aplicando", activo ? "1" : "0");
}

/* Ejecuta @p sql con @p n parametros de texto (NULL = NULL de SQL). Con
 * @p fila devuelve 1 solo si hubo al menos una fila; sin ella, 1 si termino. */
static int sql_param(const char *sql, int n, const char *const *valores, int fila)
{
    sqlite3_stmt *stmt = NULL;
    if (!db || sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        app_log_event("SYNC", sqlite3_errmsg(db));
        return 0;
    }
    for (int i = 0; i < n; i++)
    {
        if (valores[i])
        {
            sqlite3_bind_text(stmt, i + 1, valores[i], -1, SQLITE_TRANSIENT);
        }
    }
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return fila ? rc == SQLITE_ROW : (rc == SQLITE_DONE || rc == SQLITE_ROW);
}

static int cumple_patron(const char *s, const char *patron)
{
    if (!s || strlen(s) != strlen(patron))
    {
        return 0;
    }
    for (size_t i = 0; patron[i]; i++)
    {
        if (patron[i] == '0' ? !isdigit((unsigned char)s[i]) : s[i] != patron[i])
        {
            return 0;
        }
    }
    return 1;
}

static int marca_valida(const char *s)
{
    return cumple_patron(s, "0000-00-00T00:00:00.000Z");
}

/* Un uuid canonico (36) y un id de PocketBase (15) entran con su NUL. */
static_assert(SYNC_UUID_SIZE > 36);

/* uuid e id de PB viajan en la URL: solo alfanumericos y guiones. */
static int id_valido(const char *s)
{
    if (!s || !*s || strlen(s) >= SYNC_UUID_SIZE)
    {
        return 0;
    }
    for (const char *p = s; *p; p++)
    {
        if (!isalnum((unsigned char)*p) && *p != '-')
        {
            return 0;
        }
    }
    return 1;
}

/* Codifica lo que no es "unreserved" (RFC 3986) como %XX. */
static void url_codificar(const char *texto, char *salida, size_t tam)
{
    size_t j = 0;
    const unsigned char *p = (const unsigned char *)texto;
    while (*p && j + 4 < tam)
    {
        if (isalnum(*p) || *p == '-' || *p == '_' || *p == '.' || *p == '~')
        {
            salida[j++] = (char)*p;
        }
        else
        {
            snprintf(salida + j, tam - j, "%%%02X", *p);
            j += 3;
        }
        p++;
    }
    salida[j] = '\0';
}

/* Copia @p plantilla reemplazando {T} por @p tabla y {UUID}, {AHORA},
 * {LIBRE}, {MARCA} y {MISMO_ID} por sus fragmentos SQL. Devuelve malloc. */
static char *expandir(const char *plantilla, const char *tabla)
{
    const char *claves[] = {"{T}", "{UUID}", "{AHORA}", "{LIBRE}", "{MARCA}", "{MISMO_ID}"};
    const char *valores[] =
    {
        tabla, SQL_UUID, SQL_AHORA, SQL_LIBRE, SQL_MARCA,
        /* Renumerar los ids de partido por fecha no es un cambio de datos. */
        strcmp(tabla, "partido") == 0 ? " AND new.id = old.id" : ""
    };
    size_t llaves = 0;
    for (const char *p = plantilla; *p; p++)
    {
        llaves += *p == '{';
    }
    size_t tam = strlen(plantilla) + llaves * sizeof(SQL_UUID) + 1;
    char *salida = malloc(tam);
    if (!salida)
    {
        return NULL;
    }
    size_t j = 0;
    for (const char *p = plantilla; *p;)
    {
        size_t k = 0;
        while (k < 6 && strncmp(p, claves[k], strlen(claves[k])) != 0)
        {
            k++;
        }
        if (k < 6)
        {
            size_t largo = strlen(valores[k]);
            memcpy(salida + j, valores[k], largo);
            j += largo;
            p += strlen(claves[k]);
        }
        else
        {
            salida[j++] = *p++;
        }
    }
    salida[j] = '\0';
    return salida;
}

static int ejecutar_plantilla(const char *plantilla, const char *tabla)
{
    char *sql = expandir(plantilla, tabla);
    int ok = sql && ejecutar(sql);
    free(sql);
    return ok;
}

/* ---------------------------------------------------------------- Migracion */

static const char *const TABLAS[] = {"cancha", "camiseta", "botin", "partido"};

static const char PLANTILLA_SIN_TRIGGERS[] =
    "DROP TRIGGER IF EXISTS trg_{T}_sync_insert;"
    "DROP TRIGGER IF EXISTS trg_{T}_sync_update;"
    "DROP TRIGGER IF EXISTS trg_{T}_sync_delete;";

/* uuid unico (backfill y duplicados) y actualizado_en en UTC con ms y Z: los
 * valores viejos sin zona son hora local y se pasan con 'utc'. */
static const char PLANTILLA_NORMALIZAR[] =
    "UPDATE {T} SET uuid = {UUID} WHERE uuid IS NULL OR TRIM(uuid) = '';"
    "UPDATE {T} SET uuid = {UUID} WHERE id NOT IN (SELECT MIN(id) FROM {T} GROUP BY uuid);"
    "UPDATE {T} SET actualizado_en = CASE WHEN actualizado_en LIKE '%Z'"
    " THEN strftime('%Y-%m-%dT%H:%M:%fZ', actualizado_en)"
    " ELSE strftime('%Y-%m-%dT%H:%M:%fZ', actualizado_en, 'utc') END"
    " WHERE actualizado_en IS NOT NULL AND actualizado_en NOT GLOB '{MARCA}';"
    "UPDATE {T} SET actualizado_en = {AHORA}"
    " WHERE actualizado_en IS NULL OR actualizado_en NOT GLOB '{MARCA}';"
    "CREATE UNIQUE INDEX IF NOT EXISTS idx_{T}_uuid_v2 ON {T}(uuid);";

/* Los cambios locales (no los que aplica la sincronizacion) actualizan
 * actualizado_en y quedan en sync_dirty; un borrado deja la lapida local. */
static const char PLANTILLA_TRIGGERS[] =
    "CREATE TRIGGER trg_{T}_sync_insert AFTER INSERT ON {T} WHEN {LIBRE} BEGIN"
    " UPDATE {T} SET uuid = CASE WHEN uuid IS NULL OR TRIM(uuid) = '' THEN {UUID}"
    "  ELSE uuid END, actualizado_en = {AHORA} WHERE id = new.id;"
    " INSERT INTO sync_dirty (entidad, uuid, operacion, estado, creado_en)"
    "  SELECT '{T}', t.uuid, 'upsert', 'pendiente', {AHORA} FROM {T} t"
    "  WHERE t.id = new.id AND NOT EXISTS (SELECT 1 FROM sync_dirty d"
    "  WHERE d.entidad = '{T}' AND d.uuid = t.uuid AND d.estado = 'pendiente');"
    " END;"
    "CREATE TRIGGER trg_{T}_sync_update AFTER UPDATE ON {T} WHEN {LIBRE}{MISMO_ID} BEGIN"
    " UPDATE {T} SET actualizado_en = {AHORA} WHERE id = new.id;"
    " INSERT INTO sync_dirty (entidad, uuid, operacion, estado, creado_en)"
    "  SELECT '{T}', new.uuid, 'upsert', 'pendiente', {AHORA}"
    "  WHERE new.uuid IS NOT NULL AND TRIM(new.uuid) <> '' AND NOT EXISTS"
    "  (SELECT 1 FROM sync_dirty d WHERE d.entidad = '{T}' AND d.uuid = new.uuid"
    "  AND d.estado = 'pendiente');"
    " END;"
    "CREATE TRIGGER trg_{T}_sync_delete AFTER DELETE ON {T} WHEN {LIBRE}"
    " AND old.uuid IS NOT NULL AND TRIM(old.uuid) <> '' BEGIN"
    " INSERT INTO sync_tombstones (entidad, uuid, creado_en, sync_base, remoto_id)"
    "  VALUES ('{T}', old.uuid, {AHORA}, old.sync_base, old.remoto_id)"
    "  ON CONFLICT(entidad, uuid) DO UPDATE SET creado_en = excluded.creado_en,"
    "  sync_base = excluded.sync_base, remoto_id = excluded.remoto_id;"
    " INSERT INTO sync_dirty (entidad, uuid, operacion, estado, creado_en)"
    "  SELECT '{T}', old.uuid, 'eliminar', 'pendiente', {AHORA} WHERE NOT EXISTS"
    "  (SELECT 1 FROM sync_dirty d WHERE d.entidad = '{T}' AND d.uuid = old.uuid"
    "  AND d.operacion = 'eliminar' AND d.estado = 'pendiente');"
    " END;";

/* partido_meta es la fuente del favorito en la UI; partido.favorito es la
 * copia que viaja. Marcar un favorito actualiza el partido (y lo encola). */
static const char SQL_META[] =
    "CREATE TABLE IF NOT EXISTS partido_meta (partido_id INTEGER PRIMARY KEY,"
    " favorito INTEGER DEFAULT 0);"
    "DROP TRIGGER IF EXISTS trg_partido_meta_sync_insert;"
    "DROP TRIGGER IF EXISTS trg_partido_meta_sync_update;"
    "CREATE TRIGGER trg_partido_meta_sync_insert AFTER INSERT ON partido_meta BEGIN"
    " UPDATE partido SET favorito = new.favorito WHERE id = new.partido_id"
    " AND favorito IS NOT new.favorito; END;"
    "CREATE TRIGGER trg_partido_meta_sync_update AFTER UPDATE OF favorito ON partido_meta"
    " BEGIN UPDATE partido SET favorito = new.favorito WHERE id = new.partido_id"
    " AND favorito IS NOT new.favorito; END;";

/* Lapidas de v1 (sin ms) y lapidas sin pendiente: se normalizan y se encolan. */
static const char PLANTILLA_LAPIDAS[] =
    "UPDATE sync_tombstones SET creado_en = CASE WHEN creado_en LIKE '%Z'"
    " THEN strftime('%Y-%m-%dT%H:%M:%fZ', creado_en)"
    " ELSE strftime('%Y-%m-%dT%H:%M:%fZ', creado_en, 'utc') END"
    " WHERE creado_en NOT GLOB '{MARCA}';"
    "UPDATE sync_tombstones SET creado_en = {AHORA}"
    " WHERE creado_en IS NULL OR creado_en NOT GLOB '{MARCA}';"
    "INSERT INTO sync_dirty (entidad, uuid, operacion, estado, creado_en)"
    " SELECT t.entidad, t.uuid, 'eliminar', 'pendiente', t.creado_en"
    " FROM sync_tombstones t WHERE NOT EXISTS (SELECT 1 FROM sync_dirty d"
    " WHERE d.entidad = t.entidad AND d.uuid = t.uuid);"
    "DROP INDEX IF EXISTS idx_partido_uuid;"
    "DROP INDEX IF EXISTS idx_camiseta_uuid;"
    "DROP INDEX IF EXISTS idx_botin_uuid;";

static int agregar_columnas(void)
{
    static const char *const comunes[][2] =
    {
        {"uuid", "TEXT"}, {"actualizado_en", "TEXT"}, {"sync_base", "TEXT"},
        {"sync_payload", "TEXT"}, {"remoto_id", "TEXT"}
    };
    static const char *const extra[][3] =
    {
        {"camiseta", "creado_en", "TEXT"},
        {"botin", "creado_en", "TEXT"},
        {"botin", "marca", "TEXT DEFAULT ''"},
        {"botin", "modelo", "TEXT DEFAULT ''"},
        {"botin", "talla", "TEXT DEFAULT ''"},
        {"botin", "superficie", "TEXT DEFAULT ''"},
        {"botin", "estado_fisico", "TEXT DEFAULT ''"},
        {"botin", "fecha_compra", "TEXT DEFAULT ''"},
        {"botin", "costo_centavos", "INTEGER DEFAULT 0"},
        {"botin", "imagen_ruta", "TEXT DEFAULT ''"},
        {"botin", "predeterminado", "INTEGER DEFAULT 0"},
    };
    for (int t = 0; t < TOTAL(TABLAS); t++)
    {
        for (int c = 0; c < TOTAL(comunes); c++)
        {
            if (!sync_agregar_columna(TABLAS[t], comunes[c][0], comunes[c][1]))
            {
                return 0;
            }
        }
    }
    for (int i = 0; i < TOTAL(extra); i++)
    {
        if (!sync_agregar_columna(extra[i][0], extra[i][1], extra[i][2]))
        {
            return 0;
        }
    }
    return 1;
}

/* Agrega partido.favorito y lo llena una sola vez desde partido_meta. */
static int migrar_favorito(void)
{
    int nuevo = !sync_columna_existe(db, "partido", "favorito");
    if (!sync_agregar_columna("partido", "favorito", "INTEGER DEFAULT 0") ||
            !ejecutar("CREATE TABLE IF NOT EXISTS partido_meta (partido_id INTEGER"
                      " PRIMARY KEY, favorito INTEGER DEFAULT 0);"))
    {
        return 0;
    }
    return !nuevo ||
           ejecutar("UPDATE partido SET favorito = COALESCE((SELECT m.favorito"
                    " FROM partido_meta m WHERE m.partido_id = partido.id), 0);");
}

int sync_entidades_init_db(void)
{
    if (!db)
    {
        return 0;
    }
    /* Una base sin sync_base viene de v1 (o es nueva): se sube completa una vez. */
    int primera = !sync_columna_existe(db, "partido", "sync_base");
    int ok = 1;
    /* Sin triggers mientras se migra: normalizar no es un cambio local. */
    for (int t = 0; t < TOTAL(TABLAS); t++)
    {
        ok = ok && ejecutar_plantilla(PLANTILLA_SIN_TRIGGERS, TABLAS[t]);
    }
    ok = ok && agregar_columnas() && migrar_favorito();
    for (int t = 0; t < TOTAL(TABLAS); t++)
    {
        ok = ok && ejecutar_plantilla(PLANTILLA_NORMALIZAR, TABLAS[t]);
    }
    ok = ok && ejecutar_plantilla(PLANTILLA_LAPIDAS, "");
    for (int t = 0; t < TOTAL(TABLAS); t++)
    {
        ok = ok && ejecutar_plantilla(PLANTILLA_TRIGGERS, TABLAS[t]);
    }
    ok = ok && ejecutar(SQL_META);
    if (ok && primera)
    {
        ok = sync_queue_enqueue_all();
    }
    aplicando(0);
    return ok;
}

int sync_queue_enqueue_all(void)
{
    static const char plantilla[] =
        "INSERT INTO sync_dirty (entidad, uuid, operacion, estado, creado_en)"
        " SELECT '{T}', t.uuid, 'upsert', 'pendiente', {AHORA} FROM {T} t"
        " WHERE t.uuid IS NOT NULL AND TRIM(t.uuid) <> '' AND NOT EXISTS"
        " (SELECT 1 FROM sync_dirty d WHERE d.entidad = '{T}' AND d.uuid = t.uuid"
        " AND d.estado = 'pendiente');";
    int ok = db != NULL;
    for (int t = 0; t < TOTAL(TABLAS); t++)
    {
        ok = ok && ejecutar_plantilla(plantilla, TABLAS[t]);
    }
    return ok;
}

/* ------------------------------------------------------------------- Valores */

/** Valor de una columna local: NULL, entero, real o texto (malloc). */
typedef struct
{
    int tipo;
    long long i;
    double d;
    char *s;
} Valor;

static Valor v_null(void)
{
    Valor v = {SQLITE_NULL, 0, 0.0, NULL};
    return v;
}

static Valor v_int(long long i)
{
    Valor v = {SQLITE_INTEGER, i, 0.0, NULL};
    return v;
}

static Valor v_real(double d)
{
    Valor v = {SQLITE_FLOAT, 0, d, NULL};
    return v;
}

static Valor v_texto(const char *s)
{
    Valor v = {SQLITE_TEXT, 0, 0.0, strdup(s ? s : "")};
    return v;
}

static const char *v_cadena(const Valor *v)
{
    return v->s ? v->s : "";
}

static int v_igual(const Valor *a, const Valor *b)
{
    if (a->tipo != b->tipo)
    {
        return 0;
    }
    switch (a->tipo)
    {
    case SQLITE_INTEGER:
        return a->i == b->i;
    case SQLITE_FLOAT:
        return fabs(a->d - b->d) < 1e-9;
    case SQLITE_TEXT:
        return strcmp(v_cadena(a), v_cadena(b)) == 0;
    default:
        return 1;
    }
}

static void v_bind(sqlite3_stmt *stmt, int indice, const Valor *v)
{
    switch (v->tipo)
    {
    case SQLITE_INTEGER:
        sqlite3_bind_int64(stmt, indice, v->i);
        break;
    case SQLITE_FLOAT:
        sqlite3_bind_double(stmt, indice, v->d);
        break;
    case SQLITE_TEXT:
        sqlite3_bind_text(stmt, indice, v_cadena(v), -1, SQLITE_TRANSIENT);
        break;
    default:
        sqlite3_bind_null(stmt, indice);
        break;
    }
}

static const char *enum_texto(const EnumValor *t, int codigo)
{
    for (; t && t->texto; t++)
    {
        if (t->codigo == codigo)
        {
            return t->texto;
        }
    }
    return NULL;
}

static int enum_codigo(const EnumValor *t, const char *texto, int defecto)
{
    for (; t && t->texto && texto; t++)
    {
        if (strcmp(t->texto, texto) == 0)
        {
            return t->codigo;
        }
    }
    return defecto;
}

static int mascara_bit(const EnumValor *t, int codigo)
{
    for (int i = 0; t[i].texto; i++)
    {
        if (t[i].codigo == codigo)
        {
            return i;
        }
    }
    return -1;
}

/* Un valor da su codigo simple; varios, base + mascara; ninguno, 0. */
static long long mascara_parsear(const Campo *c, const cJSON *item)
{
    int mascara = 0;
    int cantidad = 0;
    int ultimo = 0;
    const cJSON *lista = cJSON_IsArray(item) ? item : NULL;
    const cJSON *elem = NULL;
    cJSON_ArrayForEach(elem, lista)
    {
        int codigo = cJSON_IsString(elem) ? enum_codigo(c->tabla, elem->valuestring, -1) : -1;
        int bit = codigo >= 0 ? mascara_bit(c->tabla, codigo) : -1;
        if (bit >= 0 && !(mascara & (1 << bit)))
        {
            mascara |= 1 << bit;
            cantidad++;
            ultimo = codigo;
        }
    }
    if (cantidad <= 1)
    {
        return cantidad ? ultimo : 0;
    }
    return c->defecto + mascara;
}

static cJSON *mascara_serializar(const Campo *c, long long codigo)
{
    int mascara = 0;
    if (codigo >= c->defecto)
    {
        mascara = (int)(codigo - c->defecto);
    }
    else if (mascara_bit(c->tabla, (int)codigo) >= 0)
    {
        mascara = 1 << mascara_bit(c->tabla, (int)codigo);
    }
    cJSON *arr = cJSON_CreateArray();
    for (int i = 0; arr && c->tabla[i].texto; i++)
    {
        if (mascara_bit(c->tabla, c->tabla[i].codigo) == i && (mascara & (1 << i)))
        {
            cJSON_AddItemToArray(arr, cJSON_CreateString(c->tabla[i].texto));
        }
    }
    return arr;
}

/* Id de la fila "Sin X" (0 si no existe y no se pide crearla). */
static long long rel_sin_id(const Campo *c, int crear)
{
    char sql[160];
    sqlite3_stmt *stmt = NULL;
    long long id = 0;
    snprintf(sql, sizeof(sql), "SELECT id FROM %s WHERE nombre = ?1 ORDER BY id LIMIT 1;",
             c->rel_tabla);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_text(stmt, 1, c->rel_sin, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            id = sqlite3_column_int64(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }
    if (id == 0 && crear)
    {
        snprintf(sql, sizeof(sql), "INSERT INTO %s (nombre) VALUES (?1);", c->rel_tabla);
        if (sql_param(sql, 1, (const char *[])
    {
        c->rel_sin
    }, 0))
        {
            id = sqlite3_last_insert_rowid(db);
        }
    }
    return id;
}

/* Regla 10: solo por uuid. Sin uuid conocido queda "Sin X" (o NULL). */
static Valor rel_parsear(const Campo *c, const cJSON *item, int crear)
{
    if (cJSON_IsString(item))
    {
        char sql[128];
        sqlite3_stmt *stmt = NULL;
        long long id = 0;
        snprintf(sql, sizeof(sql), "SELECT id FROM %s WHERE uuid = ?1;", c->rel_tabla);
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK)
        {
            sqlite3_bind_text(stmt, 1, item->valuestring, -1, SQLITE_TRANSIENT);
            if (sqlite3_step(stmt) == SQLITE_ROW)
            {
                id = sqlite3_column_int64(stmt, 0);
            }
            sqlite3_finalize(stmt);
        }
        if (id > 0)
        {
            return v_int(id);
        }
    }
    return c->rel_sin ? v_int(rel_sin_id(c, crear)) : v_null();
}

static cJSON *rel_serializar(const Campo *c, const Valor *v)
{
    char sql[192];
    sqlite3_stmt *stmt = NULL;
    cJSON *salida = NULL;
    if (v->tipo != SQLITE_INTEGER)
    {
        return cJSON_CreateNull();
    }
    snprintf(sql, sizeof(sql),
             "SELECT uuid FROM %s WHERE id = ?1 AND nombre IS NOT ?2"
             " AND uuid IS NOT NULL AND TRIM(uuid) <> '';",
             c->rel_tabla);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK)
    {
        sqlite3_bind_int64(stmt, 1, v->i);
        if (c->rel_sin)
        {
            sqlite3_bind_text(stmt, 2, c->rel_sin, -1, SQLITE_STATIC);
        }
        if (sqlite3_step(stmt) == SQLITE_ROW)
        {
            salida = cJSON_CreateString((const char *)sqlite3_column_text(stmt, 0));
        }
        sqlite3_finalize(stmt);
    }
    return salida ? salida : cJSON_CreateNull();
}

static int fecha_hora_valida(const char *s)
{
    return cumple_patron(s, "0000-00-00T00:00");
}

static Valor parsear_fecha_hora(const char *texto)
{
    char local[32] = "";
    if (texto && fecha_hora_valida(texto))
    {
        snprintf(local, sizeof(local), "%.10s %.5s:00", texto, texto + 11);
    }
    return v_texto(local);
}

static Valor parsear_formato(const Campo *c, const char *texto)
{
    char local[32] = "";
    int n = texto ? enum_codigo(c->tabla, texto, 0) : 0;
    if (n)
    {
        snprintf(local, sizeof(local), "Futbol %d", n);
    }
    return v_texto(local);
}

static Valor parsear_tri(const cJSON *item)
{
    if (cJSON_IsTrue(item))
    {
        return v_int(1);
    }
    return v_int(cJSON_IsFalse(item) ? 2 : 0);
}

static Valor parsear_numero(const Campo *c, const cJSON *item)
{
    int numero = cJSON_IsNumber(item);
    long long entero = numero ? (long long)item->valuedouble : 0;
    switch (c->tipo)
    {
    case C_ENTERO_NEG:
        return v_int(numero && entero >= 0 ? entero : -1);
    case C_ENTERO_NULL:
        return numero ? v_int(entero) : v_null();
    case C_NUMERO_NULL:
        return numero ? v_real(item->valuedouble) : v_null();
    case C_PESOS:
        return v_int(entero / 100);
    default:
        return v_int(numero ? entero : c->defecto);
    }
}

static Valor parsear_bool(const Campo *c, const cJSON *item)
{
    return v_int(cJSON_IsBool(item) ? cJSON_IsTrue(item) : c->defecto);
}

static Valor parsear_enum(const Campo *c, const char *texto)
{
    return v_int(texto ? enum_codigo(c->tabla, texto, c->defecto) : c->defecto);
}

/** Valor de la clave en el payload, en la representacion local. */
static Valor parsear(const Campo *c, const cJSON *item, int crear)
{
    const char *texto = cJSON_IsString(item) ? item->valuestring : NULL;
    switch (c->tipo)
    {
    case C_TEXTO:
        return v_texto(texto);
    case C_FECHA_HORA:
        return parsear_fecha_hora(texto);
    case C_FORMATO:
        return parsear_formato(c, texto);
    case C_ENTERO:
    case C_ENTERO_NEG:
    case C_ENTERO_NULL:
    case C_NUMERO_NULL:
    case C_PESOS:
        return parsear_numero(c, item);
    case C_BOOL:
        return parsear_bool(c, item);
    case C_TRI:
        return parsear_tri(item);
    case C_ENUM:
        return parsear_enum(c, texto);
    case C_MASCARA:
        return v_int(mascara_parsear(c, item));
    case C_RELACION:
        return rel_parsear(c, item, crear);
    }
    return v_null();
}

static Valor valor_si_es_nulo(const Campo *c)
{
    switch (c->tipo)
    {
    case C_TEXTO:
    case C_FORMATO:
    case C_FECHA_HORA:
        return v_texto(NULL);
    case C_ENTERO_NEG:
        return v_int(-1);
    case C_BOOL:
    case C_ENTERO:
    case C_ENUM:
        return v_int(c->defecto);
    case C_TRI:
    case C_MASCARA:
    case C_PESOS:
        return v_int(0);
    case C_NUMERO_NULL:
    case C_ENTERO_NULL:
    case C_RELACION:
        break;
    }
    return v_null();
}

/* C guarda "YYYY-MM-DD HH:MM" o con segundos; viajan sin segundos. */
static Valor leer_fecha_local(const char *s)
{
    char fecha[32];
    if (!s || strlen(s) < 16)
    {
        return v_texto(s);
    }
    snprintf(fecha, sizeof(fecha), "%.10s %.5s:00", s, s + 11);
    return v_texto(fecha);
}

static Valor leer_neg_local(long long i)
{
    return v_int(i < 0 ? -1 : i);
}

static Valor leer_tri_local(long long i)
{
    return v_int(i == 1 || i == 2 ? i : 0);
}

/** Columna local normalizada como la deja parsear(), para poder compararlas. */
static Valor leer_local(const Campo *c, sqlite3_stmt *stmt, int col)
{
    if (sqlite3_column_type(stmt, col) == SQLITE_NULL)
    {
        return valor_si_es_nulo(c);
    }
    long long i = sqlite3_column_int64(stmt, col);
    switch (c->tipo)
    {
    case C_TEXTO:
    case C_FORMATO:
        return v_texto((const char *)sqlite3_column_text(stmt, col));
    case C_FECHA_HORA:
        return leer_fecha_local((const char *)sqlite3_column_text(stmt, col));
    case C_NUMERO_NULL:
        return v_real(sqlite3_column_double(stmt, col));
    case C_ENTERO_NEG:
        return leer_neg_local(i);
    case C_TRI:
        return leer_tri_local(i);
    case C_BOOL:
        return v_int(i != 0);
    case C_ENTERO_NULL:
    case C_RELACION:
    case C_ENTERO:
    case C_ENUM:
    case C_MASCARA:
    case C_PESOS:
        return v_int(i);
    }
    return v_null();
}

static cJSON *numero_o_nulo(int es_nulo, double numero)
{
    return es_nulo ? cJSON_CreateNull() : cJSON_CreateNumber(numero);
}

static cJSON *serializar_fecha(const char *fecha)
{
    char iso[32];
    snprintf(iso, sizeof(iso), "%.16s", fecha);
    if (strlen(iso) > 10)
    {
        iso[10] = 'T';
    }
    return cJSON_CreateString(iso);
}

static cJSON *serializar_formato(const Campo *c, const char *formato)
{
    char local[32];
    for (const EnumValor *t = c->tabla; t->texto; t++)
    {
        snprintf(local, sizeof(local), "Futbol %d", t->codigo);
        if (strcmp(local, formato) == 0)
        {
            return cJSON_CreateString(t->texto);
        }
    }
    return cJSON_CreateNull();
}

static cJSON *serializar_enum(const Campo *c, int codigo)
{
    const char *t = enum_texto(c->tabla, codigo);
    t = t ? t : enum_texto(c->tabla, c->defecto);
    return t ? cJSON_CreateString(t) : cJSON_CreateNull();
}

/** Valor local en su forma canonica del contrato. */
static cJSON *serializar_valor(const Campo *c, const Valor *v)
{
    switch (c->tipo)
    {
    case C_TEXTO:
        return cJSON_CreateString(v_cadena(v));
    case C_FECHA_HORA:
        return serializar_fecha(v_cadena(v));
    case C_FORMATO:
        return serializar_formato(c, v_cadena(v));
    case C_ENTERO:
        return cJSON_CreateNumber((double)v->i);
    case C_ENTERO_NEG:
        return numero_o_nulo(v->i < 0, (double)v->i);
    case C_ENTERO_NULL:
        return numero_o_nulo(v->tipo == SQLITE_NULL, (double)v->i);
    case C_NUMERO_NULL:
        return numero_o_nulo(v->tipo == SQLITE_NULL, v->d);
    case C_BOOL:
        return cJSON_CreateBool(v->i != 0);
    case C_TRI:
        return v->i == 0 ? cJSON_CreateNull() : cJSON_CreateBool(v->i == 1);
    case C_ENUM:
        return serializar_enum(c, (int)v->i);
    case C_MASCARA:
        return mascara_serializar(c, v->i);
    case C_PESOS:
        return cJSON_CreateNumber((double)v->i * 100.0);
    case C_RELACION:
        return rel_serializar(c, v);
    }
    return cJSON_CreateNull();
}

/* "c1, c2, ..." o, con sufijo "=?", "c1=?, c2=?, ...". */
static int lista_columnas(const Entidad *e, const char *sufijo, char *sql, size_t tam)
{
    size_t usado = 0;
    sql[0] = '\0';
    for (int i = 0; i < e->total; i++)
    {
        int n = snprintf(sql + usado, tam - usado, "%s%s%s", i ? ", " : "",
                         e->campos[i].columna, sufijo);
        if (n < 0 || (size_t)n >= tam - usado)
        {
            return 0;
        }
        usado += (size_t)n;
    }
    return 1;
}

/**
 * Payload v2 de la fila local (regla 5). Con @p con_preservado parte de
 * sync_payload y reescribe una clave conocida solo si el valor local difiere
 * del que da parsear el valor preservado (regla de no degradar).
 */
static cJSON *serializar_local(const Entidad *e, const char *uuid, int con_preservado)
{
    char columnas[SQL_TAM / 2];
    char sql[SQL_TAM];
    sqlite3_stmt *stmt = NULL;
    if (!lista_columnas(e, "", columnas, sizeof(columnas)))
    {
        return NULL;
    }
    snprintf(sql, sizeof(sql), "SELECT %s, sync_payload FROM %s WHERE uuid = ?1;", columnas,
             e->tabla);
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return NULL;
    }
    sqlite3_bind_text(stmt, 1, uuid, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_ROW)
    {
        sqlite3_finalize(stmt);
        return NULL;
    }
    const char *texto = (const char *)sqlite3_column_text(stmt, e->total);
    cJSON *preservado = con_preservado && texto ? cJSON_Parse(texto) : NULL;
    if (!preservado || !cJSON_IsObject(preservado) || !preservado->child)
    {
        /* {} (lapida o fila desactivada) cuenta como nacida localmente. */
        cJSON_Delete(preservado);
        preservado = NULL;
    }
    cJSON *salida = preservado ? cJSON_Duplicate(preservado, 1) : cJSON_CreateObject();
    for (int i = 0; salida && i < e->total; i++)
    {
        const Campo *c = &e->campos[i];
        Valor local = leer_local(c, stmt, i);
        int igual = 0;
        if (preservado)
        {
            Valor previo = parsear(c, cJSON_GetObjectItemCaseSensitive(preservado, c->clave), 0);
            igual = v_igual(&previo, &local);
            free(previo.s);
        }
        if (!igual)
        {
            cJSON_DeleteItemFromObjectCaseSensitive(salida, c->clave);
            cJSON_AddItemToObject(salida, c->clave, serializar_valor(c, &local));
        }
        free(local.s);
    }
    sqlite3_finalize(stmt);
    cJSON_Delete(preservado);
    return salida;
}

/* Falta una clave obligatoria o tiene un tipo invalido: no se aplica. */
static int payload_valido(const Entidad *e, const cJSON *payload)
{
    if (!cJSON_IsObject(payload))
    {
        return 0;
    }
    for (int i = 0; i < e->total; i++)
    {
        const Campo *c = &e->campos[i];
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(payload, c->clave);
        if (!c->obligatorio)
        {
            continue;
        }
        if ((c->tipo == C_TEXTO && !cJSON_IsString(item)) ||
                (c->tipo == C_FECHA_HORA &&
                 !(cJSON_IsString(item) && fecha_hora_valida(item->valuestring))) ||
                (c->tipo == C_ENTERO && !cJSON_IsNumber(item)))
        {
            return 0;
        }
    }
    return 1;
}

/* -------------------------------------------------------------- Fila local */

typedef struct
{
    int existe; /* 1 fila, 2 lapida local, 0 nada */
    long long id;
    char actualizado[40];
    char base[40];
    char remoto_id[SYNC_UUID_SIZE];
} Local;

static int leer_fila_local(const char *sql, const char *entidad, const char *uuid, Local *l)
{
    sqlite3_stmt *stmt = NULL;
    int hay = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, uuid, -1, SQLITE_TRANSIENT);
    if (entidad)
    {
        sqlite3_bind_text(stmt, 2, entidad, -1, SQLITE_TRANSIENT);
    }
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        hay = 1;
        l->id = sqlite3_column_int64(stmt, 0);
        sync_texto_copiar(l->actualizado, sizeof(l->actualizado),
                          (const char *)sqlite3_column_text(stmt, 1));
        sync_texto_copiar(l->base, sizeof(l->base), (const char *)sqlite3_column_text(stmt, 2));
        sync_texto_copiar(l->remoto_id, sizeof(l->remoto_id),
                          (const char *)sqlite3_column_text(stmt, 3));
    }
    sqlite3_finalize(stmt);
    return hay;
}

/* La fila con ese uuid o, si se borro localmente, su lapida. */
static int buscar_local(const Entidad *e, const char *uuid, Local *l)
{
    char sql[160];
    memset(l, 0, sizeof(*l));
    snprintf(sql, sizeof(sql),
             "SELECT id, actualizado_en, sync_base, remoto_id FROM %s WHERE uuid = ?1;",
             e->tabla);
    if (leer_fila_local(sql, NULL, uuid, l))
    {
        l->existe = 1;
    }
    else if (leer_fila_local("SELECT 0, creado_en, sync_base, remoto_id FROM sync_tombstones"
                             " WHERE uuid = ?1 AND entidad = ?2;",
                             e->tabla, uuid, l))
    {
        l->existe = 2;
    }
    return l->existe;
}

static int hay_pendiente(const Entidad *e, const char *uuid)
{
    return sql_param("SELECT 1 FROM sync_dirty WHERE entidad = ?1 AND uuid = ?2 LIMIT 1;", 2,
                     (const char *[])
    {
        e->tabla, uuid
    }, 1);
}

static void registrar_conflicto(const Entidad *e, const char *uuid, const Local *l,
                                const cJSON *remoto, SyncResultado *res)
{
    cJSON *local = cJSON_CreateObject();
    cJSON *payload = l->existe == 1 ? serializar_local(e, uuid, 1) : NULL;
    cJSON_AddStringToObject(local, "uuid", uuid);
    cJSON_AddBoolToObject(local, "deleted", l->existe != 1);
    cJSON_AddStringToObject(local, "updated_at_client", l->actualizado);
    cJSON_AddItemToObject(local, "payload", payload ? payload : cJSON_CreateObject());
    char *local_json = cJSON_PrintUnformatted(local);
    char *remoto_json = cJSON_PrintUnformatted(remoto);
    sql_param("INSERT INTO sync_conflicto (entidad, uuid, local_json, remoto_json, descripcion,"
              " creado_en) VALUES (?1, ?2, ?3, ?4,"
              " 'Cambio en este equipo y en el servidor desde la ultima sincronizacion.', "
              SQL_AHORA ") ON CONFLICT(uuid) DO UPDATE SET entidad = excluded.entidad,"
              " local_json = excluded.local_json, remoto_json = excluded.remoto_json,"
              " creado_en = excluded.creado_en;",
              4, (const char *[])
    {
        e->tabla, uuid, local_json, remoto_json
    }, 0);
    free(local_json);
    free(remoto_json);
    cJSON_Delete(local);
    sync_queue_mark_conflict(uuid);
    res->conflictos++;
}

static void ejecutar_post(const Entidad *e, const char *uuid)
{
    for (const char *const *sql = e->sql_post; sql && *sql; sql++)
    {
        sql_param(*sql, 1, (const char *[])
        {
            uuid
        }, 0);
    }
}

/* Inserta o actualiza la fila con el payload remoto; queda acordada con el
 * servidor (sync_base) y con el payload completo preservado. */
static int escribir_remoto(const Entidad *e, const cJSON *payload, const char *uuid,
                           const char *marca, const char *remoto_id, int insertar)
{
    char columnas[SQL_TAM / 2];
    char marcas[512] = "";
    char sql[SQL_TAM];
    sqlite3_stmt *stmt = NULL;
    /* Los ids de partido no se reutilizan (partido_id_secuencia). */
    int secuencia = insertar && strcmp(e->tabla, "partido") == 0;
    if (!lista_columnas(e, insertar ? "" : "=?", columnas, sizeof(columnas)))
    {
        return 0;
    }
    for (int i = 0; i < e->total + 5 + secuencia; i++)
    {
        strcat_s(marcas, sizeof(marcas), i ? ", ?" : "?");
    }
    if (insertar)
    {
        snprintf(sql, sizeof(sql),
                 "INSERT INTO %s (%s, actualizado_en, sync_base, sync_payload, remoto_id,"
                 " uuid%s) VALUES (%s);",
                 e->tabla, columnas, secuencia ? ", id" : "", marcas);
    }
    else
    {
        snprintf(sql, sizeof(sql),
                 "UPDATE %s SET %s, actualizado_en=?, sync_base=?, sync_payload=?,"
                 " remoto_id=COALESCE(?, remoto_id) WHERE uuid=?;",
                 e->tabla, columnas);
    }
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        app_log_event("SYNC", sqlite3_errmsg(db));
        return 0;
    }
    for (int i = 0; i < e->total; i++)
    {
        const Campo *c = &e->campos[i];
        Valor v = parsear(c, cJSON_GetObjectItemCaseSensitive(payload, c->clave), 1);
        v_bind(stmt, i + 1, &v);
        free(v.s);
    }
    char *json = cJSON_PrintUnformatted(payload);
    sqlite3_bind_text(stmt, e->total + 1, marca, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, e->total + 2, marca, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, e->total + 3, json ? json : "{}", -1, SQLITE_TRANSIENT);
    if (remoto_id)
    {
        sqlite3_bind_text(stmt, e->total + 4, remoto_id, -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_text(stmt, e->total + 5, uuid, -1, SQLITE_TRANSIENT);
    if (secuencia)
    {
        sqlite3_bind_int64(stmt, e->total + 6, partido_siguiente_id());
    }
    int ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
    {
        app_log_event("SYNC", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    free(json);
    if (ok)
    {
        ejecutar_post(e, uuid);
    }
    return ok;
}

/* Regla 9: borra la fila; si otra tabla la usa, la desactiva. */
static int borrar_o_desactivar(const Entidad *e, const Local *l, const char *marca,
                               const char *remoto_id)
{
    char id[32];
    char sql[256];
    if (!e->sql_referencias)
    {
        return partido_eliminar_por_id(l->id);
    }
    snprintf(id, sizeof(id), "%lld", l->id);
    if (!sql_param(e->sql_referencias, 1, (const char *[])
{
    id
}, 1))
    {
        snprintf(sql, sizeof(sql), "DELETE FROM %s WHERE id = ?1;", e->tabla);
        if (sql_param(sql, 1, (const char *[])
    {
        id
    }, 0))
        {
            return 1;
        }
    }
    snprintf(sql, sizeof(sql),
             "UPDATE %s SET activa = 0, actualizado_en = ?1, sync_base = ?1,"
             " sync_payload = '{}', remoto_id = COALESCE(?2, remoto_id) WHERE id = ?3;",
             e->tabla);
    return sql_param(sql, 3, (const char *[])
    {
        marca, remoto_id, id
    }, 0);
}

/* Eco de lo que ya hay: solo se acuerda la base. */
static void acordar_eco(const Entidad *e, const char *uuid, const char *marca,
                        const char *remoto_id)
{
    char sql[160];
    snprintf(sql, sizeof(sql),
             "UPDATE %s SET sync_base = ?1, remoto_id = COALESCE(?2, remoto_id)"
             " WHERE uuid = ?3;",
             e->tabla);
    sql_param(sql, 3, (const char *[])
    {
        marca, remoto_id, uuid
    }, 0);
}

/* Con un cambio local pendiente: 0 se ignora el remoto, 2 conflicto y 1 se sigue. */
static int revisar_pendiente(const Entidad *e, const Local *l, const cJSON *r, const char *marca,
                             SyncResultado *res)
{
    const char *uuid = sync_json_texto(r, "uuid");
    if (!hay_pendiente(e, uuid))
    {
        return 1;
    }
    if (!l->existe)
    {
        sync_queue_mark_done(uuid); /* pendiente sin fila ni lapida: no hay nada local */
        return 1;
    }
    if (strcmp(marca, l->base) == 0)
    {
        return 0; /* el servidor no cambio: el pendiente se sube despues */
    }
    registrar_conflicto(e, uuid, l, r, res);
    return 2;
}

/**
 * Aplica un registro remoto (seccion 5, aplicar_remoto). Nunca encola: el
 * llamador tiene "aplicando" en 1. Con @p forzar se aplica sin mirar el
 * pendiente ni la fecha (resolucion manual "gana el servidor").
 * Devuelve 1 aplicado, 0 ignorado, 2 conflicto y -1 invalido o error.
 */
static int aplicar_remoto(const Entidad *e, const cJSON *r, int forzar, SyncResultado *res)
{
    const char *uuid = sync_json_texto(r, "uuid");
    const char *marca = sync_json_texto(r, "updated_at_client");
    const char *remoto_id = sync_json_texto(r, "id");
    const cJSON *payload = cJSON_GetObjectItemCaseSensitive(r, "payload");
    int borrado = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(r, "deleted"));
    Local l;
    if (!id_valido(uuid) || !marca_valida(marca) || (!borrado && !payload_valido(e, payload)))
    {
        app_log_event("SYNC", "Registro remoto invalido: no se aplica.");
        res->errores++;
        return -1;
    }
    buscar_local(e, uuid, &l);
    int seguir = forzar ? 1 : revisar_pendiente(e, &l, r, marca, res);
    if (seguir != 1)
    {
        return seguir;
    }
    int ok = 1;
    if (l.existe != 1)
    {
        if (borrado)
        {
            return 0;
        }
        ok = escribir_remoto(e, payload, uuid, marca, remoto_id, 1);
    }
    else if (forzar || strcmp(marca, l.actualizado) > 0)
    {
        ok = borrado ? borrar_o_desactivar(e, &l, marca, remoto_id)
             : escribir_remoto(e, payload, uuid, marca, remoto_id, 0);
    }
    else
    {
        if (strcmp(marca, l.actualizado) == 0)
        {
            acordar_eco(e, uuid, marca, remoto_id);
        }
        return 0; /* el local es mas nuevo y sin pendiente: se ignora */
    }
    if (!ok)
    {
        res->errores++;
        return -1;
    }
    if (borrado)
    {
        res->eliminados++;
    }
    else
    {
        res->importados++;
    }
    return 1;
}

/* Regla 10: un partido sin pendiente cuya relacion apuntaba a un uuid que
 * todavia no existia se resuelve cuando llega la entidad (el uuid pedido
 * quedo en sync_payload). La SQLite del proyecto no trae JSON1: va en C. */
static void resolver_relaciones(void)
{
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db,
                           "SELECT id, cancha_id, camiseta_id, botin_id, sync_payload FROM partido p"
                           " WHERE sync_payload IS NOT NULL AND NOT EXISTS (SELECT 1 FROM"
                           " sync_dirty d WHERE d.entidad = 'partido' AND d.uuid = p.uuid);",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        cJSON *payload = cJSON_Parse((const char *)sqlite3_column_text(stmt, 4));
        for (int i = 3, col = 1; i <= 5; i++, col++)
        {
            const Campo *c = &CAMPOS_PARTIDO[i];
            const cJSON *uuid = cJSON_GetObjectItemCaseSensitive(payload, c->clave);
            Valor v = cJSON_IsString(uuid) ? rel_parsear(c, uuid, 0) : v_null();
            int sin = c->rel_sin && v.tipo == SQLITE_INTEGER && v.i == rel_sin_id(c, 0);
            if (v.tipo == SQLITE_INTEGER && !sin && v.i != sqlite3_column_int64(stmt, col))
            {
                char sql[96];
                char id[32];
                char nuevo[32];
                snprintf(sql, sizeof(sql), "UPDATE partido SET %s = ?1 WHERE id = ?2;",
                         c->columna);
                snprintf(nuevo, sizeof(nuevo), "%lld", v.i);
                snprintf(id, sizeof(id), "%lld", sqlite3_column_int64(stmt, 0));
                sql_param(sql, 2, (const char *[])
                {
                    nuevo, id
                }, 0);
            }
        }
        cJSON_Delete(payload);
    }
    sqlite3_finalize(stmt);
}

/* ------------------------------------------------------------------ Bajada */

/* Aplica una pagina y guarda el cursor (updated|id del ultimo) en la misma
 * transaccion: si se corta, la proxima corrida sigue desde aca. */
static int aplicar_pagina(const Entidad *e, const cJSON *items, SyncResultado *res)
{
    const cJSON *item = NULL;
    const cJSON *ultimo = NULL;
    int ok = 1;
    if (!ejecutar("BEGIN IMMEDIATE;"))
    {
        return 0;
    }
    cJSON_ArrayForEach(item, items)
    {
        aplicar_remoto(e, item, 0, res);
        ultimo = item;
    }
    const char *updated = sync_json_texto(ultimo, "updated");
    const char *id = sync_json_texto(ultimo, "id");
    if (updated && id_valido(id) && !strchr(updated, '"') && !strchr(updated, '\\'))
    {
        char clave[64];
        char cursor[128];
        snprintf(clave, sizeof(clave), "cursor_%s", e->coleccion);
        snprintf(cursor, sizeof(cursor), "%s|%s", updated, id);
        ok = sync_config_set(clave, cursor);
    }
    if (!ok || !ejecutar("COMMIT;"))
    {
        ejecutar("ROLLBACK;");
        return 0;
    }
    return 1;
}

typedef struct
{
    int status; /* 0 = sin respuesta */
    cJSON *json;
    int no_unico;
    char error[SYNC_ERROR_SIZE];
} Respuesta;

static void http(const char *metodo, const char *url, const char *token,
                 const cJSON *cuerpo, Respuesta *r)
{
    char *texto = cuerpo ? cJSON_PrintUnformatted(cuerpo) : NULL;
    SyncHttp h;
    memset(r, 0, sizeof(*r));
    if (sync_http_request(metodo, url, token, texto, &h))
    {
        r->status = h.status;
        r->json = h.body ? cJSON_Parse(h.body) : NULL;
        r->no_unico = h.body && strstr(h.body, "validation_not_unique") != NULL;
    }
    const char *mensaje = h.error ? h.error : sync_json_texto(r->json, "message");
    snprintf(r->error, sizeof(r->error), "HTTP %d %s", r->status, mensaje ? mensaje : "");
    free(texto);
    sync_http_free(&h);
}

static int bajar_coleccion(const char *base, const SyncConfig *cfg, const Entidad *e,
                           SyncResultado *res)
{
    for (;;)
    {
        char clave[64];
        char cursor[128];
        char filtro[512] = "";
        char url[SYNC_URL_SIZE + 1024];
        snprintf(clave, sizeof(clave), "cursor_%s", e->coleccion);
        sync_config_get(clave, cursor, sizeof(cursor));
        char *separador = strchr(cursor, '|');
        if (separador)
        {
            char crudo[384];
            *separador = '\0';
            snprintf(crudo, sizeof(crudo),
                     "(updated > \"%s\" || (updated = \"%s\" && id > \"%s\"))", cursor,
                     cursor, separador + 1);
            strcpy_s(filtro, sizeof(filtro), "&filter=");
            url_codificar(crudo, filtro + 8, sizeof(filtro) - 8);
        }
        snprintf(url, sizeof(url),
                 "%s/api/collections/%s/records?sort=updated,id&perPage=%d&skipTotal=1%s", base,
                 e->coleccion, PB_PAGINA, filtro);
        Respuesta r;
        http("GET", url, cfg->token, NULL, &r);
        const cJSON *items = cJSON_GetObjectItemCaseSensitive(r.json, "items");
        int total = cJSON_GetArraySize(items);
        int rc = r.status == 401 ? -2 : -1;
        if (r.status >= 200 && r.status < 300 && cJSON_IsArray(items))
        {
            rc = total == 0;
            if (total > 0 && !aplicar_pagina(e, items, res))
            {
                rc = -1;
            }
        }
        cJSON_Delete(r.json);
        if (rc != 0)
        {
            return rc;
        }
        if (total < PB_PAGINA)
        {
            return 1;
        }
    }
}

int sync_entidades_bajar(const char *base, const SyncConfig *cfg, SyncResultado *res)
{
    if (!base || !cfg || !res || !db)
    {
        return 0;
    }
    int rc = 1;
    aplicando(1);
    for (int i = 0; i < TOTAL_ENTIDADES; i++)
    {
        if (rc > 0)
        {
            progreso_actualizar(ENTIDADES[i].coleccion, i, TOTAL_ENTIDADES);
            rc = bajar_coleccion(base, cfg, &ENTIDADES[i], res);
        }
    }
    progreso_fin();
    resolver_relaciones();
    aplicando(0);
    return rc;
}

/* ------------------------------------------------------------------ Subida */

static int es_fila_sin(const Entidad *e, const char *uuid)
{
    char sql[128];
    if (!e->sin_nombre)
    {
        return 0;
    }
    snprintf(sql, sizeof(sql), "SELECT 1 FROM %s WHERE uuid = ?1 AND nombre = ?2;", e->tabla);
    return sql_param(sql, 2, (const char *[])
    {
        uuid, e->sin_nombre
    }, 1);
}

/* Registro remoto por remoto_id (404: se olvida) o por uuid. Devuelve 1 (con
 * *rem NULL si no existe), -1 sin red o -2 sesion vencida. */
static int obtener_remoto(const char *base, const SyncConfig *cfg, const Entidad *e,
                          Local *l, const char *uuid, cJSON **rem)
{
    char url[SYNC_URL_SIZE + 512];
    char filtro[256];
    char crudo[128];
    Respuesta r;
    *rem = NULL;
    if (id_valido(l->remoto_id))
    {
        snprintf(url, sizeof(url), "%s/api/collections/%s/records/%s", base, e->coleccion,
                 l->remoto_id);
        http("GET", url, cfg->token, NULL, &r);
        if (r.status == 200 && cJSON_IsObject(r.json))
        {
            *rem = r.json;
            return 1;
        }
        cJSON_Delete(r.json);
        if (r.status == 401 || r.status == 0 || r.status >= 500)
        {
            return r.status == 401 ? -2 : -1;
        }
        l->remoto_id[0] = '\0';
    }
    snprintf(crudo, sizeof(crudo), "uuid=\"%s\"", uuid);
    url_codificar(crudo, filtro, sizeof(filtro));
    snprintf(url, sizeof(url), "%s/api/collections/%s/records?perPage=1&skipTotal=1&filter=%s",
             base, e->coleccion, filtro);
    http("GET", url, cfg->token, NULL, &r);
    if (r.status < 200 || r.status >= 300)
    {
        cJSON_Delete(r.json);
        return r.status == 401 ? -2 : -1;
    }
    cJSON *items = cJSON_GetObjectItemCaseSensitive(r.json, "items");
    if (cJSON_GetArraySize(items) > 0)
    {
        *rem = cJSON_DetachItemFromArray(items, 0);
    }
    cJSON_Delete(r.json);
    return 1;
}

/* La version local quedo acordada con el servidor. */
static void confirmar_subida(const Entidad *e, const Local *l, const char *uuid, const char *marca,
                             const cJSON *payload, const char *remoto_id)
{
    if (l->existe == 2)
    {
        sql_param("DELETE FROM sync_tombstones WHERE entidad = ?1 AND uuid = ?2;", 2,
                  (const char *[])
        {
            e->tabla, uuid
        }, 0);
    }
    else
    {
        char sql[192];
        char *json = cJSON_IsObject(payload) ? cJSON_PrintUnformatted(payload) : NULL;
        snprintf(sql, sizeof(sql),
                 "UPDATE %s SET sync_base = ?1, sync_payload = ?2,"
                 " remoto_id = COALESCE(?3, remoto_id) WHERE uuid = ?4;",
                 e->tabla);
        sql_param(sql, 4, (const char *[])
        {
            marca, json ? json : "{}", remoto_id, uuid
        }, 0);
        free(json);
    }
    sync_queue_mark_done(uuid);
}

static void marcar_error(const char *uuid, const char *error, SyncResultado *res)
{
    sync_queue_mark_error(uuid, error);
    res->errores++;
}

/* Compara con lo que ya tiene el servidor. Devuelve 1 si no queda nada por subir. */
static int conciliar_con_remoto(const Entidad *e, const Local *l, const char *uuid,
                                const cJSON *rem, SyncResultado *res)
{
    const char *marca = sync_json_texto(rem, "updated_at_client");
    marca = marca ? marca : "";
    if (strcmp(marca, l->actualizado) == 0)
    {
        confirmar_subida(e, l, uuid, marca, cJSON_GetObjectItemCaseSensitive(rem, "payload"),
                         sync_json_texto(rem, "id"));
        return 1;
    }
    if (strcmp(marca, l->base) != 0)
    {
        registrar_conflicto(e, uuid, l, rem, res); /* alguien subio en el medio */
        return 1;
    }
    return 0;
}

/* PATCH si el servidor lo conoce y, si no (o dio 404), POST. Devuelve 1 si fue POST. */
static int enviar_registro(const char *base, const SyncConfig *cfg, const Entidad *e,
                           const char *rem_id, cJSON *cuerpo, Respuesta *r)
{
    char url[SYNC_URL_SIZE + 256];
    if (id_valido(rem_id))
    {
        snprintf(url, sizeof(url), "%s/api/collections/%s/records/%s", base, e->coleccion,
                 rem_id);
        http("PATCH", url, cfg->token, cuerpo, r);
        if (r->status != 404)
        {
            return 0;
        }
    }
    cJSON_Delete(r->json);
    cJSON_AddStringToObject(cuerpo, "owner", cfg->user_id);
    snprintf(url, sizeof(url), "%s/api/collections/%s/records", base, e->coleccion);
    http("POST", url, cfg->token, cuerpo, r);
    return 1;
}

/* 1 seguir, -1 cortar (red o servidor), -2 sesion vencida. */
static int resultado_rechazo(const char *uuid, const Respuesta *r, SyncResultado *res)
{
    if (r->status == 401)
    {
        return -2;
    }
    if (r->status == 0 || r->status >= 500)
    {
        return -1;
    }
    marcar_error(uuid, r->error, res);
    return 1;
}

/* Aplica la respuesta de una subida. Si se va a repetir como PATCH, el
 * rechazo todavia no cuenta. */
static int procesar_respuesta_subida(const Entidad *e, const Local *l, const char *uuid,
                                     const cJSON *payload, const Respuesta *r,
                                     SyncResultado *res, int repetir)
{
    if (r->status >= 200 && r->status < 300)
    {
        confirmar_subida(e, l, uuid, l->actualizado, payload, sync_json_texto(r->json, "id"));
        res->enviados++;
        return 1;
    }
    return repetir ? 1 : resultado_rechazo(uuid, r, res);
}

/* Cuerpo del POST/PATCH de un registro (lapida si fue borrado). NULL si no se
 * pudo leer la fila local. */
static cJSON *armar_cuerpo_subida(const Entidad *e, const Local *l, const char *uuid)
{
    int borrado = l->existe == 2;
    cJSON *payload = borrado ? cJSON_CreateObject() : serializar_local(e, uuid, 1);
    if (!payload)
    {
        return NULL;
    }
    cJSON *cuerpo = cJSON_CreateObject();
    cJSON_AddStringToObject(cuerpo, "uuid", uuid);
    cJSON_AddBoolToObject(cuerpo, "deleted", borrado);
    cJSON_AddStringToObject(cuerpo, "updated_at_client", l->actualizado);
    cJSON_AddNumberToObject(cuerpo, "schema_version", 2);
    cJSON_AddItemToObject(cuerpo, "payload", payload);
    return cuerpo;
}

/* Sube un pendiente (seccion 5, subir). Devuelve 1 para seguir, -1 si hay
 * que cortar (red o servidor) y -2 si la sesion vencio. */
static int subir_uno(const char *base, const SyncConfig *cfg, const Entidad *e,
                     const char *uuid, SyncResultado *res, int reintento)
{
    Local l;
    cJSON *rem = NULL;
    if (!id_valido(uuid) || !buscar_local(e, uuid, &l) || es_fila_sin(e, uuid))
    {
        sync_queue_mark_done(uuid);
        return 1;
    }
    /* Nunca acordado con el servidor: va directo al POST. Si ya existe, la
     * unicidad (owner, uuid) lo rechaza sin escribir y el reintento consulta y
     * concilia. Ahorra un curl por registro nuevo. Requiere el indice UNIQUE
     * (owner, uuid) de CONTRATO_SYNC.md, regla 1 (migracion sync_v2 del hub). */
    int nunca_subido = !reintento && l.base[0] == '\0' && l.remoto_id[0] == '\0';
    int rc = nunca_subido ? 1 : obtener_remoto(base, cfg, e, &l, uuid, &rem);
    if (rc < 0)
    {
        return rc;
    }
    if (rem && conciliar_con_remoto(e, &l, uuid, rem, res))
    {
        cJSON_Delete(rem);
        return 1;
    }
    cJSON *cuerpo = armar_cuerpo_subida(e, &l, uuid);
    if (!cuerpo)
    {
        cJSON_Delete(rem);
        marcar_error(uuid, "No se pudo leer la fila local", res);
        return 1;
    }
    const cJSON *payload = cJSON_GetObjectItem(cuerpo, "payload");

    Respuesta r = {0};
    int post = enviar_registro(base, cfg, e, sync_json_texto(rem, "id"), cuerpo, &r);
    cJSON_Delete(rem);
    /* Ya existe con ese uuid: se repite una vez como PATCH. */
    int repetir = post && r.status == 400 && r.no_unico && !reintento;
    rc = procesar_respuesta_subida(e, &l, uuid, payload, &r, res, repetir);
    cJSON_Delete(r.json);
    cJSON_Delete(cuerpo);
    return repetir ? subir_uno(base, cfg, e, uuid, res, 1) : rc;
}

/* Duplica la lista de uuids (32 la primera vez). 0 si no hay memoria o el
 * tamano desborda; la lista anterior queda intacta. */
static int ampliar_uuids(char (**uuids)[SYNC_UUID_SIZE], size_t *capacidad)
{
    size_t nueva = 32;
    size_t bytes;
    if ((*capacidad && ckd_mul(&nueva, *capacidad, 2)) ||
            ckd_mul(&bytes, nueva, sizeof(**uuids)))
    {
        return 0;
    }
    char (*tmp)[SYNC_UUID_SIZE] = realloc(*uuids, bytes);
    if (!tmp)
    {
        return 0;
    }
    *uuids = tmp;
    *capacidad = nueva;
    return 1;
}

static int subir_coleccion(const char *base, const SyncConfig *cfg, const Entidad *e,
                           SyncResultado *res)
{
    sqlite3_stmt *stmt = NULL;
    char (*uuids)[SYNC_UUID_SIZE] = NULL;
    size_t total = 0;
    size_t capacidad = 0;
    int rc = 1;
    /* Se toma la lista antes de subir: un error no se reintenta en bucle. */
    if (sqlite3_prepare_v2(db,
                           "SELECT uuid FROM sync_dirty WHERE entidad = ?1"
                           " AND estado IN ('pendiente','error') AND uuid IS NOT NULL"
                           " GROUP BY uuid ORDER BY MIN(id);",
                           -1, &stmt, NULL) != SQLITE_OK)
    {
        return -1;
    }
    sqlite3_bind_text(stmt, 1, e->tabla, -1, SQLITE_STATIC);
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        if (total == capacidad && !ampliar_uuids(&uuids, &capacidad))
        {
            break;
        }
        sync_texto_copiar(uuids[total++], SYNC_UUID_SIZE,
                          (const char *)sqlite3_column_text(stmt, 0));
    }
    sqlite3_finalize(stmt);
    for (size_t i = 0; i < total; i++)
    {
        if (rc > 0)
        {
            progreso_actualizar(e->coleccion, (long)i, (long)total);
            rc = subir_uno(base, cfg, e, uuids[i], res, 0);
        }
    }
    progreso_fin();
    free(uuids);
    return rc;
}

int sync_entidades_subir(const char *base, const SyncConfig *cfg, SyncResultado *res)
{
    if (!base || !cfg || !res || !db)
    {
        return 0;
    }
    int rc = 1;
    aplicando(1);
    for (int i = 0; i < TOTAL_ENTIDADES; i++)
    {
        if (rc > 0)
        {
            rc = subir_coleccion(base, cfg, &ENTIDADES[i], res);
        }
    }
    aplicando(0);
    return rc;
}

/* -------------------------------------------------------------- Conflictos */

int sync_entidades_resolver(const char *entidad, const char *uuid, const char *remoto_json,
                            int conservar_local)
{
    const Entidad *e = entidad_por_nombre(entidad);
    cJSON *remoto = remoto_json ? cJSON_Parse(remoto_json) : NULL;
    const char *marca = sync_json_texto(remoto, "updated_at_client");
    char sql[192];
    int ok = e && uuid && marca;
    if (ok)
    {
        aplicando(1);
        if (conservar_local)
        {
            /* La proxima subida pisa al servidor (seccion 5). */
            snprintf(sql, sizeof(sql),
                     "UPDATE %s SET sync_base = ?1, actualizado_en = %s WHERE uuid = ?2;",
                     e->tabla, SQL_AHORA);
            ok = sql_param(sql, 2, (const char *[])
            {
                marca, uuid
            }, 0) &&
            sql_param("UPDATE sync_tombstones SET sync_base = ?1, creado_en = " SQL_AHORA
                      " WHERE uuid = ?2;",
                      2, (const char *[])
            {
                marca, uuid
            }, 0) &&
            sql_param("UPDATE sync_dirty SET estado = 'pendiente' WHERE uuid = ?1;", 1,
                      (const char *[])
            {
                uuid
            }, 0);
        }
        else
        {
            SyncResultado res = {0};
            sync_queue_mark_done(uuid);
            sql_param("DELETE FROM sync_tombstones WHERE uuid = ?1;", 1, (const char *[])
            {
                uuid
            },
            0);
            ok = aplicar_remoto(e, remoto, 1, &res) >= 0;
        }
        aplicando(0);
    }
    cJSON_Delete(remoto);
    return ok;
}

/* ------------------------------------------------------------------- Tests */

#ifdef UNIT_TEST
int sync_test_aplicar_remoto(const char *entidad, const char *registro_json)
{
    const Entidad *e = entidad_por_nombre(entidad);
    cJSON *registro = registro_json ? cJSON_Parse(registro_json) : NULL;
    SyncResultado res = {0};
    int rc = -1;
    if (e && registro)
    {
        aplicando(1);
        rc = aplicar_remoto(e, registro, 0, &res);
        aplicando(0);
    }
    cJSON_Delete(registro);
    return rc;
}

int sync_test_aplicar_pagina(const char *entidad, const char *pagina_json)
{
    const Entidad *e = entidad_por_nombre(entidad);
    cJSON *pagina = pagina_json ? cJSON_Parse(pagina_json) : NULL;
    const cJSON *items = cJSON_GetObjectItemCaseSensitive(pagina, "items");
    SyncResultado res = {0};
    int ok = 0;
    if (e && cJSON_IsArray(items))
    {
        aplicando(1);
        ok = aplicar_pagina(e, items, &res);
        resolver_relaciones();
        aplicando(0);
    }
    cJSON_Delete(pagina);
    return ok;
}

char *sync_test_serializar(const char *entidad, const char *uuid, int con_preservado)
{
    const Entidad *e = entidad_por_nombre(entidad);
    cJSON *payload = e && uuid ? serializar_local(e, uuid, con_preservado) : NULL;
    char *texto = payload ? cJSON_PrintUnformatted(payload) : NULL;
    cJSON_Delete(payload);
    return texto;
}
#endif
