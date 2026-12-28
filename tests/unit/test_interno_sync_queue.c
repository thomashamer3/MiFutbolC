/* sync_queue.c por dentro: sin base, variables de entorno vacias, guardados a medias y
 * conflictos sin memoria para sus versiones. */
#include "helpers/entorno.h"
#include "helpers/interno.h"
#include "mocks/mock_base.h"

#include "db.h"
#include "sync.h"
#include "sync_entidades.h"
#include "sync_internal.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_env;

static int falso_env(const char *nombre, char *buf, size_t tam)
{
    if (FALLA(env))
    {
        snprintf(buf, tam, "%s", g_env);
        return 1;
    }
    return utils_get_env_var_copy(nombre, buf, tam);
}

static const unsigned char *falso_column_text(sqlite3_stmt *stmt, int col)
{
    return FALLA(column_text) && col > 1 ? NULL : sqlite3_column_text(stmt, col);
}

#define utils_get_env_var_copy falso_env
#define sqlite3_column_text falso_column_text
#include "../../sync_queue.c" // NOSONAR: es la forma de llegar a sus funciones static
#undef utils_get_env_var_copy
#undef sqlite3_column_text

void setUp(void)
{
    g_falla = NULL;
    TEST_ASSERT_TRUE(entorno_base_limpia());
    TEST_ASSERT_TRUE(sync_init_db());
    entorno_fijar_descriptores();
}

void tearDown(void)
{
    g_falla = NULL;
    mock_base_fallar(0, 0);
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_sin_base_no_se_crean_las_tablas(void)
{
    sqlite3 *abierta = db;
    db = NULL;
    int r = asegurar_tablas();
    db = abierta;
    TEST_ASSERT_EQUAL_INT(0, r);
}

static void test_una_variable_vacia_no_se_guarda(void)
{
    const char *filas = "SELECT COUNT(*) FROM sync_config WHERE clave IN ('url_local','email')";
    entorno_sql("DELETE FROM sync_config");
    g_falla = "env";
    g_env = "";
    TEST_ASSERT_TRUE(sync_init_db());
    TEST_ASSERT_EQUAL_INT(0, entorno_entero(filas));
    g_env = "a@b";
    TEST_ASSERT_TRUE(sync_init_db());
    TEST_ASSERT_EQUAL_INT(2, entorno_entero(filas));
}

static void test_un_guardado_que_falla_corta_en_ese_dato(void)
{
    static const char *const claves[] = {"url_local", "url_remota", "email", "token", "user_id",
                                         "servidor_activo", "ultima_sync", "auto_sync"
                                        };
    static const SyncConfig cfg = {.url_local = "l", .url_remota = "r", .email = "e",
                                   .token = "t", .user_id = "u", .servidor_activo = "s",
                                   .ultima_sync = "h", .auto_sync = 1
                                  };
    for (int i = 0; i < 8; i++)
    {
        entorno_sql("DELETE FROM sync_config");
        /* Cada dato son dos llamadas: preparar y escribir. */
        mock_base_fallar(2 * i + 1, 0);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, sync_config_save(&cfg), claves[i]);
        mock_base_fallar(0, 0);
        TEST_ASSERT_EQUAL_INT_MESSAGE(i, entorno_entero("SELECT COUNT(*) FROM sync_config"),
                                      claves[i]);
    }
    TEST_ASSERT_EQUAL_INT(1, sync_config_save(&cfg));
    TEST_ASSERT_EQUAL_INT(8, entorno_entero("SELECT COUNT(*) FROM sync_config"));
}

static void test_un_conflicto_sin_sus_versiones(void)
{
    SyncConflicto c;
    entorno_sql("INSERT INTO sync_conflicto(id, entidad, uuid, local_json, remoto_json, creado_en)"
                " VALUES(4, 'cancha', 'u4', '{}', '[]', 'x')");
    g_falla = "column_text";
    TEST_ASSERT_EQUAL_INT(1, sync_conflict_first(&c));
    TEST_ASSERT_EQUAL_INT(4, c.id);
    TEST_ASSERT_EQUAL_STRING("u4", c.uuid);
    TEST_ASSERT_NULL(c.local_json);
    TEST_ASSERT_NULL(c.remoto_json);
    sync_conflict_free(&c);
}

int main(void)
{
    if (!entorno_abrir("interno_sync_queue"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_sin_base_no_se_crean_las_tablas);
    RUN_TEST(test_una_variable_vacia_no_se_guarda);
    RUN_TEST(test_un_guardado_que_falla_corta_en_ese_dato);
    RUN_TEST(test_un_conflicto_sin_sus_versiones);
    entorno_cerrar();
    return UNITY_END();
}
