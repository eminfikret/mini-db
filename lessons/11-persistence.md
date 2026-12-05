# 11. Persistence

> Lesson v1 (draft, 2026-12-05): written ahead. Re-checked against the real code at the previous lesson's tag before you start it.

## What you'll build
The program now takes the name of a database file, and the rows are still there after a restart (they're saved on `.exit`):
```
$ ./build/mini-db test.db
db > insert 1 alice alice@example.com
Executed.
db > .exit
$ ./build/mini-db test.db
db > select
(1, alice, alice@example.com)
Executed.
db > .exit
$ ./build/mini-db
Usage: mini-db <database file>
$ ./build/mini-db tests
Error: cannot open 'tests': Is a directory
```
`ctest` ends with `100% tests passed out of 42`.

**New in this lesson:** program arguments (`argc`/`argv`) · file descriptors and the POSIX calls that use them · exceptions (`throw`, `try`/`catch`) · *small tools:* `std::cerr`, the global `::`, and for tests `testing::TempDir` + `std::filesystem::remove` + `EXPECT_THROW`

| Word | Means |
|---|---|
| **durability** | the promise that saved data survives the program ending and a restart |
| **database file** | the one file that holds the whole database |
| **environment failure** | something outside the program goes wrong: the file can't be opened, the disk is full, the file is damaged. Not a typo by the user |
| **damaged file** | a database file whose size this program could never have written |

This is durability version 0: pages are read when the database opens and written when it closes. The Clean up adds rule 20 (failures of the environment are exceptions, caught once, in `main`).

## Where this fits
```
REPL, Parser, Executor   text → statement → run it            ← 01–07 ✅
Row format               Row ⇄ 293 bytes                      ← 08 ✅
Table                    rows in pages, behind an interface    ← 09–10 ✅
File                     page N at byte N × 4096               ← you are here
Pager                    only the pages needed, closed safely  ← 12–14
```

## How the pieces connect (end of this lesson)
```
main          checks the argument · one try/catch around run_session · prints "Error: …" to std::cerr
run_session   the REPL loop, moved out of main · on .exit: closes the table
Table         constructor(path, page limit): opens its File, reads every page
              close: writes every page, syncs, closes the File
File          one open file: size · read_at · write_at · sync · close   ← the only code that talks to the OS
              throws std::system_error when a call fails
OS            open · fstat · pread · pwrite · fsync · close

test.db       │ page 0 │ page 1 │ … │ last page, up to its last row │
              0        4096     8192
```

---

## Step 1: A file you can read and write

**Try this first:** in a scratch folder outside the project, save this as `toy.cpp`:
```cpp
#include <fcntl.h>
#include <iostream>
#include <unistd.h>

int main() {
    const int fd = ::open("/", O_RDWR);         // "/" is a folder: it can't be opened for writing
    const char letter{'x'};
    std::cout << fd << ' ' << ::write(fd, &letter, 1) << '\n';
}
```
Build and run it with `c++ -std=c++20 toy.cpp -o toy && ./toy; echo $?`. It prints `-1 -1` and exit code `0` (`write` is the Know box's `pwrite` without the offset). The open failed, the write failed, and the program carried on as if nothing happened. The operating system reports a failure only as a returned number, and nothing makes you look at it.

### Know
**POSIX** (*Portable Operating System Interface*, the X from Unix) is the standard set of functions that macOS and Linux (and WSL on Windows) give programs for files, folders and more. Each call asks the **operating system** (OS) to do something for the program: a **system call**.

**A file descriptor** is a small whole number (an `int`) that the OS hands out when it opens a file: your ticket for that open file. Every later call names the file by this number. `-1` is never a ticket: it means the call failed.

| Call | Header (name means) | Does | Success | Failure |
|---|---|---|---|---|
| `::open(path, flags, mode)` | `<fcntl.h>` (*file control*) | opens a file | a file descriptor | `-1` |
| `::fstat(fd, &info)` | `<sys/stat.h>` (*file status*) | fills `info`, a `struct stat`, with facts about the file. `info.st_size` is its size in bytes | `0` | `-1` |
| `::pread(fd, address, count, offset)` | `<unistd.h>` (*Unix standard*) | *positioned read*: copies `count` bytes, starting at byte `offset` of the file, to `address` | the number of bytes read | `-1` |
| `::pwrite(fd, address, count, offset)` | `<unistd.h>` | *positioned write*: copies `count` bytes from `address` into the file, starting at byte `offset` | the number of bytes written | `-1` |
| `::fsync(fd)` | `<unistd.h>` | *file synchronize*: waits until everything written to the file is on the disk | `0` | `-1` |
| `::close(fd)` | `<unistd.h>` | closes the file and gives the number back to the OS | `0` | `-1` |

- `open`'s **flags**: `O_RDWR` = *open for reading and writing*, `O_CREAT` = *create the file if it doesn't exist*. `|` joins two options into one value.
- `open`'s **mode** is used only when the file is created. It says who may do what with it: `0644` = you may read and write, everyone else may only read. A number that starts with `0` is in octal (base 8), the way file permissions are written.
- `open` wants the path as a *C string* (the characters followed by a zero byte). `.c_str()` gives a `std::string` in that form.
- `pread` and `pwrite` take the `.data()` and `.size()` of a span (lesson 08). They return a `ssize_t` (*signed size type*: a count, or `-1`), and the offset is an `off_t` (*offset type*). Both are signed and `std::size_t` isn't, so converting between them is a `static_cast` (rule 9). `-Wsign-conversion` stops the build otherwise.
- **Writing past the end** makes the file longer: 3 bytes written at offset 4096 of an empty file make it 4099 bytes long. The bytes in between read as zeros.
- **`errno`** (*error number*, `<cerrno>`): when a call fails, the OS stores the reason in this global variable, for example `EISDIR` (*is a directory*). Read it right after the failing call, before another call can overwrite it.

```cpp
const int fd = ::open("scores.bin", O_RDWR | O_CREAT, 0644);              // a file descriptor, or -1
const std::array<std::byte, 2> scores{std::byte{9}, std::byte{7}};
const ssize_t count = ::pwrite(fd, scores.data(), scores.size(), 100);    // 2, or -1
```

**Why `fsync`.** `pwrite` returns as soon as the OS has *copied* your bytes into its own memory, the **OS cache**. The OS writes them to the disk later, whenever it suits it. If the power goes out before that, they're gone, even though every call succeeded. `fsync` waits until they're really on the disk. `close` doesn't do that. (On macOS, the drive may still keep them a moment in its own cache. `fsync` is the portable call, and it's the one this project uses.)

**`::` with nothing in front** means the **global namespace**: the names that aren't inside any namespace, like every POSIX function. Inside a member function, a plain name means the class's own member first:
```cpp
void reset();                // a free function, in the global namespace

class Stopwatch {
  public:
    void reset();            // a member with the same name
};

void Stopwatch::reset() {
    reset();                 // ❌ Stopwatch::reset again, forever
    ::reset();               // ✅ the global one
}
```
Write every POSIX call with `::` in front. *Why:* the reader sees at once that it's the OS's function, and in a class with a member named `close`, a plain `close(fd_)` doesn't even compile: `too many arguments to function call, expected 0, have 1; did you mean '::close'?`

**Exceptions.** When a system call fails deep inside the program, none of the code near it can fix that: only `main` can tell the person and stop. And a constructor has no return value, so it can't return an outcome at all. An **exception** carries the failure up, past every caller, until some code catches it:
```cpp
void make_album() {
    if (::mkdir("photos", 0755) == -1) {          // creates a folder; -1 = failed
        throw std::system_error{errno, std::generic_category(), "cannot create 'photos'"};
    }
    // runs only if mkdir worked
}
```
- **`throw`** stops the function right there. Its caller stops too, and that one's caller, and so on, until a `catch` takes the exception (Step 4). Nothing after a `throw` runs.
- **`std::system_error`** (`<system_error>`) is the standard exception for a failed system call. It gets three things: the error number, `std::generic_category()` (which says "this number is an `errno` value", so the exception can look up the reason's text), and your text, naming what failed.
- **`std::runtime_error`** (`<stdexcept>`, *an error found while the program runs*) is the standard exception for any other environment failure. It gets only your text.
- Every exception has **`.what()`**: its message. For a `system_error` it's your text, `: `, then the OS's reason: `cannot create 'photos': File exists`.
- This is the project's error policy. A typo by the user is expected, so it's an **outcome value** (lessons 04–09). A failure of the environment is an **exception** (Core Guidelines **E.2**: *Throw an exception to signal that a function can't perform its assigned task*; **C.42**: *If a constructor cannot construct a valid object, throw an exception*).

**Testing with files.**

| Tool | Means |
|---|---|
| `testing::TempDir()` | GoogleTest's folder for temporary files, as a `std::string` that ends in `/` (usually `/tmp/`, or the folder named by the `TMPDIR` environment variable) |
| `std::filesystem::remove(path)` | deletes a file; if there's none, it does nothing. `<filesystem>` is the standard library's part for files and folders |
| `EXPECT_THROW(statement, Type)` | the test fails unless the statement throws an exception of that type |

`EXPECT_THROW` is a macro, and a macro splits its arguments at every comma that isn't inside `( )`. When the statement has a comma inside `{ }`, put an extra pair of parentheses around the statement. Without them: `too many arguments provided to function-like macro invocation`.

### Do
**Fixed:** a new header `include/minidb/file.hpp` and source file `src/file.cpp` (added to `minidb_core`), with one `class File` in `namespace minidb`. Its only data member is the file descriptor **`fd_`** (an `int`, private). Its public member functions:

| Member function | Gets | Returns | Does | `const`? |
|---|---|---|---|---|
| constructor, `explicit` | the path (`const std::string&`) | — | opens the file with `O_RDWR \| O_CREAT` and mode `0644`, in the member initializer list. If that fails, it throws `std::system_error` with the message `cannot open '<path>'` | — |
| **`size`** | nothing | `std::size_t`, `[[nodiscard]]` | the file's size in bytes, from `fstat` | yes |
| **`read_at`** | an offset (`std::size_t`) and a destination (`std::span<std::byte>`) | nothing | fills the whole destination from the file, starting at the offset | yes |
| **`write_at`** | an offset (`std::size_t`) and a source (`std::span<const std::byte>`) | nothing | writes the whole source into the file, starting at the offset | no |
| **`sync`** | nothing | nothing | `fsync` | no |
| **`close`** | nothing | nothing | closes the file | no |

- **Every** call's result is checked. A `-1` throws `std::system_error` with `errno`, `std::generic_category()` and a message that names what failed. *Why the open message is fixed:* Step 4's test looks for it.
- A read or write that moves fewer bytes than asked throws `std::runtime_error`. **Known simplification:** POSIX allows a call to move fewer bytes and leaves retrying the rest to the caller. For a file on a local disk that only happens when something is wrong (the disk is full, the file shrank), so this project treats it as a failure.
- `file.hpp` includes no POSIX header: the OS's names stay inside `file.cpp`. *Why:* the rest of the program sees a C++ class, never the OS.
- *Why `size` and `read_at` are `const`:* they don't change the `File` object; its descriptor stays the same (rule 19).
- **Known simplifications**, fixed right after this lesson: a `File` that's never closed keeps its descriptor until the program ends (lesson 12 closes it automatically), and a `File` can be copied, so two copies could close the same descriptor (lesson 13 forbids the copy).
- A new test file **`tests/file_test.cpp`**, added to `minidb_tests`. In its unnamed namespace, one helper, **`fresh_file_path`**: it gets a file name, puts `testing::TempDir()` in front of it, deletes any old file with that path, and returns the path. *Why delete first:* a file left over from the last run would change the result.

| Test (suite `File`) | Does | Expected |
|---|---|---|
| `ReadsBackWhatWasWritten` | on a fresh file, writes the 3 bytes `1`, `2`, `3` at offset 4096, then reads 3 bytes at offset 4096 | the bytes read equal the bytes written |
| `SizeEndsAtTheLastWrittenByte` | on a fresh file, checks the size, then writes the same 3 bytes at offset 4096 | size `0` before the write, `4099` after it |
| `OpeningADirectoryThrows` | opens `testing::TempDir()` itself, a folder | `std::system_error` |

Each test uses its own file name. *Why:* `ctest -j` runs several tests at the same time, and two tests on one file would disturb each other.

**Left to you:** the other exceptions' messages (each names what failed) and the file names in the tests. The six throws of `std::system_error` look alike, so a small helper for them in `file.cpp`'s unnamed namespace is worth it (rule 12); its name is yours too.

<details><summary>Hint 1</summary>The type that <code>fstat</code> fills is named <code>stat</code>, exactly like another POSIX function, so write <code>struct</code> in front of the type's name to say "the type". Give the variable <code>{}</code> (rule 4), and pass its address with <code>&amp;</code> (lesson 08).</details>
<details><summary>Hint 2</summary>Members are initialized before the constructor's body runs, so the body only checks <code>fd_</code>.</details>

✅ `ctest` ends with `out of 36` and 100% passed, in both folders · with the `static_cast` taken out of `size`, the build stops with `implicit conversion changes signedness: 'off_t' (aka 'long long') to 'std::size_t' (aka 'unsigned long')` (on Linux, `off_t` is `long`; put the cast back)

---

## Step 2: The database file

**Try this first:** run `./build/mini-db test.db`. It starts as always. Every program receives the words typed after its name, and this one never looks at them.

### Know
**Program arguments.** `main` can have two parameters, which the OS fills in:
```cpp
// greet.cpp
int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Who should I greet?" << '\n';
        return 1;
    }
    const std::string name{argv[1]};
    std::cout << "Hello, " << name << '\n';
}
```
```
$ ./greet Ada
Hello, Ada
$ ./greet > out.txt
Who should I greet?
```

| Name | Means | For `./greet Ada` |
|---|---|---|
| `argc` | *argument count*, **including** the program's own name | `2` |
| `argv` | *argument vector*: the words, counted from 0 | `argv[0]` is `./greet`, `argv[1]` is `Ada` |

- `argv`'s type, `char* argv[]`, is built from pointers (lesson 15). Until then: check `argc` first, read `argv[1]` once, and turn it into a `std::string` right away. *Why check first:* reading `argv[1]` when there's no argument is undefined behavior.
- A parameter that's never used is a warning (`unused parameter 'argv'`), and with `-Werror` that stops the build. So add these parameters when you use them.

**`std::cerr`** (*character error*, `<iostream>`) is a second output stream, **standard error**, made for error messages. On the screen it looks just like `std::cout`. But `>` and `|` take only `std::cout`'s output, so an error still reaches the person when the normal output goes into a file or into another program (as in the second run above). Its messages also appear at once, never held back. *Why:* the normal output stays clean, and errors can't hide in it.

**Checking a message with CTest.**

| CMake | Means |
|---|---|
| `set_tests_properties(<test> PROPERTIES PASS_REGULAR_EXPRESSION "<text>")` | the test passes when the program's output contains `<text>`. CTest looks at everything printed, `std::cout` and `std::cerr` together, and **ignores the exit code**. It comes after that test's `add_test` |
| `${CMAKE_CURRENT_BINARY_DIR}` | the build folder that belongs to the current `CMakeLists.txt`: `build/` or `build-asan/` |

A *regular expression* is a search pattern. Plain letters, spaces and `<>` just match themselves, which is all this lesson uses. When the text isn't found, CTest reports `Required regular expression not found.` and shows what was printed.

**A shell script** is a file of shell commands, run with `sh <file> <arguments…>`. From now on every transcript case needs a fresh database file, and Step 3's new case runs the program twice. In one `sh -c "…"` line, that would mean quotes inside quotes inside quotes. This script does it instead. It's tooling, not this lesson's topic, so here it is whole. Save it as **`tests/e2e/run_case.sh`**, exactly like this:
```sh
# Usage: sh run_case.sh <program> <case> <folder for the database file>
program=$1
name=$2
database=$3/$name.db

rm -f "$database"
{
    "$program" "$database" < "$name.in"
    if [ -f "$name.reopen.in" ]; then
        "$program" "$database" < "$name.reopen.in"
    fi
} | diff - "$name.expected"
```

| Line | Means |
|---|---|
| `# Usage: …` | a comment: `#` starts one in the shell |
| `program=$1` | `$1`, `$2`, `$3` are the script's arguments. `name=value` stores a value in a shell variable (no spaces around `=`) |
| `database=$3/$name.db` | `$name` reads a variable back. The database file is `<folder>/<case>.db` |
| `rm -f "$database"` | deletes the database file from the last run. `rm` = *remove*, `-f` = *force*: no error if there's none. The quotes keep a path with spaces in one piece |
| `{` … `}` | groups commands, so the output of all of them goes into the one pipe after `}` |
| `"$program" "$database" < "$name.in"` | runs the program on the database file, with `<case>.in` as its input |
| `if [ -f "$name.reopen.in" ]; then` … `fi` | `[ -f file ]` is true when the file exists. Then the program runs a second time, on the same database file, with `<case>.reopen.in` as input. `fi` ends the `if` (it's `if` backwards) |
| `\| diff - "$name.expected"` | compares everything printed with `<case>.expected`, as in lesson 07 |

The script's exit code is `diff`'s: `0` when the output matches.

### Do
**Fixed:**
- `main` gets `argc` and `argv`. With anything but exactly one argument, it prints `Usage: mini-db <database file>` to `std::cerr` and returns `1`. Otherwise it turns `argv[1]` into a `std::string` and passes it on. *Why the exact text:* `e2e.usage` checks it.
- The REPL loop moves out of `main` into a new helper, **`run_session`**, in `main.cpp`'s unnamed namespace next to `run_statement` (which stays). It gets the database path (`const std::string&`), creates the table with it and `max_pages`, then prints the prompts and runs the loop. On `.exit` it returns. `main` now only checks the argument, calls `run_session`, and returns `0` (rule 3). *Why now:* Step 4 wraps the session in a `try`, and the loop inside a `try` inside `main` would go past rule 7's nesting limit.
- The table is created **before** the first prompt. *Why:* a session that can't open its file shouldn't print `db > `.
- `Table`'s constructor gets the database path (`const std::string&`) as its **first** parameter, before the page limit. It stays `explicit`. *Why:* without it, `{path, 100}` would silently become a table, and open a file, wherever a `Table` is expected.
- A new private member, **`file_`** (a `File`), declared right after `max_rows_`, is opened from the path in the member initializer list. The table doesn't read or write it yet. `table.hpp` includes what it now uses (rule 10).
- In `table_test.cpp`, a helper **`fresh_db_path`** in its unnamed namespace, working exactly like `fresh_file_path`, and every table is created on its own fresh file. *Why two helpers that look alike:* each test file keeps its helpers private (rule 14), and sharing three lines would need a test library of its own.
- Build and run `ctest` now: all four transcript cases fail, and their output starts with `Usage: mini-db <database file>`. The program now needs a file. So:
- Add `run_case.sh` as above. The four `add_test` lines from lessons 07 and 09 change: each command is `sh` with four arguments: `run_case.sh`, the program's path (the generator expression), the case's name, and `${CMAKE_CURRENT_BINARY_DIR}`. The working directory stays `tests/e2e`. No quotes inside quotes anymore: CMake hands over each argument as one piece, spaces included. *Why the build folder:* each build folder gets its own database files, and none land among the sources.
- A new test, **`e2e.usage`**: its command is the program alone, without an argument, and its `PASS_REGULAR_EXPRESSION` is `Usage: mini-db <database file>`. *Why:* rule 15. The usage line is in *Done when*, so it gets a test.

**Known simplification:** tests don't close their tables and files, except where a test needs the rows saved (Step 3). Lesson 12 closes them automatically.

**Left to you:** the database file names in the tests, and the order of the `add_test` lines.

<details><summary>Hint</summary>The four changed <code>add_test</code> lines differ only in the case's name, which appears twice in each: in the test's name and as the script's second argument.</details>

✅ `ctest` ends with `out of 37` and 100% passed, in both folders · `./build/mini-db; echo $?` prints the usage line and `1` · after `ctest`, `ls -l build/*.db` lists `empty_table.db`, `errors.db`, `insert_and_select.db` and `table_full.db`, each `0` bytes

---

## Step 3: Pages on disk

**Try this first:** run `./build/mini-db test.db`, insert lesson 05's alice, and `.exit`. `ls -l test.db` shows a size of `0`. Start again and `select`: nothing. The table opens its file, but never writes to it.

### Know
**The file is an array of pages.** Page N lives at byte N × 4096, just as the table's pages sit one after another in its vector:
```
byte:   0          4096       8192
        ┌──────────┬──────────┬──────────┐
file:   │ page 0   │ page 1   │ page 2   │ …
        └──────────┴──────────┴──────────┘
```
Durability, version 0:

| When | What happens |
|---|---|
| the database opens | every page is read from the file into memory |
| statements run | they work on the pages in memory only |
| `.exit` | every page is written back, then `fsync`, then the file is closed |

**The size tells the row count.** Every page except the last is written whole: 4096 bytes, its 287 unused bytes included. The last page is written only up to the end of its last row. So the file needs no extra field for the row count:

rows = (size / 4096) × 13 + (size % 4096) / 293

| Rows | File size | Computed |
|---|---|---|
| 0 | 0 | 0 |
| 1 | 293 | 0 × 13 + 293 / 293 = 1 |
| 13 | 3809 | 0 × 13 + 3809 / 293 = 13 |
| 14 | 4389 | 1 × 13 + 293 / 293 = 14 |
| 1300 | 409313 | 99 × 13 + 3809 / 293 = 1300 |

A size this program can't write means the file is **damaged**, or isn't a database file at all: a remainder (`size % 4096`) that isn't a whole number of rows, such as a 100-byte file, or more rows than the table's capacity.

### Do
**Fixed:**
- **Open = load.** `num_rows_` loses its `{0}`. The constructor computes it in the member initializer list, from the file's size with the formula above, using a helper in `table.cpp`'s unnamed namespace. For a damaged file, that helper throws `std::runtime_error` with the message `damaged database file '<path>'`. Then the constructor's body reads every page the rows need, each into a new page at the end of `pages_`, from its place in the file. *Why in the initializer list:* lesson 10's **C.49**. The members' order, `max_rows_`, `file_`, `num_rows_`, `pages_`, is now the order things happen: capacity, open, count, read.
- **Close = save.** A new public member function, **`close`** (no parameters, returns nothing, not `const`), writes every page at its place in the file, then `sync`s and closes the file.
- Load and save move exactly the **bytes in use** of each page: the whole page, or, for the last page, up to the end of its last row. That rule is written **once**, in a helper in the unnamed namespace, and both use it (rule 12). *Why exactly those bytes:* the file's size must keep telling the row count.
- `run_session` calls the table's `close` on `.exit`, before it returns.
- **Known simplifications:**
  - Rows are saved only on `.exit`. Ctrl-D (end of input) loses every row typed in that session. Lesson 12 saves on every way out. (`e2e.empty_table` ends with end of input, but it has no rows, so it still passes.)
  - A table must not be used after its `close`. Lesson 12 makes closing the last thing that happens to a table, automatically.
  - Every page is read on open and written on close, even the ones nobody touched. Lesson 14's pager reads a page when it's first needed and writes only the changed ones.
  - A crash in the middle of `close` leaves a half-written file. Crash safety (a rollback journal) is on the README's "Maybe later" list.
  - The row count comes from the file's size. From lesson 16 on, each page records its own row count.
- New tests in `table_test.cpp`, suite **`Table`**:

| Test | Does | Expected |
|---|---|---|
| `RowsSurviveCloseAndReopen` | a table on a fresh file gets ids 1 to 14 (username `user<id>`, email `user<id>@x.com`) and is closed. Then a **new** table opens the same path and runs a select | exactly 14 lines; the first is `(1, user1, user1@x.com)`, the last `(14, user14, user14@x.com)` |
| `PartialRowMeansDamagedFile` | a `File` on a fresh path gets 100 zero bytes at offset 0. Then a table opens that path | `std::runtime_error` |
| `MoreRowsThanCapacityMeansDamagedFile` | a table with `max_pages` on a fresh file gets 14 rows and is closed. Then a table with a page limit of **1** opens the same path | `std::runtime_error` |

  *Why 14 rows:* row number 13 is the first on page 1, so the file holds one whole page and one partial page.
- A new transcript case, **`e2e.restart`**, registered like the others:
  - `restart.in`: lesson 05's two inserts (alice, then bob), then `.exit`
  - `restart.reopen.in`: `select`, then `.exit`
  - `restart.expected`: record both runs, on one fresh database file, into the one file:
    ```sh
    rm -f build/restart.db
    { ./build/mini-db build/restart.db < tests/e2e/restart.in; ./build/mini-db build/restart.db < tests/e2e/restart.reopen.in; } > tests/e2e/restart.expected
    ```
    Then check it. It must be exactly this, with no line break after the last `db > ` (`tail -c 1 tests/e2e/restart.expected | od -c` shows a space):
    ```
    db > Executed.
    db > Executed.
    db > db > (1, alice, alice@example.com)
    (2, bob, bob@example.com)
    Executed.
    db > 
    ```
    The third line has two prompts: the first run's last one (answered by `.exit`), then the second run's first one.

**Left to you:** the helpers' names, and the file names in the tests.

<details><summary>Hint 1</summary>How many pages to read? As many as the rows need. Lesson 09's page number of a row helps: the page of the last row, plus one. An empty file needs none.</details>
<details><summary>Hint 2</summary>The bytes in use of a page are a smaller view of it: lesson 08's <code>subspan</code>, starting at 0, that many bytes long. The same view works for reading into a page and for writing from it.</details>
<details><summary>Hint 3</summary>A table built with <code>{path, 1}</code> inside <code>EXPECT_THROW</code> needs the extra parentheses from Step 1's Know box.</details>

✅ `ctest` ends with `out of 41` and 100% passed, in both folders · the *What you'll build* session works on `test.db`, twice in a row, and `ls -l test.db` then shows `293` bytes (delete `test.db` afterwards) · after `ctest`, `build/table_full.db` is `409313` bytes

---

## Step 4: One place for failures

**Try this first:** run `./build/mini-db tests` (`tests` is a folder):
```
libc++abi: terminating due to uncaught exception of type std::__1::system_error: cannot open 'tests': Is a directory
```
`echo $?` prints `134`. Nobody caught the exception, so the program was stopped the hard way (134 = 128 + 6, the number of the *abort* signal). The message is the library's, not yours. (With GCC on Linux the wording differs, but it names the same type and message.)

### Know
**`try` and `catch`** take an exception:
```cpp
int main() {
    try {
        make_album();                                  // Step 1's snippet
        std::cout << "Album ready." << '\n';
    } catch (const std::exception& error) {
        std::cerr << "No album: " << error.what() << '\n';
        return 2;
    }
}
```
```
$ ./album
Album ready.
$ ./album; echo $?
No album: cannot create 'photos': File exists
2
```
- The `try` block runs normally. If anything inside it throws, however deep down, the rest of the block is skipped and the first `catch` whose type fits runs. The program then goes on after the `catch`. If nothing throws, the `catch` never runs.
- **Catch by `const&`.** *Why:* nothing is copied, and the full message is kept (Core Guidelines **E.15**: *Throw by value, catch exceptions from a hierarchy by reference*).
- **A family of exceptions.** A `std::system_error` is a kind of `std::runtime_error`, which is a kind of `std::exception` (`<exception>`, the most general one). A `catch` for a general kind also takes every more specific kind:
  ```
  std::exception            .what()
    └─ std::runtime_error
         └─ std::system_error   + the error number
  ```
  How to make a new member of such a family comes in lesson 24.
- An exception that nobody catches ends the program, as in the Try this first.
- **Catch only where you can act** (Core Guidelines **E.17**: *Don't try to catch every exception in every function*). In this program, the only thing to do about a database that can't be used is to tell the person and stop, and only `main` can do that. The code in between lets exceptions pass through.

### Do
**Fixed:**
- `main` wraps the call to `run_session`, and only that call, in one `try`. Its one `catch` takes `const std::exception&`, prints `Error: ` and the exception's `what()` to `std::cerr`, and returns `1`. *Why only that call:* the `try` shows exactly what can fail.

| Situation | Prints, to `std::cerr` | Exit code |
|---|---|---|
| no argument, or more than one | `Usage: mini-db <database file>` | `1` |
| the file can't be opened | `Error: cannot open '<path>': <the OS's reason>` | `1` |
| a damaged file | `Error: damaged database file '<path>'` | `1` |
| any other failed call | `Error: <your message>: <the OS's reason>` | `1` |
| `.exit` or end of input | nothing | `0` |

- `Error: Table full.` stays on `std::cout`. *Why:* it's the database's answer to a statement, part of the session like `Executed.`; `std::cerr` is for the program itself failing. (`e2e.table_full` also expects it in the normal output.)
- A new test, **`e2e.open_directory`**: its command is the program with one argument, `${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e` (a folder), and its `PASS_REGULAR_EXPRESSION` is `Error: cannot open`. *Why that text:* without the `catch`, the library's message is printed instead, and it doesn't contain it.

✅ `ctest` ends with `out of 42` and 100% passed, in both folders · `./build/mini-db tests; echo $?` prints `Error: cannot open 'tests': Is a directory` and `1`

---

## Clean up
No new behavior. Check every file against the [clean-code rules](clean-code.md) 1–20. Rule 20 is new:

| Rule | Do exactly this |
|---|---|
| 20: checked calls | every POSIX call in `file.cpp` has its result checked, and a failed one throws `std::system_error` with `errno` |
| 20: messages | every exception's message names what failed. Open's and the damaged file's also name the path |
| 20: one catch | `grep -rn 'catch' include src apps` prints exactly one line, in `apps/main.cpp` |
| 20: errors to `std::cerr` | the usage line and the `Error:` line of the `catch` go to `std::cerr`, everything the session prints goes to `std::cout` |
| 20: the OS in one file | `grep -rlE 'unistd\|fcntl' include src apps` prints only `src/file.cpp` (`-l` = list only the file names; `-E` = *extended* pattern, in which `\|` means "or"), and every POSIX call has `::` in front |
| 3: `main` only routes | `main` checks the argument, calls `run_session` inside the `try`, and catches |
| 19 and 5 | `File`'s constructor is `explicit`, `size` and `read_at` are `const`, `size` is `[[nodiscard]]` |

✅ Same output as before · `ctest` green in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed out of 42` (older CTest versions print it as `100% tests passed, 0 tests failed out of 42`)
- [ ] the same in `build-asan/`
- [ ] `./build/mini-db; echo $?` prints `Usage: mini-db <database file>` and `1` (checked by `e2e.usage`)
- [ ] rows survive a restart: the *What you'll build* session on `test.db`, twice (checked by `e2e.restart` and `Table.RowsSurviveCloseAndReopen`)
- [ ] `./build/mini-db tests; echo $?` prints `Error: cannot open 'tests': Is a directory` and `1` (checked by `e2e.open_directory`)
- [ ] the file is POSIX, not a standard file stream: `grep -rn fstream include src apps` prints nothing
- [ ] `grep -rn 'catch' include src apps` prints exactly one line
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–20 hold

## Check yourself
Answer before opening.

<details><summary>1. Why is the last page written only up to the end of its last row?</summary>
Then the file's size tells the row count, so the file needs no extra field for it. A whole last page would look the same with 1 row or with 13.
</details>

<details><summary>2. A database file is 8485 bytes. How many rows does it hold? And a file of 8400 bytes?</summary>
8485 = 2 × 4096 + 293 → 2 × 13 + 1 = 27 rows. 8400 = 2 × 4096 + 208, and 208 isn't a whole number of 293-byte rows, so that file is damaged.
</details>

<details><summary>3. Every <code>pwrite</code> succeeded, and then the power went out. Why can the rows still be lost?</summary>
<code>pwrite</code> only copies the bytes into the OS cache; the OS writes them to the disk later. Only <code>fsync</code> waits until they're really on the disk.
</details>

<details><summary>4. Why does <code>File</code>'s constructor throw instead of returning an outcome?</summary>
A constructor has no return value, so it can't return an outcome. And the failure is the environment's, not the user's: only <code>main</code> can act on it, far up the call chain, and an exception gets it there.
</details>

<details><summary>5. (From lesson 10) Why is <code>size</code> a <code>const</code> member function, but <code>close</code> isn't?</summary>
<code>size</code> only asks the OS a question and leaves the <code>File</code> as it was. <code>close</code> ends the file's use: after it, the descriptor no longer stands for an open file.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-10-table-class..lesson-11-persistence
```

## Go deeper (optional)
- Linux manual pages: [`open`](https://man7.org/linux/man-pages/man2/open.2.html) · [`pread`/`pwrite`](https://man7.org/linux/man-pages/man2/pread.2.html) · [`fsync`](https://man7.org/linux/man-pages/man2/fsync.2.html) · [`errno`](https://man7.org/linux/man-pages/man3/errno.3.html)
- [cppreference: exceptions](https://en.cppreference.com/w/cpp/language/exceptions) · [`std::system_error`](https://en.cppreference.com/w/cpp/error/system_error) · [arguments of `main`](https://en.cppreference.com/w/cpp/language/main_function) · [`std::filesystem::remove`](https://en.cppreference.com/w/cpp/filesystem/remove)
- [Core Guidelines, E: error handling](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-errors)
- [GoogleTest: exception assertions](https://google.github.io/googletest/reference/assertions.html#exceptions) · [CMake: `PASS_REGULAR_EXPRESSION`](https://cmake.org/cmake/help/latest/prop_test/PASS_REGULAR_EXPRESSION.html)
- [SQLite: atomic commit](https://www.sqlite.org/atomiccommit.html): how a real database uses `fsync`, and what happens when the power fails mid-write
