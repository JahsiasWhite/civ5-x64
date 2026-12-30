Code only the browser build uses. Empty so far.

First step: build `tests/db_query.cpp` as WASM. SQLite 3.7.17 has no WASM file layer, so it needs a
small custom VFS.
