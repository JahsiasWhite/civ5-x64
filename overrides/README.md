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
| `db/f_10002c20` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10002ce0` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10003470` | Not decompiled yet. It's SQLite's busy handler | Yes, needs a match |
| `db/f_100034e0` | The decomp calls `sqlite3_trace` here; the original calls `sqlite3_busy_handler` | Yes, wrong name |
| `db/f_100039b0` | Called `SetCommand` through a stand-in class | Yes |
| `db/f_10006fe0` | Defined on a stand-in class | Yes |
| `include/Database/SingleResult.h` | Included the decomp's `Results.h`, not the override | No |
| `db/f_10005c90`, `db/f_10006070` | Kept statement pointers in an `int` | Yes |
| `db/f_100062e0`, `db/f_100063c0` | Kept the SQLite handle in an `int` | Yes |
| `db/f_10006740`, `db/f_10006770` | The decomp has `sqlite3_reset` and `sqlite3_clear_bindings` the wrong way round; so has `f_10006070` | Yes, wrong names |
| `db/f_10006ea0` | Defined on a stand-in class | Yes |
| `db/f_10007520` | `~Results` is inline in the decomp; the gameplay DLL links to it | No |
| `include/Database/XMLSerializer.h`, `include/Database/ResultsCache.h` | No constructors; `Connection` meant the wrong thing to other compilers | Maybe |
| `include/Xml*.h`, `include/Unk_10078b*.h`, `db/xml_handles` | The XML reader's nodes and handles had fixed 32-bit layouts, and a stand-in class for each function | No |
| `db/xml_tables`, `db/xml_serializer` | Character tables, constructors and helpers that have no source yet | Yes, needs a match |
| `db/other_names` | Functions some files call under another name | No |
| `db/sqlite_glue` | SQLite internals the DLL calls directly | No |

`overrides/exe/` holds the engine's steps to build its databases. It uses the decomp's `f_004b1c30` as it is.

| File | What it holds |
|---|---|
| `game_files` | The packages in `Assets/DLC`, and which file is used when several have the same name |
| `rules_database` | The rules: a fixed list of files, then what the packages add (`f_004a5f70`) |
| `text_databases` | One text database for the base game and for each package, then all of them merged (`f_004b3080`, `f_004b33d0`, `f_004b2940`) |

Known differences:
- Art, landmark and map script lists are left out, and so are their rows in `ScannedFiles`.
- The databases are always built again; the engine first checks whether they are up to date.
- The game's own packages are a list; the engine checks a signature.
- The last bit of a decimal number can differ if it has more than 16 digits. No game file has one that does.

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
