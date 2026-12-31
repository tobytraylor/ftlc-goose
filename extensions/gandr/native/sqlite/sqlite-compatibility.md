# SQLite 3.45.1 / FTLC compatibility probe

The pinned SQLite amalgamation archive is
`sqlite-amalgamation-3450100.zip`, SHA-256
`5592243caf28b2cdef41e6ab58d25d653dfc53deded8450eb66072c929f030c4`.
The installed system SQLite independently reports 3.45.1
(`e876e51a0ed5c5b3126f52e532044363a014bc594cfefa87ffb5b82257ccalt1`),
matching the requested pin.

SQLite's amalgamation carries its public-domain blessing in `sqlite3.c`; the
upstream source and provenance are retained as the three copied files under
`amalgamation-3450100/` (`sqlite3.c`, `sqlite3.h`, and `sqlite3ext.h`). No
`SQLITE_OMIT_*` or load-extension restriction was applied. The canonical
Gandr worker remains the source at
`/home/toby/dev/gandr/extensions/db/async/sqlite_worker.c`; it was compiled
unchanged and was not copied into the Gandr tree.

## Direct FTLC result

FTLC compiled the SQLite amalgamation, canonical worker, tiny read/write
control, and the complete 35-source libuv Linux closure directly on one
command line. No prebuilt archive, `-lsqlite3`, `-luv`, or pthread library was
passed. The worker's normal SQLite API surface and libuv worker behavior were
left intact.

The resulting executable passed the real control (`row_id=1`, exit status 0):
it opened an in-memory database, created a table, inserted a row, prepared a
parameterized select, bound text, stepped, read the integer result, and closed
the database. Logs and executable are under the FTLC project
`build-logs/sqlite-direct-ftlc/` directory. Exact inputs and flags are in
`sqlite-ftlc-recipe.json`.

This is a source-compatibility and one-control qualification only. It does
not claim the full Gandr server or browser integration, durable storage,
transactions, or broader SQLite extension packaging.
