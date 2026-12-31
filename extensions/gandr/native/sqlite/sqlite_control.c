#include <stdio.h>
#include <sqlite3.h>

int main(void) {
  sqlite3* db = NULL;
  sqlite3_stmt* stmt = NULL;
  int value = 0;
  if (sqlite3_open(":memory:", &db) != SQLITE_OK)
    return 2;
  if (sqlite3_exec(db, "CREATE TABLE items (id INTEGER PRIMARY KEY, value TEXT);"
                        "INSERT INTO items(value) VALUES ('ftlc');",
                   NULL, NULL, NULL) != SQLITE_OK)
    return 3;
  if (sqlite3_prepare_v2(db, "SELECT id FROM items WHERE value=?1;", -1,
                         &stmt, NULL) != SQLITE_OK)
    return 4;
  if (sqlite3_bind_text(stmt, 1, "ftlc", -1, SQLITE_STATIC) != SQLITE_OK ||
      sqlite3_step(stmt) != SQLITE_ROW)
    return 5;
  value = sqlite3_column_int(stmt, 0);
  sqlite3_finalize(stmt);
  sqlite3_close(db);
  printf("row_id=%d\n", value);
  return value == 1 ? 0 : 6;
}
