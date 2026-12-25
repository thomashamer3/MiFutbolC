#include "mock_base.h"

#include "sqlite3.h"
#include <string.h>

int __real_sqlite3_prepare_v2(sqlite3 *base, const char *sql, int largo, sqlite3_stmt **stmt,
                              const char **resto);
int __real_sqlite3_step(sqlite3_stmt *stmt);
int __real_sqlite3_exec(sqlite3 *base, const char *sql,
                        int (*fila)(void *, int, char **, char **), void *ctx, char **error);

static long g_cuenta;
static long g_fallar_en;
static int g_fallar_todas;
static const char *g_fallar_sql;

static int toca_fallar(const char *sql)
{
    if (sql && strncmp(sql, "ROLLBACK", 8) == 0)
    {
        return 0;
    }
    g_cuenta++;
    if (g_fallar_sql && sql && strstr(sql, g_fallar_sql))
    {
        return 1;
    }
    return g_fallar_en > 0 &&
           (g_cuenta == g_fallar_en || (g_fallar_todas && g_cuenta > g_fallar_en));
}

int __wrap_sqlite3_prepare_v2(sqlite3 *base, const char *sql, int largo, sqlite3_stmt **stmt,
                              const char **resto)
{
    if (toca_fallar(sql))
    {
        *stmt = NULL;
        return SQLITE_BUSY;
    }
    return __real_sqlite3_prepare_v2(base, sql, largo, stmt, resto);
}

int __wrap_sqlite3_step(sqlite3_stmt *stmt)
{
    return toca_fallar(sqlite3_sql(stmt)) ? SQLITE_BUSY : __real_sqlite3_step(stmt);
}

int __wrap_sqlite3_exec(sqlite3 *base, const char *sql,
                        int (*fila)(void *, int, char **, char **), void *ctx, char **error)
{
    if (toca_fallar(sql))
    {
        if (error)
        {
            *error = sqlite3_mprintf("database is locked");
        }
        return SQLITE_BUSY;
    }
    return __real_sqlite3_exec(base, sql, fila, ctx, error);
}

void mock_base_fallar(long n, int todas)
{
    g_cuenta = 0;
    g_fallar_en = n;
    g_fallar_todas = todas;
}

void mock_base_fallar_sql(const char *texto)
{
    g_fallar_sql = texto;
}

long mock_base_llamadas(void)
{
    return g_cuenta;
}
