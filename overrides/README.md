# Overrides

`overrides/<module>/f_<addr>.cpp` replaces the decomp file for that address.
`overrides/include/` comes before the decomp's headers.

| File | Why | Fix in civ5-decomp? |
|---|---|---|
| `include/Database/Results.h` | `operator new` took `unsigned int`; x64 needs `size_t` | Yes |
| `include/Database/Connection.h` | Lets `PrepareCommand` use the private handle; statement pointers are pointers | Maybe |
| `db/f_100013d0` | SQLite memory pools are the DLL's own globals; only the lookaside setting is kept | No |
| `db/f_10002420` | Hash was declared under another class name; now 32-bit on every target | Name only |
| `db/f_10002900` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10002c20` | Not decompiled yet | Yes, needs a match |
| `db/f_10002ce0` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10003470` | Not decompiled yet. It's SQLite's busy handler | Yes, needs a match |
| `db/f_100034e0` | The decomp calls `sqlite3_trace` here; the original calls `sqlite3_busy_handler` | Yes, wrong name |
| `db/f_100039b0` | Called `SetCommand` through a stand-in class | Yes |
| `db/f_10006fe0` | Defined on a stand-in class | Yes |
| `include/Database/SingleResult.h` | Included the decomp's `Results.h`, not the override | No |
| `db/f_10005c90`, `db/f_10006070` | Kept statement pointers in an `int` | Yes |
| `db/f_10006ea0` | Defined on a stand-in class | Yes |
| `db/f_10007520` | `~Results` is inline in the decomp; the gameplay DLL links to it | No |
| `db/other_names` | Functions some files call under another name | No |
| `db/sqlite_glue` | SQLite internals the DLL calls directly | No |
