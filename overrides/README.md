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

`overrides/loc/` and `include/Localization/` hold the localization functions that have no source yet, or whose
decomp file uses `unsigned int` for sizes, stand-in classes or raw pointers. They can go as civ5-decomp gets them.

| File | What it holds |
|---|---|
| `shared_string`, `string`, `single_form_string` | Text, its forms, and composing it with arguments |
| `parser` | The `{1_Name}` syntax, and genders |
| `parameter_transforms`, `choice_format` | `{1:number}`, `{1:plural ...}` and the like, through ICU |
| `language`, `plurality_rules` | Languages and their plural rules |
| `string_dictionary`, `system` | Lookup in the text database, and start-up |
| `icu_status` | What the original logs for each ICU error |

Known differences: the date functions are left out, a log message that's too long is cut off (the original stops the
program), and an injected parameter that doesn't exist is an error (the original reads past the end).
