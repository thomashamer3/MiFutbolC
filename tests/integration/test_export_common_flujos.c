/* export_common.c: objeto JSON con id, nombre y claves numericas. */
#include "helpers/entorno.h"
#include "cJSON.h"
#include "db.h"
#include "export.h"

void setUp(void)
{
    TEST_ASSERT_TRUE(entorno_base_limpia());
}

void tearDown(void)
{
    char motivo[256] = "";
    TEST_ASSERT_TRUE_MESSAGE(entorno_invariantes(motivo, sizeof(motivo)), motivo);
}

static void test_json_item_id_nombre(void)
{
    sqlite3_stmt *stmt = NULL;
    TEST_ASSERT_EQUAL_INT(SQLITE_OK, sqlite3_prepare_v2(db, "SELECT 42, 'Foo', 7, 8", -1, &stmt, NULL));
    TEST_ASSERT_EQUAL_INT(SQLITE_ROW, sqlite3_step(stmt));

    const char *claves[] = {"uno", "dos"};
    cJSON *item = export_json_item_id_nombre(stmt, claves, 2);
    char *out = cJSON_PrintUnformatted(item);
    TEST_ASSERT_EQUAL_STRING("{\"id\":42,\"nombre\":\"Foo\",\"uno\":7,\"dos\":8}", out);
    cJSON_free(out);
    cJSON_Delete(item);
    sqlite3_finalize(stmt);
}

int main(void)
{
    if (!entorno_abrir("export_common_flujos"))
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_json_item_id_nombre);
    entorno_cerrar();
    return UNITY_END();
}
