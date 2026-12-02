# 06. Library and modules

> Lesson v2 (2026-12-02): re-sequenced so every step builds and runs. Frozen once you start it.

## What you'll build
The database behaves **exactly** like lesson 05. What changes is how the code is organized:
```
mini-db/
  CMakeLists.txt
  include/minidb/     headers: WHAT exists           ┐
  src/                sources: HOW it works          ┘→ library  minidb_core
  apps/main.cpp       only the REPL loop               → program  mini-db (uses the library)
```
**New in this lesson:** header + source files · include guards · namespaces (named and unnamed). The CMake commands for a library (Step 6) are a 4th, small idea. They fit because this lesson adds no database idea.

| Word | Means |
|---|---|
| **module** | one part of the program with one job, e.g. "statements" or "the table" |
| **library** | compiled code that programs can use. Here, every part of the database except the REPL loop |
| **layer** | a module that only talks to the module below it (parser → executor → table) |

*Why split:* in lesson 07, a test program must use prepare and the table without the REPL loop. That's only possible if they live in a library.

## Where this fits
Every layer from lessons 01–05, now each in its own files:
```
apps/main.cpp           REPL                     ← lessons 01–02
meta_command            meta-commands            ← lesson 02
statement               parser (prepare)         ← lessons 03–04
row                     the row and its limits   ← lesson 04
table                   table + execute          ← lesson 05
```

## How the pieces connect (end of this lesson)
```
apps/main.cpp ──includes──▶ meta_command.hpp, statement.hpp, table.hpp
table.hpp     ──includes──▶ statement.hpp, row.hpp      (execute needs a Statement; Table holds Rows)
statement.hpp ──includes──▶ row.hpp                     (a Statement holds a Row)

CMake:  mini-db (program) ──uses──▶ minidb_core (library: the three .cpp files in src/)
```
Each step below ends with a program that builds and behaves like lesson 05. Step 3 is the one exception: its build fails on purpose, and Step 4 fixes it.

---

## Step 1: The first header: `row.hpp`

**Try this first:** run `wc -l src/main.cpp` (*word count, lines*: it counts the file's lines). Change one message and rebuild: the **whole** file is compiled again. And another program that wanted prepare would have to copy it.

### Know
| Word | Means | Example |
|---|---|---|
| **declaration** | "this exists, here's its name and type". No body | `int square(int n);` |
| **definition** | the actual body | `int square(int n) { return n * n; }` |

| File | Contains | Why |
|---|---|---|
| **header** (`.hpp`, *header for C++*) | declarations, and the types themselves (`struct`, `enum class`), plus `constexpr` constants | other files `#include` it to know what exists |
| **source** (`.cpp`) | definitions | compiled once, on its own |

```cpp
// include/geo/units.hpp      ← a header with only a constant and a type: no source needed
constexpr int cm_per_m = 100;
struct Size { int width; int height; };

// src/main.cpp
#include "geo/units.hpp"      // pastes the header's text here, before compiling
```
- **`#include`** is done by the **preprocessor** (the step that edits the text *before* compiling): it pastes the whole file in.
- `#include "..."` (quotes) = **your own** header · `#include <...>` (angle brackets) = standard library.
- **Every header includes what it uses.** *Why:* it must compile no matter which file includes it first (Core Guidelines **SF.11**: *Header files should be self-contained*).
- **`target_include_directories(<target> PRIVATE include)`** (CMake) tells the compiler to look for `"..."` headers in the `include/` folder too. `PRIVATE` = only this target needs it.

### Do
**Fixed:**
- Create `include/minidb/row.hpp`. It holds the three limit constants and `Row`, moved out of `src/main.cpp`, plus the standard headers they need. It has **no source file**, because it has no function bodies.
- `src/main.cpp` includes it as `"minidb/row.hpp"`. *Why the `minidb/` folder:* the include line shows which project a header comes from, and your `row.hpp` can't clash with another library's `row.hpp`.
- In `CMakeLists.txt`, right after `add_executable`, add the include folder `include` for `mini-db`, as `PRIVATE`.

*Why fixed:* the file names and folders are what Step 6 and lesson 07 build on.

**Left to you:** the order of the `#include` lines.

✅ Builds with zero warnings · the lesson 05 transcript gives the same output

---

## Step 2: A header with a source: meta-command

### Know
A function is **declared** in the header and **defined** in the source. The source includes its own header first (Core Guidelines **SF.5**: *A `.cpp` file must include the `.h` file(s) that defines its interface*), so the compiler checks that both agree:
```cpp
// include/geo/area.hpp
int area(int width, int height);                                // declaration

// src/area.cpp
#include "geo/area.hpp"
int area(int width, int height) { return width * height; }      // definition
```
- Each source is compiled on its own, and the **linker** (lesson 01) joins the results. Change one source and only that one is compiled again.
- A new source must be **listed in CMake**, or its definitions never get compiled.
- A `[[nodiscard]]` goes on the **declaration**, because that's what callers see.

### Do
**Fixed:**
- `include/minidb/meta_command.hpp`: `MetaCommandResult` and the declaration of `do_meta_command`.
- `src/meta_command.cpp`: its definition.
- `src/main.cpp` includes `"minidb/meta_command.hpp"`, and `add_executable` lists **both** `src/main.cpp` and `src/meta_command.cpp`, by name.

List every source explicitly, never through a wildcard that finds files automatically. *Why:* CMake then doesn't notice new files, and builds break mysteriously.

✅ Builds with zero warnings · `.exit` exits and `.foo` prints `Unrecognized command '.foo'.`, as before

---

## Step 3: Statement and table, and a real compile error

### Do
**Fixed:** split the rest exactly like this:

| Module | Header in `include/minidb/` | Source in `src/` | Contains |
|---|---|---|---|
| statement | `statement.hpp` | `statement.cpp` | `StatementType`, `Statement`, `PrepareOutcome`, `PrepareResult` and `prepare_statement` in the header. `prepare_insert` is used only inside `statement.cpp`, so it's defined there and **not** in the header |
| table | `table.hpp` | `table.cpp` | `Table` and `execute_statement` in the header. `execute_insert` and `execute_select` are used only inside `table.cpp`, so they're defined there and **not** in the header |

- `statement.hpp` includes `row.hpp` (a `Statement` holds a `Row`).
- `table.hpp` includes **both** `row.hpp` (a `Table` holds `Row`s) and `statement.hpp` (execute takes a `Statement`).
- `src/main.cpp` keeps only the prompt, the loop and the messages, and includes the three headers it uses.
- `add_executable` lists all four sources.

**Left to you:** the order of the functions inside each source.

<details><summary>Hint 1</summary>Go through <code>main.cpp</code> from the top and ask of each piece: which layer does it belong to?</details>
<details><summary>Hint 2</summary>Types go fully in the header. A function is declared in the header and defined in the source.</details>

✅ **The build fails**, and that's the expected result: `redefinition of 'Row'` (or of a constant). Before reading on, write down in one sentence why. Follow the `#include` lines from `table.hpp`.

---

## Step 4: Include guards

### Know
`table.hpp` pastes `row.hpp`, and then pastes `statement.hpp`, which pastes `row.hpp` **again**. A type may be defined only once per source file, so the compiler stops.

An **include guard** makes a header's contents count only once:
```cpp
#ifndef GEO_AREA_HPP      // "if not defined": if GEO_AREA_HPP doesn't exist yet…
#define GEO_AREA_HPP      // …define it now, and keep the contents

int area(int width, int height);

#endif                    // "end if": the end of the guarded part
```
The second time the header is pasted, `GEO_AREA_HPP` already exists, so everything between the lines is skipped.
- Name the guard after the project and file, in capitals: `MINIDB_ROW_HPP`. *Why:* the guard name must be unique across every header the program sees. (It's a macro, the one place this project uses capitals, rule 1.)
- Core Guidelines **SF.8**: *Use `#include` guards for all `.h` files*. You'll also see `#pragma once` for the same job. It isn't part of the C++ standard, so this project uses guards.

### Do
**Fixed:** every header gets an include guard, named `MINIDB_<FILE>_HPP`.

✅ Builds with zero warnings · the lesson 05 transcript gives the same output · adding a second, duplicate `#include "minidb/row.hpp"` to `src/main.cpp` still compiles (then remove it)

---

## Step 5: Namespaces

### Know
Lesson 01 introduced `std::`, the standard library's **namespace**. You can make your own:
```cpp
namespace geo {
    int area(int width, int height);
}

geo::area(3, 4);    // used from outside the namespace
```
*Why:* `Table`, `Row` and `execute` are common names. Inside `namespace minidb` they can't clash with anyone else's.

An **unnamed namespace** (`namespace { … }`, with no name) makes its contents visible **only inside that one source file**:
```cpp
// src/area.cpp
namespace {
    int square(int n) { return n * n; }   // helper: no other file can call it
}
```
*Why:* a helper that only one file uses shouldn't be part of the module's public face, and it can't clash with a helper of the same name in another file (Core Guidelines **SF.22**: *Use an unnamed (anonymous) namespace for all internal/non-exported entities*).

### Do
**Fixed:**
- Everything in the headers and the three library sources goes inside `namespace minidb`. The header and the source of a module both wrap their contents in it.
- `prepare_insert`, `execute_insert` and `execute_select` go in an unnamed namespace inside their source file, which itself sits inside `namespace minidb`.
- `main` stays outside and writes `minidb::` in front of what it uses. **No `using namespace` anywhere.** *Why:* it would pull every name back into the open and undo the namespace (SF.7).

✅ Builds with zero warnings · the lesson 05 transcript gives the same output

---

## Step 6: CMake: one library, one program

**Try this first:** lesson 07's test program will need the parser and the table, but right now they're compiled only *into* `mini-db`. Nothing else can use them.

### Know
| Command | What it's for |
|---|---|
| `add_library` | creates a **library target** from source files |
| `target_include_directories` | (Step 1) where a target's headers are found. **`PUBLIC`** = this target **and** every target that uses it |
| `target_link_libraries` | makes one target use another. `PRIVATE` = only this target needs it |
| `add_executable` | (lesson 01) the program |

### Do
**Fixed:**
- Move `src/main.cpp` to **`apps/main.cpp`**. *Why:* `src/` then holds only library code.
- `CMakeLists.txt` keeps its first lines (minimum version, project, the C++ standard settings). Then, in this order:
  1. the library **`minidb_core`**, built from `src/meta_command.cpp`, `src/statement.cpp` and `src/table.cpp`, listed by name;
  2. its include folder `include`, as **`PUBLIC`**;
  3. its warning flags (the same four as the program);
  4. the program `mini-db`, built from `apps/main.cpp` only;
  5. the program's warning flags;
  6. the program uses the library, as `PRIVATE`.
- The program's own `target_include_directories` line from Step 1 is gone. *Why:* it gets the folder from the library through `PUBLIC`.

**Known simplification:** the four warning flags now appear twice. Lesson 07 adds a third target and puts the flags in one place.

<details><summary>Hint 1</summary>The program needs the library's headers. Which keyword passes the include folder on to everyone using the library?</details>
<details><summary>Hint 2</summary>The order from lesson 01 still holds: a target must exist before you set its options.</details>

✅ Builds from an empty `build/` folder with zero warnings · the lesson 05 transcript gives the same output

---

## Clean up
This whole lesson is a clean-up: the code moves, and the behavior stays the same. Check every file against the [clean-code rules](clean-code.md) 1–14. Rules 13 and 14 are new:

| Rule | Do exactly this |
|---|---|
| 13: headers declare, sources define | no function body in a header; every header has a guard, includes what it uses, and has no `using namespace` |
| 14: namespaces | everything except `main` is in `namespace minidb`; the three helpers are in unnamed namespaces |

✅ Same output as lesson 05

---

## Done when
- [ ] clean build from an empty `build/` folder (delete it, then run `cmake -S . -B build -G Ninja` and `cmake --build build`), zero warnings
- [ ] the lesson 05 transcript gives exactly the same output, and the 1000-insert test still prints `1000`
- [ ] `apps/main.cpp` contains only the prompt, the REPL loop and the messages
- [ ] every header has an include guard and includes what it uses; no function body in a header
- [ ] everything except `main` is inside `namespace minidb`, the three helpers are in unnamed namespaces, and there's no `using namespace`
- [ ] **Notice:** `touch src/table.cpp && cmake --build build` recompiles only `table.cpp`, not every file (`touch` marks a file as changed without editing it)

## Check yourself
Answer before opening.

<details><summary>1. Why can a test program (lesson 07) use prepare after this lesson, but not before?</summary>
Before, prepare was compiled only into the program. Now it's in a library that any program can link to.
</details>

<details><summary>2. A function is declared in a header, but you forgot to list its source in <code>add_library</code>. Which step fails, and with what kind of error?</summary>
Linking (lesson 01): compiling works because the declaration is visible, but no definition exists anywhere, so the error is <code>undefined symbol</code>.
</details>

<details><summary>3. (From lesson 05) Why does select take the table as a <code>const</code> reference?</summary>
It only reads: the reference avoids a copy, and <code>const</code> forbids accidental changes.
</details>

## Pitfalls
Mistakes made while building this lesson.

| Symptom | Cause | Fix |
|---|---|---|
| CMake: `add_executable cannot create target "mini-db" because another target with the same name already exists` | one `add_executable` call per source file | one target = one call, with every source listed in it |
| the build "works", but later the linker reports `undefined symbol` | extra sources were removed from CMake instead of being added to the one call, so their bodies are never compiled | list every source of the target by name |
| the editor says `no suitable user-defined conversion from "PrepareResult" to "PrepareResult"` | the header was pasted twice into one file (no guard yet), so the editor sees two different types with the same name | include guards (Step 4) |
| `minidb::Result func(…)` in a source compiles, but the declared function has no body | only the return type was qualified, so it defined a **new** function outside the namespace | wrap the source's contents in the same `namespace minidb { … }` as the header |
| a call without `minidb::` in `main` still compiles | argument-dependent lookup: the compiler also searches the namespaces of the arguments' types | write `minidb::` anyway, so the call doesn't depend on its argument types |
| CMake: `Cannot find source file: PUBLIC` | `PUBLIC` was written inside `add_library`, which only takes a name and sources | `PUBLIC` belongs to `target_include_directories` |

## Q&A
Questions asked while building this lesson.

**In what order should the `#include` lines go?** The lesson leaves it to you, but this project follows the LLVM order ([LLVM: *#include Style*](https://llvm.org/docs/CodingStandards.html#include-style)):
1. the file's **own header** (in `table.cpp`: `"minidb/table.hpp"`). *Why:* if that header forgot an include, this file fails to compile right away, so the mistake gets caught (Core Guidelines SF.5).
2. other **project headers** (`"minidb/..."`).
3. **standard library** headers (`<...>`).

Put one blank line between groups and sort each group alphabetically. *Why:* duplicates are easy to spot and merges don't fight over the order.

## Compare with the reference code
```sh
git diff lesson-05-in-memory-table..lesson-06-library
```

## Go deeper (optional)
- [cppreference: `#include` and the preprocessor](https://en.cppreference.com/w/cpp/preprocessor/include)
- [cppreference: namespaces](https://en.cppreference.com/w/cpp/language/namespace)
- [Core Guidelines: SF, source files](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#sf-source-files)
- [CMake: `add_library`](https://cmake.org/cmake/help/latest/command/add_library.html) · [`target_link_libraries`](https://cmake.org/cmake/help/latest/command/target_link_libraries.html) · [`target_include_directories`](https://cmake.org/cmake/help/latest/command/target_include_directories.html)
