# 07. Tests

> Lesson v1 (draft, 2026-12-02): written ahead. Re-checked against the real code at the previous lesson's tag before you start it.

## What you'll build
The database behaves exactly as in lesson 06. What's new is one command that checks all of it, in two builds:
```
$ ctest --test-dir build --output-on-failure
...
100% tests passed, 0 tests failed out of 26
$ ctest --test-dir build-asan --output-on-failure
...
100% tests passed, 0 tests failed out of 26
```
**New in this lesson:** GoogleTest (including fetching it with CMake) · CTest · sanitizers (ASan + UBSan) · *clean-up tools:* warning flags in one place, extra warning flags, clang-format

The output-stream parameter in Step 3 is the output twin of lesson 04's string stream, so it isn't counted as a new idea.

| Word | Means |
|---|---|
| **test** | a small program that runs your code with a fixed input and checks the result. It passes or fails, with no human reading the output |
| **edge case** | an input at the edge of what's allowed: the longest name that's still accepted, the first one that isn't, an empty line |
| **golden transcript** | a recorded session (input + exact output) that a human checked once. From then on, the program's output must match it byte for byte |
| **release** | a version of the project that's finished enough to stop at, with a tag (`v0.1`) and a short note on what works |

The Clean up applies two new rules (15: every behavior has a test; 16: the tools are the judges) and adds three tools. Knowing that now, write the tests so they never depend on how the code is laid out.

## Where this fits
```
REPL              read input, handle .meta-commands   ← 01–02 ✅
Parser            text → statement + checked row      ← 03–04 ✅
Executor, Table   insert into / scan the table        ← 05 ✅
Library           minidb_core + the program mini-db   ← 06 ✅
Tests             check everything above, by machine  ← you are here
```

## How the pieces connect (end of this lesson)
```
minidb_tests (test program) ──uses──▶ minidb_core ◀──uses── mini-db (program)
   unit tests: call prepare and execute directly            ▲
                                                            │ runs it
transcript tests: feed tests/e2e/<case>.in to mini-db ──────┘ and compare its output with <case>.expected

execute_statement ── writes select's rows into the stream it's given:
                     main gives std::cout (the screen), a test gives a string stream (a string)

ctest ── runs both kinds of test, in build/ (normal) and in build-asan/ (with sanitizers)
```

---

## Step 1: The first test

**Try this first:** change `max_username_length` to `31`, rebuild, and run lesson 05's transcript. Everything looks fine. Only a 32-character username (lesson 04's Done when) shows the bug, and only if you remember to type it. Change it back.

### Know
**GoogleTest** (*Google Test*, often written *gtest*) is the most widely used C++ test library. A test file looks like this (testing lesson 06's `geo::area`):
```cpp
// tests/area_test.cpp
#include "geo/area.hpp"

#include <gtest/gtest.h>

TEST(Area, MultipliesWidthByHeight) {
    EXPECT_EQ(geo::area(3, 4), 12);
}

TEST(Area, ZeroWidthGivesZero) {
    EXPECT_EQ(geo::area(0, 4), 0);
}
```
| Name | Means |
|---|---|
| `TEST(Suite, Name)` | defines one test. The **suite** groups related tests, and the name says what the test checks. It's a **macro** (lesson 06), which is why it's in capitals: it expands into a function that GoogleTest finds and runs |
| `EXPECT_EQ(a, b)` | *expect equal*: if `a != b`, the test fails, prints both values, and **keeps going** |
| `ASSERT_EQ(a, b)` | *assert equal*: the same, but it **stops** the test at once. Use it when the checks after it make no sense if it fails (no point checking a row's fields if the outcome isn't `Success`) |
| `GTest::gtest_main` | the CMake target with GoogleTest **plus a ready-made `main`** that runs every test. A test file has no `main` of its own |

- Suite and test names are `PascalCase` with **no underscores**. *Why:* GoogleTest joins them with `_` internally, so `A_B` + `C` and `A` + `B_C` could collide.
- `<gtest/gtest.h>` is in angle brackets because it isn't your project's header. It sorts with the standard headers, after your own (the include order from lesson 06's Q&A).
- When a check fails, GoogleTest prints the values. An `enum class` value shows as its number, so `<00-00 00-00>` means the first option.

**Fetching GoogleTest.** It isn't part of the compiler, so CMake downloads it the first time you configure (that needs an internet connection) and builds it with your project:

| CMake command | What it's for |
|---|---|
| `include(FetchContent)` | loads CMake's module for downloading dependencies (*fetch content*) |
| `FetchContent_Declare(<name> GIT_REPOSITORY <url> GIT_TAG <tag> GIT_SHALLOW TRUE)` | names a dependency and where it comes from. `GIT_TAG` pins one exact release, so every build uses the same code. `GIT_SHALLOW TRUE` downloads only that version, not the whole history |
| `FetchContent_MakeAvailable(<name>)` | downloads it (once) and adds its targets, such as `GTest::gtest_main`, to your build |

Run the test program directly, and it reports every test:
```
[==========] Running 2 tests from 1 test suite.
...
[  PASSED  ] 2 tests.
```

### Do
**Fixed:**
- A new folder `tests/` and a test file `tests/statement_test.cpp`. *Why:* one test file per module, named after it, so you know where a test lives.
- In `CMakeLists.txt`, **after** the program's lines, a testing block in this order:
  1. GoogleTest, fetched with the name `googletest` from `https://github.com/google/googletest.git`, tag **`v1.18.0`** (the newest release, from August 2026), shallow;
  2. the test program **`minidb_tests`**, built from the test files, listed by name;
  3. its warning flags (the same four as the other targets);
  4. the test program uses `minidb_core` and `GTest::gtest_main`, both `PRIVATE`.

  *Why after the program:* the test block uses targets that must already exist, and all test-only lines stay together.
- The first test: suite `PrepareStatement`, name `SelectSucceeds`: preparing `select` gives outcome `Success` and statement type `Select`.
- Tests include only your `minidb/*.hpp` headers, standard headers and `<gtest/gtest.h>`. They sit **outside** `namespace minidb` and write `minidb::` (still no `using namespace`).

**Known simplification:** the four warning flags now appear **three** times. The Clean up puts them in one place.

**Left to you:** whether you check with `EXPECT_EQ` or `ASSERT_EQ`, following the rule in the Know box.

<details><summary>Hint 1</summary>The test program needs the library's headers. Which keyword from lesson 06 already passes the include folder on to every target that uses the library?</details>
<details><summary>Hint 2</summary>The test only calls one function and looks at two members of what it gets back.</details>

✅ `./build/minidb_tests` ends with `[  PASSED  ] 1 test.`

---

## Step 2: The prepare case table

### Know
**Edge cases sit on both sides of every limit.** For a limit of 32: test 32 (the last accepted value) **and** 33 (the first rejected one). A bug in `<` versus `<=` shows up only there.

**State the expected values literally.** A test writes `32`, not `max_username_length`. *Why:* a test that reads the constant agrees with **any** value of it, so it could never catch the Try-this-first bug. The test is a second, independent statement of the schema (rule 15).

**A string of repeated characters:** `std::string(5, 'x')` is `"xxxxx"`. The parentheses mean *count, then character*, just like `std::vector<int>(3, 0)` in lesson 05.

### Do
**Fixed:** these tests, with exactly these names. They're lesson 04's and 02's *Done when* lines, one test each:

| Test (suite `PrepareStatement`, file `statement_test.cpp`) | Input line | Expected |
|---|---|---|
| `SelectSucceeds` (Step 1) | `select` | `Success`, type `Select` |
| `InsertSucceedsAndFillsRow` | `insert 1 alice alice@example.com` | `Success`, type `Insert`, row `1`, `alice`, `alice@example.com` (this is also the id-1 edge) |
| `EmptyLineIsUnrecognized` | (an empty line) | `Unrecognized` |
| `UnknownKeywordIsUnrecognized` | `insertx 1 a b` | `Unrecognized` |
| `SelectWithExtraWordIsUnrecognized` | `select x` | `Unrecognized` |
| `MissingValueIsSyntaxError` | `insert 2 bob` | `SyntaxError` |
| `ExtraWordIsSyntaxError` | `insert 1 a b c` | `SyntaxError` |
| `NonNumericIdIsSyntaxError` | `insert abc a b` | `SyntaxError` |
| `SyntaxCheckComesBeforeValueCheck` | `insert -1 a b c` | `SyntaxError` |
| `IdZeroIsNotPositive` | `insert 0 a b` | `IdNotPositive` |
| `NegativeIdIsNotPositive` | `insert -1 a b` | `IdNotPositive` |
| `MaxIdIsAccepted` | `insert 4294967295 a b` | `Success`, row id `4294967295` |
| `IdAboveMaxIsSyntaxError` | `insert 4294967296 a b` | `SyntaxError` |
| `UsernameAtLimitIsAccepted` | `insert 1`, a space, 32 × `u`, a space, `e` | `Success`, and the username has 32 characters |
| `UsernameOverLimitIsTooLong` | the same with 33 × `u` | `StringTooLong` |
| `EmailAtLimitIsAccepted` | `insert 1 u`, a space, 255 × `e` | `Success`, and the email has 255 characters |
| `EmailOverLimitIsTooLong` | the same with 256 × `e` | `StringTooLong` |

| Test (suite `MetaCommand`, new file `tests/meta_command_test.cpp`) | Input | Expected |
|---|---|---|
| `ExitIsRecognized` | `.exit` | `Exit` |
| `UnknownCommandIsUnrecognized` | `.foo` | `Unrecognized` |

Add the new file to `minidb_tests`.

**Left to you:** the order of the tests in a file, and any helper in a test file (it goes in an unnamed namespace, rule 14).

<details><summary>Hint</summary>Build the long lines by joining pieces: the start of the line, a repeated-character string, the rest of the line. <code>+</code> joins strings.</details>

✅ `./build/minidb_tests` ends with `[  PASSED  ] 19 tests.` · with `max_username_length` set to `31`, `PrepareStatement.UsernameAtLimitIsAccepted` fails (then change it back)

---

## Step 3: Output a test can read

**Try this first:** start writing the test `ExecuteStatement.SelectPrintsRowsInInsertOrder`: insert two rows, then select. Run `./build/minidb_tests`. The rows appear in the terminal **between** GoogleTest's lines, and nothing in the test can look at them. `execute_select` writes straight to `std::cout`, the screen. You can't test what goes straight to the screen.

### Know
**`std::ostream`** (*output stream*) is the general type for "somewhere you can write characters to". `std::cout` is one. **`std::ostringstream`** (*output string stream*, `#include <sstream>`) is another: it collects what you write into a string, and `.str()` gives you that string. A parameter of type `std::ostream&` accepts **either**:
```cpp
void print_receipt(std::ostream& out, int total) {
    out << "Total: " << total << '\n';
}

print_receipt(std::cout, 12);        // shows "Total: 12" on the screen

std::ostringstream text;
print_receipt(text, 12);
text.str();                          // "Total: 12\n", ready to compare
```
- *Why `&` and not `const&`:* writing changes the stream (Core Guidelines **F.17**: *For "in-out" parameters, pass by reference to non-`const`*). A stream also can't be copied, so a plain value parameter doesn't compile.
- `#include <ostream>` gives `std::ostream`, without the screen's `std::cout`.
- **`std::to_string(42)`** gives the text `"42"`, handy for building rows in a loop.

### Do
**Fixed:**
- `execute_statement` gets a third parameter, **last**: the output stream, as `std::ostream&`. It passes the stream on to `execute_select`, which writes the rows there instead of to `std::cout`. *Why last:* the existing parameters keep their places, and tests depend on this order.
- `execute_insert` doesn't get the stream. *Why:* it prints nothing, and a parameter it never uses is a warning, so with `-Werror` the build fails.
- `main` passes `std::cout`. Nothing else in `main` changes: it still prints `Executed.` and every message itself.
- `table.cpp` no longer uses `std::cout`. Check its includes against rule 10.
- A new file `tests/table_test.cpp`, added to `minidb_tests`, with these tests:

| Test (suite `ExecuteStatement`) | Does | Expected |
|---|---|---|
| `SelectOnEmptyTablePrintsNothing` | select on a new table | the output is empty |
| `InsertPrintsNothing` | one insert | the output is empty |
| `SelectPrintsRowsInInsertOrder` | insert `1, alice, alice@example.com` and `2, bob, bob@example.com`, then select | the output is exactly `(1, alice, alice@example.com)⏎(2, bob, bob@example.com)⏎` (⏎ = a line break, `'\n'`) |
| `ThousandInsertsAreAllSelected` | insert ids 1 to 1000, username `user<id>`, email `user<id>@x.com`, then select | exactly 1000 lines; the first is `(1, user1, user1@x.com)`, the last `(1000, user1000, user1000@x.com)` |

- Table tests build their statements directly with `{}` (lesson 03), not through prepare. *Why:* a table test should fail only when the table is wrong.
- Tests reach the table **only** through `execute_statement` and its output, never through `rows`. *Why:* lessons 09 and 10 change what's inside `Table`, and these tests must keep passing unchanged.

**Left to you:** the parameter's name, the order of `execute_select`'s parameters (it's private to `table.cpp`), and how a test counts lines.

<details><summary>Hint 1</summary>Counting lines needs nothing new: lesson 04's string stream can read the output back, and lesson 01's line-by-line loop counts it.</details>
<details><summary>Hint 2</summary>The tests in Step 3 never print. If you see a row in the terminal while the tests run, some output still goes to <code>std::cout</code>.</details>

✅ `./build/minidb_tests` ends with `[  PASSED  ] 23 tests.` and prints no row: `./build/minidb_tests | grep -c '@'` prints `0` · the lesson 05 transcript gives the same output as before

---

## Step 4: CTest and golden transcripts

**Try this first:** change `Executed.` in `apps/main.cpp` to `Done.` and run `./build/minidb_tests`. All 23 tests pass. The messages live in `main`, which no unit test calls. Change it back.

### Know
**CTest** is CMake's test runner (the *C* is from CMake). It runs every registered test, whatever kind it is, and reports one summary.

| CMake command | What it's for |
|---|---|
| `enable_testing()` | turns on CTest for the project. It comes before any test is registered |
| `include(GoogleTest)` | loads CMake's helpers for GoogleTest |
| `gtest_discover_tests(<target>)` | after each build, asks the test program which tests it has and registers each `Suite.Name` as one CTest test |
| `add_test(NAME <name> COMMAND <command…> WORKING_DIRECTORY <folder>)` | registers **any** command as a test. It passes when the command's exit code is `0` (lesson 01) |

| In an `add_test` line | Means |
|---|---|
| `$<TARGET_FILE:mini-db>` | a **generator expression**: CMake replaces it with the full path of the built program (a different path in `build/` and `build-asan/`) |
| `${CMAKE_CURRENT_SOURCE_DIR}` | `${…}` reads a CMake variable. This one is the folder of the current `CMakeLists.txt` |
| `\"` | a quote character inside a quoted CMake argument. Quote the program's path, because a path may contain spaces |

| Shell piece | Means |
|---|---|
| `sh -c "<line>"` | runs one line in the standard shell (`sh` = *shell*), so a test can use `<` and `\|` |
| `program < file` | **input redirection**: the program reads the file as if you typed it |
| `program > file` | **output redirection**: what the program prints goes into the file |
| `diff - file` | `diff` (*difference*) compares two texts line by line. `-` means "the first text comes from the pipe". Equal → prints nothing, exit code `0`. Different → prints the differing lines, exit code `1` |

A pipe's exit code is the last command's, here `diff`'s. If the program crashes, its output stops early, so `diff` fails too.

**Run all tests:** `ctest --test-dir build --output-on-failure`. `--test-dir` says which build folder; `--output-on-failure` shows a failing test's output (GoogleTest's message or `diff`'s lines).

### Do
Five small sub-steps, each with its own check. The idea behind them: **get the command working in the terminal first, then hand it to CMake.**

#### 4a. Hook GoogleTest into CTest
**Fixed:** the testing block starts with `enable_testing()`, before `add_executable(minidb_tests …)`. After the test program's lines come `include(GoogleTest)`, then `gtest_discover_tests(minidb_tests)`.

✅ Rebuild, then `ctest --test-dir build` ends with `100% tests passed, 0 tests failed out of 23`

#### 4b. One transcript, recorded by hand
**Fixed:** a folder `tests/e2e/` (*end to end*: the whole program, from typed input to printed output). Each case is a pair of files: `<case>.in` (the input, written by hand, ending with a line break like any text file) and `<case>.expected` (the exact output). The first case is **`empty_table`**: its `.in` holds the single line `select`, and no `.exit`, so input simply ends (like Ctrl-D, lesson 01).

Record `empty_table.expected` in the terminal: run the program with `empty_table.in` as its input (`<`) and its output redirected into `empty_table.expected` (`>`). *Why record instead of typing it:* typing easily adds a final line break that the program never prints.

✅ `cat tests/e2e/empty_table.expected` shows exactly:
```
db > Executed.
db > 
```
Piped input isn't shown on the screen, so each prompt is followed directly by the answer, and the file ends right after the last `db > `, **with no line break**: `tail -c 1 tests/e2e/empty_table.expected | od -c` shows a space, not `\n` (`tail -c 1` = the last byte; `od -c` shows each byte as a character).

#### 4c. Compare by hand
Still in the terminal: run the program with `empty_table.in` as its input, piped (`|`) into `diff - tests/e2e/empty_table.expected`.

✅ It prints nothing, and `echo $?` right after it prints `0` (`$?` = the exit code of the last command)

#### 4d. Hand the command to CMake
**Fixed:** one `add_test` named **`e2e.empty_table`**, at the end of the testing block. Its command is exactly the line from 4c, with three changes:

| Change | Why |
|---|---|
| the whole line goes inside `sh -c "…"` | CTest starts programs directly, without a shell, and only a shell understands `<` and `\|` |
| `./build/mini-db` becomes `$<TARGET_FILE:mini-db>`, wrapped in `\"…\"` | the program lives somewhere else in each build folder (`build/`, `build-asan/`), and the escaped quotes keep a path with spaces in it as one word. `mini-db` after the colon is the target's name from its `add_executable` line |
| `WORKING_DIRECTORY` is `${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e`, and the file names lose their folder | the test runs inside that folder, so `empty_table.in` is found as it is |

<details><summary>Hint</summary>CMake writes the finished command into <code>build/CTestTestfile.cmake</code>. Open it and find <code>e2e.empty_table</code>: it should be your line from 4c, with the full path of the program filled in. If the path is empty or wrong, look at the generator expression.</details>

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 24`

#### 4e. The other two cases
Repeat 4b–4d for these two. Record each `.expected` file, then check it against the block below, line by line.

**`insert_and_select`**: `.in` is lesson 05's four input lines (two inserts, `select`, `.exit`). `.expected`:
```
db > Executed.
db > Executed.
db > (1, alice, alice@example.com)
(2, bob, bob@example.com)
Executed.
db > 
```
**`errors`**: `.in` is these seven lines; the sixth is empty, and the long name is 33 `a`s:
```
.foo
insert -1 bob bob@example.com
insert 2 bob
insert 3 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa carol@example.com
select x

.exit
```
`.expected`:
```
db > Unrecognized command '.foo'.
db > ID must be positive.
db > Syntax error. Could not parse statement.
db > String is too long.
db > Unrecognized keyword at start of 'select x'.
db > Unrecognized keyword at start of ''.
db > 
```

**Left to you:** the order of the three `add_test` lines.

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 26` · with `Executed.` changed to `Done.`, `e2e.empty_table` and `e2e.insert_and_select` fail (then change it back)

---

## Step 5: Sanitizers

**Try this first:** in a scratch folder outside the project, save this as `toy.cpp`:
```cpp
#include <iostream>
#include <vector>

int main() {
    std::vector<int> scores{7};
    std::cout << scores[3] << '\n';     // only one element exists
}
```
Build and run it with `c++ -std=c++20 -g toy.cpp -o toy && ./toy; echo $?`. It prints some number and exit code `0`. Now build it with `-fsanitize=address,undefined` added and run it again: it stops with `ERROR: AddressSanitizer: heap-buffer-overflow`, plus the line `toy.cpp:6`.

### Know
**Undefined behavior** (UB) is what the C++ standard calls code whose result it doesn't define, such as reading past the end of a vector with `[]`. The program may crash, print garbage, or seem to work today and break tomorrow. Nothing warns you.

A **sanitizer** is a compiler option that adds checks to the program. It stops at the first error and reports where it happened:

| Sanitizer | Catches |
|---|---|
| **ASan** (*AddressSanitizer*) | memory errors: reading or writing outside an object, using memory after it was freed |
| **UBSan** (*UndefinedBehaviorSanitizer*) | other undefined behavior, such as a signed number overflowing |

| Flag | Means |
|---|---|
| `-fsanitize=address,undefined` | turn on both (`-f` = a compiler feature) |
| `-fno-omit-frame-pointer` | keep what's needed for a readable report of which function called which |
| `-fno-sanitize-recover=all` | stop at the first UBSan error. *Why:* by default UBSan prints a warning and carries on with exit code `0`, so a test would still pass |

- `CMAKE_CXX_FLAGS` is a CMake variable with flags for **every** C++ compile and link, GoogleTest included. *Why every target:* the sanitizer must be in all the code that runs.
- A sanitized program runs about **2× slower**. *Why a second build folder:* the normal build stays fast, and the sanitized one runs the same tests.
- On macOS, ASan doesn't detect memory leaks (memory never freed). It does everything else in the table above.

This is Core Guidelines **P.12**: *Use supporting tools as appropriate*.

### Do
**Fixed:** a second build folder, **`build-asan`**, configured once with exactly this command:
```sh
cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all"
```
(`\` at the end of a line continues the command on the next line.) Then build it and run `ctest` in it, the same way as in `build/`. `CMakeLists.txt` doesn't change. The flags live in that folder's settings.

✅ `ctest --test-dir build-asan --output-on-failure` ends with `100% tests passed, 0 tests failed out of 26`

---

## Clean up
No new behavior. Every test stays green in both folders, and the program prints exactly the same. Check all code, including the tests, against the [clean-code rules](clean-code.md) 1–16. Rules 15 and 16 are new.

### Know
**A target that only carries settings.** `add_library(<name> INTERFACE)` makes a library with **no source files**. `target_compile_options(<name> INTERFACE <flags…>)` gives it flags. `INTERFACE` means the flags are for every target that **uses** it, not for itself. Every target that links it gets the flags, so they're written once.

**Extra warning flags.** Each one turns a rule you already follow into a compiler check:

| Flag | Warns when | Rule |
|---|---|---|
| `-Wshadow` | an inner name hides an outer one with the same name | Core Guidelines **ES.12**: *Do not reuse names in nested scopes* |
| `-Wconversion` | a conversion could lose data (a big number into a small type) | rule 9 · ES.46 |
| `-Wsign-conversion` | a conversion could flip a sign (negative into unsigned) | rule 9 · ES.46 |
| `-Wold-style-cast` | a C-style `(int)x` cast is used instead of `static_cast` | rule 9 · ES.49 |
| `-Wimplicit-fallthrough` | a `case` runs on into the next one because its `break` is missing | ES.78 |

`-W` = *warning*. With `-Werror`, each warning stops the build.

**clang-format** (from the Clang project) rewrites your files into one consistent layout, so layout is never discussed again. It reads its settings from a file named `.clang-format` in the project folder, one `key: value` per line:

| Key | Value | Means |
|---|---|---|
| `BasedOnStyle` | `LLVM` | start from the LLVM project's style |
| `IndentWidth` | `4` | indent by 4 spaces |
| `ColumnLimit` | `100` | wrap lines longer than 100 characters |
| `PointerAlignment` | `Left` | `const T& x`: the `&` sits next to the type, as the lessons write it |
| `IndentCaseLabels` | `true` | `case` lines are indented inside a `switch` |

- `clang-format -i <files>` rewrites the files in place (`-i` = *in place*).
- `clang-format --dry-run --Werror <files>` changes nothing and reports every line that isn't formatted, with exit code `1`.
- It sorts the includes **within** each group, but keeps the groups you made. So the group order is still yours to keep: the file's own header, then project headers, then angle-bracket headers (standard library, and `<gtest/gtest.h>` in tests), one blank line between groups.
- Expect it to join short functions onto one line and move every `&` next to the type. That's the style now. Accept it.
- Installing it: macOS `brew install clang-format`; Debian or Ubuntu `sudo apt install clang-format`.

### Do
| Rule | Do exactly this |
|---|---|
| 16: warning flags in one place | an `INTERFACE` library **`minidb_warnings`** holds the flags. It comes **right after** the C++ standard settings, before every other target. `minidb_core`, `mini-db` and `minidb_tests` each use it, `PRIVATE`, and their own `target_compile_options` lines are gone. *Why `PRIVATE`:* the flags are for building your code, not for whoever uses your library |
| 16: extra warnings | `minidb_warnings` holds the four old flags plus the five above, nine in all. Fix every warning they report the way rule 9 says |
| 16: formatted by the tool | a `.clang-format` file in the project folder with exactly the five keys above. Then format every `.hpp` and `.cpp` file once, and check that nothing is left |
| 15: tests | every test from Steps 1–4 exists under its fixed name, and states its expected values literally |

**Left to you:** whether your editor formats on save. (In Visual Studio Code, the clangd extension can do it.)

✅ Same output as before the clean-up · `ctest` green in both folders · `grep -c -- '-Wall' CMakeLists.txt` prints `1` (`--` tells `grep` that `-Wall` is the text to search for, not an option)

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings with all nine flags:
  ```sh
  rm -rf build && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build
  ```
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 26`
- [ ] the same in `build-asan/` (Step 5's configure command, then build): the same last line
- [ ] setting `max_username_length` to `31` makes `PrepareStatement.UsernameAtLimitIsAccepted` fail, and changing `Executed.` to `Done.` makes `e2e.empty_table` and `e2e.insert_and_select` fail (then undo both)
- [ ] `./build/minidb_tests | grep -c '@'` prints `0`: no test prints
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] `grep -c -- '-Wall' CMakeLists.txt` prints `1`
- [ ] every test file includes only `minidb/*.hpp`, standard headers and `<gtest/gtest.h>`: `grep -h '#include "' tests/*.cpp` shows only `"minidb/…"` lines
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–16 hold

## Release v0.1
With every box above ticked, v0.1 is done: a tested in-memory database. It gets the tag `v0.1` and this release note:

> **v0.1: a tested in-memory database.** `insert <id> <username> <email>` and `select` on one in-memory table, with checked input and exact error messages. The code is a library (`minidb_core`) plus a thin program (`mini-db`). 26 automated tests (GoogleTest unit tests and golden transcripts) pass in a normal build and under AddressSanitizer + UndefinedBehaviorSanitizer. Data still disappears when the program ends; v0.2 stores it on disk.

This is a natural place to stop. v0.2 starts with lesson 08.

## Check yourself
Answer before opening.

<details><summary>1. A test writes <code>max_username_length</code> instead of <code>32</code>. Why can't it catch a wrong limit?</summary>
It reads the same constant as the code. Whatever value the constant has, the code and the test agree, so the test always passes.
</details>

<details><summary>2. Why can a unit test check select's rows after this lesson, but not before?</summary>
Before, select wrote straight to <code>std::cout</code>, the screen. Now it writes to the stream it's given, and a test gives it a string stream it can read back.
</details>

<details><summary>3. Without <code>-fno-sanitize-recover=all</code>, a test with a signed overflow still passes. Why?</summary>
UBSan then only prints a warning and carries on. The program ends with exit code 0, and the test's checks still hold.
</details>

<details><summary>4. (From lesson 06) Why can tests call <code>prepare_statement</code> but not <code>prepare_insert</code>?</summary>
<code>prepare_insert</code> is in an unnamed namespace in <code>statement.cpp</code>, so only that file can see it. The tests reach it through <code>prepare_statement</code>.
</details>

## Q&A
Questions asked while building this lesson.

<details><summary>When do I use <code>ASSERT_…</code> and when <code>EXPECT_…</code>?</summary>
<code>ASSERT</code> is a gate: when it fails, the test stops right there. Use it for what the next lines depend on, such as "the outcome is a success" before reading the statement, or "there are 1000 lines" before reading line 1000. <code>EXPECT</code> records a failure and carries on, so one run reports every wrong field at once. Use it for the checks that follow the gate.
</details>

<details><summary>Why does a transcript test need <code>sh -c</code>?</summary>
CTest starts a program directly, without a shell. <code>&lt;</code> and <code>|</code> are shell features, so without a shell they would reach <code>mini-db</code> as plain text. <code>sh -c "&lt;line&gt;"</code> (<code>-c</code> = <i>command</i>) starts a shell that runs exactly that line and then quits.
</details>

<details><summary>Why does <code>e2e.errors</code> pass when every line in it is an error?</summary>
A transcript test doesn't ask "did everything succeed?" but "did the program print exactly this?" The expected output of <code>errors</code> <i>is</i> the error messages. The REPL loop prints the message for a bad line and reads the next one, so every line of the <code>.in</code> file gets its answer. The test fails if a message changes, a bad line is accepted, or the program crashes and its output stops early.
</details>

## Compare with the reference code
```sh
git diff lesson-06-library..lesson-07-tests
```

## Go deeper (optional)
- [GoogleTest primer](https://google.github.io/googletest/primer.html): assertions, test names, `EXPECT` vs `ASSERT`
- [GoogleTest CMake quickstart](https://google.github.io/googletest/quickstart-cmake.html)
- [CMake: `FetchContent`](https://cmake.org/cmake/help/latest/module/FetchContent.html) · [`GoogleTest` module](https://cmake.org/cmake/help/latest/module/GoogleTest.html) · [`add_test`](https://cmake.org/cmake/help/latest/command/add_test.html)
- [Clang: AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html) · [UndefinedBehaviorSanitizer](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html)
- [clang-format style options](https://clang.llvm.org/docs/ClangFormatStyleOptions.html)

---
**Version 1.1 (2026-12-05).** Step 4 is split into sub-steps 4a–4e, each with its own check. What gets built is unchanged.
