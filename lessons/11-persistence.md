# 11. Persistence

## Goal
The program takes the name of a database file, and the rows are still there after a restart. They're saved on `.exit`:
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
`ctest` ends with `100% tests passed out of 43`.

**New in this lesson:** program arguments (`argc`/`argv`) · file descriptors and the POSIX calls that use them · exceptions (`throw`, `try`/`catch`) · *small tools:* `std::cerr`, `EXPECT_THROW`, `std::filesystem::remove`

**Builds on:** `std::span` with `.data()` and `.size()` (lesson 08) · pages, `page_number`, `byte_offset`, `/` and `%` (09) · `class`, `const` member functions, `explicit`, the member initializer list (10) · transcript tests with `diff` (07) · `static_cast` (04) · outcome values for bad input (04–09).

## Where the rows are when the program ends: now and later
| Lesson | Where the rows are |
|---|---|
| 09–10 | nowhere: they lived in memory only |
| **11 (this one)** | in the database file, saved on `.exit` |
| 12 | also saved when the input ends (Ctrl-D) |
| 14 | the pager writes only the pages that changed |

| Word | Means |
|---|---|
| **durability** | the promise that saved data survives the program ending and a restart |
| **database file** | the one file that holds the whole database |
| **environment failure** | something outside the program goes wrong: the file can't be opened, the disk is full, the file is damaged. Not a typo by the user |
| **damaged file** | a database file whose size this program could never have written |

## How the pieces connect (end of this lesson)
```
main          checks the argument · one try/catch around run_session · "Error: …" to std::cerr
run_session   creates the table, runs the REPL loop · on .exit: closes the table
Table         constructor(path, page limit): opens its File, reads every page
              close: writes every page, syncs, closes the File
File          one open file: size · read_at · write_at · sync · close
              the only code that talks to the operating system; throws when a call fails
OS            open · fstat · pread · pwrite · fsync · close

test.db       │ page 0 │ page 1 │ … │ last page, up to its last row │
              0        4096     8192
```

---

## Step 1: A file you can read and write

**Why:** every later step moves pages between memory and a file, so first the program needs a safe way to talk to a file.

**Done looks like:** a new class `File` and 3 new tests. `ctest` ends with `100% tests passed out of 36`, and every failed call to the operating system throws.

**Try this first.** This toy fails on purpose. Save it as `toy.cpp` in a scratch folder outside the project:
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
Predict what it prints, then build and run it: `c++ -std=c++20 toy.cpp -o toy && ./toy; echo $?`. It prints `-1 -1` and the exit code `0`. The open failed, the write failed, and the program carried on as if nothing happened. The operating system reports a failure only as a returned number, and nothing makes you look at it. (`write` is the `pwrite` of the next table, without the offset.)

### Know: file descriptors and POSIX calls
**POSIX** (*Portable Operating System Interface*, the X from Unix) is the standard set of functions that macOS and Linux (and WSL on Windows) give programs for files, folders and more. Each call asks the **operating system** (OS) to do something for the program: a **system call**.

A **file descriptor** is a small whole number (an `int`) that the OS hands out when it opens a file: your ticket for that open file. Every later call names the file by this number. `-1` is never a ticket: it means the call failed.

| Call | Header (name means) | Does | Success | Failure |
|---|---|---|---|---|
| `::open(path, flags, mode)` | `<fcntl.h>` (*file control*) | opens a file | a file descriptor | `-1` |
| `::fstat(fd, &info)` | `<sys/stat.h>` (*file status*) | fills `info`, a `struct stat`, with facts about the file: `info.st_size` is its size in bytes | `0` | `-1` |
| `::pread(fd, address, count, offset)` | `<unistd.h>` (*Unix standard*) | *positioned read*: copies `count` bytes, starting at byte `offset` of the file, to `address` | the number of bytes read | `-1` |
| `::pwrite(fd, address, count, offset)` | `<unistd.h>` | *positioned write*: copies `count` bytes from `address` into the file, starting at byte `offset` | the number of bytes written | `-1` |
| `::fsync(fd)` | `<unistd.h>` | *file synchronize*: waits until everything written to the file is on the disk | `0` | `-1` |
| `::close(fd)` | `<unistd.h>` | closes the file and gives the number back to the OS | `0` | `-1` |

- **`open`'s flags:** `O_RDWR` = *open for reading and writing*, `O_CREAT` = *create the file if it doesn't exist*. `|` joins two options into one value.
- **`open`'s mode** is used only when the file is created, and says who may do what with it, at most. `0644` = you may read and write, everyone else may only read. A number that starts with `0` is in octal (base 8), the way file permissions are written.
- **`struct stat`:** `stat` (*status*) is a struct that POSIX defines, with one member per fact about a file. Each member starts with `st_`, short for *stat*: `st_size` is the file's size in bytes, `st_mode` the kind of file and its permissions. Passing `&info` (its address) lets `fstat` write into your variable. The facts come back in `info`; the return value only says whether the call worked.
- **The path** must be a *C string* (the characters followed by a zero byte). `.c_str()` gives a `std::string` in that form.
- **Sizes and offsets:** `pread` and `pwrite` take the `.data()` and `.size()` of a span (lesson 08). They return a `ssize_t` (*signed size type*: a count, or `-1`), and the offset is an `off_t` (*offset type*). Both are signed and `std::size_t` isn't, so converting between them is a `static_cast` (rule 9). `-Wsign-conversion` stops the build otherwise.
- **Writing past the end** makes the file longer: 3 bytes written at offset 4096 of an empty file make it 4099 bytes long. The bytes in between read as zeros.
- **`errno`** (*error number*, `<cerrno>`): when a call fails, the OS stores the reason in this global variable, for example `EISDIR` (*is a directory*). Copy it into a local variable right after the failing call (`const int error = errno;`), before anything else runs: even building a `std::string` for a message may call functions that change it.

```cpp
const int fd = ::open("scores.bin", O_RDWR | O_CREAT, 0644);              // a file descriptor, or -1
const std::array<std::byte, 2> scores{std::byte{9}, std::byte{7}};
const ssize_t count = ::pwrite(fd, scores.data(), scores.size(), 100);    // 2, or -1
```

**Why `fsync`.** `pwrite` returns as soon as the OS has *copied* your bytes into its own memory, the **OS cache**. The OS writes them to the disk later, whenever it suits it. If the power goes out before that, they're gone, even though every call succeeded. `fsync` waits until they're really on the disk, and `close` doesn't. (On macOS the drive itself may still hold them a moment in its own cache. `fsync` is the portable call, and it's the one this project uses.) (more: [Linux manual: fsync](https://man7.org/linux/man-pages/man2/fsync.2.html))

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
Write every POSIX call with `::` in front. *Why:* the reader sees at once that it's the OS's function, and in a class with a member named `close`, a plain `close(fd_)` doesn't even compile.

### Know: exceptions
When a system call fails deep inside the program, none of the code near it can fix that: only `main` can tell the person and stop. And a constructor has no return value, so it can't return an outcome at all. An **exception** carries the failure up, past every caller, until some code catches it:
```cpp
void make_album() {
    if (::mkdir("photos", 0755) == -1) {          // creates a folder; -1 = failed
        const int error = errno;                  // saved first, before anything can change it
        throw std::system_error{error, std::generic_category(), "cannot create 'photos'"};
    }
    // runs only if mkdir worked
}
```
- **`throw`** stops the function right there. Its caller stops too, and that one's caller, and so on, until a `catch` takes the exception (Step 4). Nothing after a `throw` runs.
- **`[[noreturn]]`** (*no return*), written before a function's return type like `[[nodiscard]]`, promises that the function never returns normally: it always throws (or ends the program). *Why:* the reader and the compiler both know nothing after the call runs, so code that ends with the call needs no `return` after it. The compiler usually warns if a path could return after all (clang: `function declared 'noreturn' should not return`); if it does return, the behavior is undefined. (more: [cppreference: noreturn](https://en.cppreference.com/w/cpp/language/attributes/noreturn))
- **`std::system_error`** (`<system_error>`) is the standard exception for a failed system call. It gets three things: the error number, `std::generic_category()` (which says "this number is an `errno` value", so the exception can look up the reason's text), and your text, naming what failed.
- **`std::runtime_error`** (`<stdexcept>`, *an error found while the program runs*) is the standard exception for any other environment failure. It gets only your text.
- **`.what()`** is the message every exception has. For a `system_error` it's your text, then `: `, then the OS's reason: `cannot create 'photos': File exists`.
- **This is the project's error policy.** A typo by the user is expected, so it's an **outcome value** (lessons 04–09). A failure of the environment is an **exception** (Core Guidelines **E.2**: *Throw an exception to signal that a function can't perform its assigned task*; **C.42**: *If a constructor cannot construct a valid object, throw an exception*). (more: [learncpp 27.2: Basic exception handling](https://www.learncpp.com/cpp-tutorial/basic-exception-handling/))

### Know: tests that use files
`ctest` starts every unit test **inside its build folder** (`build/` or `build-asan/`). So a test that opens a plain file name, without a folder, creates that file in the build folder. Each build folder gets its own files, and none land among the sources. *So always run the tests through `ctest`:* starting `./build/minidb_tests` from the project folder would drop its files among the sources.

| Tool | Means |
|---|---|
| `std::filesystem::remove(path)` | deletes a file; if there's none, it does nothing. `<filesystem>` is the standard library's part for files and folders |
| `EXPECT_THROW(statement, Type)` | the test fails unless the statement throws an exception of that type |

`EXPECT_THROW` is a macro, and a macro splits its arguments at every comma that isn't inside `( )`. When the statement has a comma inside `{ }`, put an extra pair of parentheses around the statement. (more: [GoogleTest: exception assertions](https://google.github.io/googletest/reference/assertions.html#exceptions))

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 1a | the 3 tests for `File`, before `File` exists | the build **stops**: `fatal error: 'minidb/file.hpp' file not found`. That's the goal of 1a |
| 1b | the class `File` | `100% tests passed out of 36`, in both build folders |

**The class `File`** (in `include/minidb/file.hpp` and `src/file.cpp`, in `namespace minidb`):

| Member function | Gets | Returns | Does | `const`? |
|---|---|---|---|---|
| constructor, `explicit` | the path (`const std::string&`) | — | opens the file with `O_RDWR \| O_CREAT` and mode `0644`, in the member initializer list. If that fails, throws `std::system_error` with the message `cannot open '<path>'` | — |
| **`size`** | nothing | `std::size_t`, `[[nodiscard]]` | the file's size in bytes, from `fstat` | yes |
| **`read_at`** | an offset (`std::size_t`) and a destination (`std::span<std::byte>`) | nothing | fills the whole destination from the file, starting at the offset | yes |
| **`write_at`** | an offset (`std::size_t`) and a source (`std::span<const std::byte>`) | nothing | writes the whole source into the file, starting at the offset | no |
| **`sync`** | nothing | nothing | `fsync` | no |
| **`close`** | nothing | nothing | closes the file, then sets `fd_` to `-1` | no |

**Decided for you:**
- **One private data member, `fd_`,** the file descriptor (an `int`).
- **Every call's result is checked.** On a `-1`, the first line copies `errno` into a local `const int`. Then a `std::system_error` is thrown with that number, `std::generic_category()` and a message that names what failed. *Why copy first:* building the message may change `errno`. *Why the open message is fixed:* Step 4's test looks for it.
- **A read or write that moves fewer bytes than asked** throws `std::runtime_error`. *Known simplification:* POSIX lets a call move fewer bytes and leaves the rest to the caller. For a file on a local disk that only happens when something is wrong (the disk is full, the file shrank) or a signal interrupts the call, so this project treats it as a failure.
- **`close` sets `fd_` to `-1`, even when `::close` fails,** and then throws if it failed. *Why:* after `::close`, the number may soon belong to another file the OS opens. A later call on `-1` fails cleanly instead of touching that other file.
- **`file.hpp` includes no POSIX header:** the OS's names stay inside `file.cpp`. *Why:* the rest of the program sees a C++ class, never the OS.
- **`size` and `read_at` are `const`:** they don't change the `File` object, whose descriptor stays the same (rule 19).
- **Known simplifications,** fixed in the next two lessons: a `File` that's never closed keeps its descriptor until the program ends, also when an exception skips the `close` (lesson 12 closes it automatically). And a `File` can be copied, so two copies could close the same descriptor (lesson 13 forbids the copy).

**Left to you:** the other exceptions' messages (each names what failed), and the file names in the tests. The six checks that throw `std::system_error` look alike, so a small helper for them in `file.cpp`'s unnamed namespace is worth it (rule 12): it gets the saved error number and the message, and throws, so it's marked `[[noreturn]]` ([exceptions](#know-exceptions)). Its name is yours too.

**1a. The tests come first**

*Why:* each test states one promise of `File` before `File` exists.

*You end with:* a new test file and a build that stops on purpose.

**Job 1: the test file**
- *Where:* new file `tests/file_test.cpp`, added to `minidb_tests` in `CMakeLists.txt`.
- *What:* in its unnamed namespace, one helper, **`fresh_file_path`**: it gets a file name (`const std::string&`), deletes any old file with that name, and returns the name (a `std::string`, `[[nodiscard]]`). *Why delete first:* a file left over from the last run would change the result.
- *Tool:* `std::filesystem::remove`, from [tests that use files](#know-tests-that-use-files).

**Job 2: the tests** (suite `File`, each with its own file name, so that `ctest -j`, which runs several tests at once, can't mix them up)

| Test | Setup | Action | Check |
|---|---|---|---|
| `ReadsBackWhatWasWritten` | a `File` on a fresh path | write the 3 bytes `1`, `2`, `3` (a `std::array<std::byte, 3>`, as in lesson 09) at offset 4096, then read 3 bytes at offset 4096 into a second array | `EXPECT_EQ` of the two arrays |
| `SizeEndsAtTheLastWrittenByte` | a `File` on a fresh path | check the size, then write the same 3 bytes at offset 4096 | size `0` before the write, `4099` after it |
| `OpeningADirectoryThrows` | — | open `"."`, the folder the test runs in (a folder, not a file) | `std::system_error` |

*Why 4099:* writing past the end makes the file longer. 4096 + 3 = 4099.

✅ `cmake --build build` stops with `fatal error: 'minidb/file.hpp' file not found`.

**1b. The class `File`**

*Why:* now the promises get their code.

*You end with:* `File` in its own two files, and 36 tests passing.

**Job 1: the header**
- *Where:* new file `include/minidb/file.hpp`.
- *What:* the class from the contract table: `public:` first, then `fd_` after `private:`.

**Job 2: the source**
- *Where:* new file `src/file.cpp`, added to `minidb_core` in `CMakeLists.txt`.
- *What:* the constructor, then `size`, `read_at`, `write_at`, `sync` and `close`, each checking its call's result.
- *Trap 1:* `must use 'struct' tag to refer to type 'stat' in this scope`: the variable that `fstat` fills is declared as `stat info{}` instead of `struct stat info{}`. The type has the same name as a POSIX function, so the word `struct` says "the type".
- *Trap 2:* `too many arguments to function call, expected 0, have 1; did you mean '::close'?`: inside `File::close`, a plain `close(fd_)` means the member itself. Write `::close`.
- *Trap 3:* `implicit conversion changes signedness: 'off_t' (aka 'long long') to 'std::size_t' (aka 'unsigned long')` in `size`: `st_size` is an `off_t`. Convert it with `static_cast` (on Linux, `off_t` is `long`).

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed out of 36`, and the same in `build-asan` · `ls build/*.bin` lists the two test files.

<details><summary>1b, hint 1</summary>Members are initialized before the constructor's body runs, so the body only checks <code>fd_</code>.</details>
<details><summary>1b, hint 2</summary><code>read_at</code> and <code>write_at</code> each make one call, then two checks: first for <code>-1</code>, then for a count that differs from the span's size.</details>

---

## Step 2: The database file

**Why:** the program must know which file holds its database, and every table must be opened on one.

**Done looks like:** `./build/mini-db` without a file name prints the usage line and exits with `1`. With a file name, the table opens that file (an empty one for now), and the 4 transcript tests run on their own database files. `ctest` ends with `100% tests passed out of 37`.

**Try this first:** run `./build/mini-db test.db`. It starts as always. Every program receives the words typed after its name, and this one never looks at them.

### Know: program arguments
`main` can have two parameters, which the OS fills in:
```cpp
// greet.cpp
int main(int argc, char* argv[]) {
    const std::span<char*> words{argv, static_cast<std::size_t>(argc)};
    if (words.size() < 2) {
        std::cerr << "Who should I greet?" << '\n';
        return 1;
    }
    const std::string name{words[1]};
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
| `argv` | *argument vector*: the words, counted from 0 | word 0 is `./greet`, word 1 is `Ada` |

- **Put them into a `std::span` right away** (lesson 08), so the count travels with the words, and use only the span afterwards (rule 17). `argc` is an `int`, and a span's size is a `std::size_t`, so it needs a `static_cast` (rule 9).
- **Check the count first.** *Why:* reading a word that isn't there is undefined behavior.
- **Turn the word into a `std::string` right away.** `argv`'s type, `char* argv[]`, is built from pointers, which come in lesson 15.
- **A parameter that's never used** is a warning (`unused parameter 'argv'`), and with `-Werror` that stops the build. So add these parameters when you use them. (more: [cppreference: arguments of `main`](https://en.cppreference.com/w/cpp/language/main_function))

**`std::cerr`** (*character error*, `<iostream>`) is a second output stream, **standard error**, made for error messages. On the screen it looks just like `std::cout`. But `>` and `|` take only `std::cout`'s output, so an error still reaches the person when the normal output goes into a file or into another program (as in the second run of `greet`). *Why:* the normal output stays clean, and errors can't hide in it.

### Know: transcript tests with a database file
From now on every transcript case needs a fresh database file, and Step 3 runs the program twice on one file. In one `sh -c "…"` line, that would mean quotes inside quotes inside quotes. Two small shell scripts do it instead. A **shell script** is a file of shell commands, run with `sh <file> <arguments…>`. The scripts are tooling, not this lesson's topic, so here they are whole.

Save this one as **`tests/e2e/run_case.sh`**:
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
| `program=$1` | `$1`, `$2`, `$3` are the script's arguments. `name=value` stores a value in a shell variable (no spaces around `=`) |
| `database=$3/$name.db` | `$name` reads a variable back. The database file is `<folder>/<case>.db` |
| `rm -f "$database"` | deletes the database file from the last run. `rm` = *remove*, `-f` = *force*: no error if there's none. The quotes keep a path with spaces in one piece |
| `{` … `}` | groups commands, so the output of all of them goes into the one pipe after `}` |
| `if [ -f "$name.reopen.in" ]; then` … `fi` | `[ -f file ]` is true when the file exists. Then the program runs a second time, on the same database file (Step 3). `fi` ends the `if` |
| `\| diff - "$name.expected"` | compares everything printed with `<case>.expected`, as in lesson 07. The script's exit code is `diff`'s: `0` when the output matches |

**CTest ignores the exit code** when a test checks a message, so a second script puts the exit code into the output. Save it as **`tests/e2e/exit_code.sh`**:
```sh
# Usage: sh exit_code.sh <program> <arguments…>
output=$("$@" 2>&1)
echo "$output, exit code $?"
```

| Part | Means |
|---|---|
| `"$@"` | all the script's arguments: the program and its arguments, run as one command |
| `2>&1` | sends `std::cerr` (stream 2) to the same place as `std::cout` (stream 1) |
| `output=$( … )` | runs the command and stores everything it printed in the variable `output` |
| `$?` | the exit code of the command just run |

For the program without an argument, it prints `Usage: mini-db <database file>, exit code 1`.

| CMake | Means |
|---|---|
| `${CMAKE_CURRENT_BINARY_DIR}` | the build folder that belongs to the current `CMakeLists.txt`: `build/` or `build-asan/` |
| `set_tests_properties(<test> PROPERTIES PASS_REGULAR_EXPRESSION "<text>")` | the test passes when its output contains `<text>`. It comes after that test's `add_test`. A *regular expression* is a search pattern; plain letters, spaces, `<>` and `'` just match themselves. (Step 4 also uses `.`, which matches any one character, so it matches the dot itself too.) When the text isn't found, CTest reports `Required regular expression not found.` (more: [CMake: PASS_REGULAR_EXPRESSION](https://cmake.org/cmake/help/latest/prop_test/PASS_REGULAR_EXPRESSION.html)) |

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 2a | the program and every table need a database file | the 4 transcript tests **fail**, each printing `Usage: mini-db <database file>`. That's the goal of 2a |
| 2b | the scripts, and every transcript test runs on its own file | `100% tests passed out of 37` |

**Decided for you:**
- **The usage rule.** With anything but exactly one argument, `main` prints `Usage: mini-db <database file>` to `std::cerr` and returns `1`. Otherwise it turns the argument into a `std::string` and passes it on. *Why the exact text:* `e2e.usage` checks it.
- **The REPL loop moves** out of `main` into a new helper, **`run_session`**, in `main.cpp`'s unnamed namespace next to `run_statement` (which stays). It returns nothing and gets the database path (`const std::string&`), creates the table with it and `max_pages`, then prints the prompts and runs the loop. On `.exit` it returns. `main` now only checks the argument, calls `run_session` and returns `0` (rule 3). *Why now:* Step 4 wraps the session in a `try`, and the loop inside a `try` inside `main` would go past rule 7's nesting limit.
- **The table is created before the first prompt.** *Why:* a session that can't open its file shouldn't print `db > `.
- **`Table`'s constructor gets the database path** (`const std::string&`) as its **first** parameter, before the page limit. It stays `explicit`. *Why:* without it, `{path, 100}` would silently become a table, and open a file, wherever a `Table` is expected.
- **A new private member, `file_`** (a `File`), declared right after `max_rows_`, is opened from the path in the member initializer list. The table doesn't read or write it yet. `table.hpp` includes what it now uses (rule 10).
- **Every table in `table_test.cpp`** is created on its own fresh file, through a helper **`fresh_db_path`** in its unnamed namespace that works exactly like `fresh_file_path`. *Why two helpers that look alike:* each test file keeps its helpers private (rule 14), and sharing three lines would need a test library of its own.
- **The test files' names** must differ from the transcript cases' names (`empty_table`, `insert_and_select`, `errors`, `table_full`, and Step 3's `restart`). *Why:* both land in the same build folder.
- **Known simplification:** tests don't close their tables and files, except where a test needs the rows saved (Step 3). Lesson 12 closes them automatically.

**Left to you:** the database file names in the tests, and the order of the `add_test` lines.

**2a. The program needs a database file**

*Why:* every way in now names a file: the command line, `run_session`, and each test's table.

*You end with:* the program refusing to start without a file, and the unit tests passing on their own files.

**Job 1: `main` and `run_session`**
- *Where:* `apps/main.cpp`.
- *What:* `main` gets `argc` and `argv`, puts them into a span, checks the count, then calls `run_session` with the path. `run_session` holds what `main` did before.
- *Trap:* `non-constant-expression cannot be narrowed from type 'int' to 'size_type' (aka 'unsigned long') in initializer list`: `argc` went into the span without a `static_cast`.

**Job 2: the table opens its file**
- *Where:* `table.hpp` (the constructor's first parameter, the new member `file_`, the includes) and `table.cpp` (the constructor's initializer list).

**Job 3: the tests**
- *Where:* `tests/table_test.cpp`: the helper `fresh_db_path`, then every `minidb::Table table{…}` gets a fresh path as its first argument. The page limits stay as they are.

✅ `ctest --test-dir build --output-on-failure` → the unit tests pass, and `e2e.empty_table`, `e2e.insert_and_select`, `e2e.errors` and `e2e.table_full` fail. Each prints `Usage: mini-db <database file>`, because the transcripts start the program without a file.

**2b. Every transcript runs on its own file**

*Why:* the transcripts must test the program the way a person now starts it.

*You end with:* the two scripts, the 4 transcript tests changed, and a new test `e2e.usage`.

**Job 1: the scripts**
- *Where:* new files `tests/e2e/run_case.sh` and `tests/e2e/exit_code.sh`, exactly as in the [Know box](#know-transcript-tests-with-a-database-file).

**Job 2: the transcript tests**
- *Where:* `CMakeLists.txt`, the 4 `add_test` lines from lessons 07 and 09.
- *What:* each command becomes `sh` with four arguments: `run_case.sh`, the program's path (`$<TARGET_FILE:mini-db>`, as before), the case's name, and `${CMAKE_CURRENT_BINARY_DIR}`. The working directory stays `${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e`. No quotes inside quotes anymore: CMake hands over each argument as one piece. *Why the build folder:* each build folder gets its own database files.

**Job 3: `e2e.usage`**
- *Where:* `CMakeLists.txt`, after the transcript tests.
- *What:* its command is `sh` with `exit_code.sh` and the program's path, and nothing else. Same working directory. Its `PASS_REGULAR_EXPRESSION` is `Usage: mini-db <database file>, exit code 1`. *Why:* rule 15. The usage line and its exit code are in *Done when*, so they get a test.

✅ `ctest` ends with `100% tests passed out of 37`, in both folders · after `ctest`, `ls -l build/*.db` lists `empty_table.db`, `errors.db`, `insert_and_select.db` and `table_full.db` (and your test files), each `0` bytes.

<details><summary>2b, hint</summary>The four changed <code>add_test</code> lines differ only in the case's name, which appears twice in each: in the test's name and as the script's second argument.</details>

---

## Step 3: Pages on disk

**Why:** this is the lesson's database idea: the table's pages go into the file, and come back on the next start.

**Done looks like:** the *Goal* session works, and `ls -l test.db` shows `293` bytes, one row. `ctest` ends with `100% tests passed out of 42`.

**Try this first:** run `./build/mini-db test.db`, insert lesson 05's alice, and `.exit`. `ls -l test.db` shows a size of `0`. Start again and `select`: nothing. The table opens its file, but never writes to it. Delete `test.db`.

### Know: the file is an array of pages
Page N lives at byte N × 4096, just as the table's pages sit one after another in its vector:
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

**Three units, never mixed up.** Every number in this step counts one of three things. Always say which:

| To go from | to | multiply by | because |
|---|---|---|---|
| pages | rows | `rows_per_page` (13) | 13 rows fit in a page |
| pages | bytes | `page_size` (4096) | a page is 4096 bytes |
| rows | bytes | `row_size` (293) | a row is 293 bytes |

### Know: the file's size tells the row count
Every page except the last is written whole: 4096 bytes, its 287 unused bytes included. The last page is written only up to the end of its last row. Picture a file with 14 rows like egg cartons: full cartons first, then the eggs left over:
```
byte:   0                          3809    4096       4389
        ┌───────────────────────────┬───────┬──────────┐
        │ 13 rows                   │unused │ 1 row    │
        └───────────────────────────┴───────┴──────────┘
          page 0: written whole, 4096 bytes   page 1: only its 1 row
```
So the size alone tells the row count, with lesson 09's `/` and `%`:
- `size / 4096` = the **whole pages**: each holds 13 rows.
- `size % 4096` = the **bytes of the last page**: each 293 of them are one row.

rows = (size / 4096) × 13 + (size % 4096) / 293

| Rows | File size | Whole pages | Bytes of the last page | Rows computed |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | 0 |
| 1 | 293 | 0 | 293 | 0 × 13 + 1 = 1 |
| 13 | 3809 | 0 | 3809 | 0 × 13 + 13 = 13 |
| 14 | 4389 | 1 | 293 | 1 × 13 + 1 = 14 |
| 1300 | 409313 | 99 | 3809 | 99 × 13 + 13 = 1300 |

**A size this program can never write** means the file is **damaged**, or isn't a database file at all:

| Size | Why it's damaged |
|---|---|
| 100 | the bytes of the last page aren't a whole number of rows (100 isn't a multiple of 293) |
| 4096 | a whole last page: this program never writes one. 13 rows end at 3809 |
| 4389, opened with a page limit of 1 | 14 rows, but the table only has room for 13 |

The 4096 is the near-miss: it looks like a perfect page, and the formula would happily say 13 rows. Only the rule "the last page is never written whole" catches it.

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 3a | the 4 table tests and the transcript case `e2e.restart`, before the code | the build **stops**: `no member named 'close' in 'minidb::Table'`. That's the goal of 3a |
| 3b | load on open, save on `close` | `100% tests passed out of 42` |

**Decided for you:**
- **Open = load.** `num_rows_` loses its `{}`. The constructor computes it in the member initializer list, from the file's size with the formula, using a helper in `table.cpp`'s unnamed namespace. For a damaged file, that helper throws `std::runtime_error` with the message `damaged database file '<path>'`. Then the constructor's body reads every page the rows need, each into a new page at the end of `pages_`, from its place in the file. *Why in the initializer list:* lesson 10's **C.49**. The members' order, `max_rows_`, `file_`, `num_rows_`, `pages_`, is now the order things happen: capacity, open, count, read.
- **Close = save.** A new public member function, **`close`** (no parameters, returns nothing, not `const`), writes every page at its place in the file, then `sync`s and closes the file.
- **Bytes in use.** Load and save move exactly the bytes in use of each page: the whole page, or for the last page, up to the end of its last row. That rule is written **once**, in a helper in the unnamed namespace, and both use it (rule 12). *Why exactly those bytes:* the file's size must keep telling the row count.
- **`run_session` calls the table's `close`** on `.exit`, before it returns.
- **Known simplifications:**
  - Rows are saved only on `.exit`. Ctrl-D (end of input) loses every row typed in that session. Lesson 12 saves on every way out. (`e2e.empty_table` ends with end of input, but it has no rows, so it still passes.)
  - A table must not be used after its `close`.
  - Every page is read on open and written on close, even the ones nobody touched. Lesson 14's pager reads a page when it's first needed and writes only the changed ones.
  - A crash in the middle of `close` leaves a half-written file. Crash safety (a rollback journal) is on the README's "Maybe later" list.
  - The row count comes from the file's size. From lesson 16 on, each page records its own row count.

**Left to you:** the helpers' names, and the file names in the tests.

**3a. The tests come first**

*Why:* the tests pin down "survives a restart" and the three damaged sizes before the code exists.

*You end with:* 4 new tests in `table_test.cpp`, suite **`Table`**, a new transcript case, and a build that stops on purpose.

**Job 1: the table tests**

| Test | Setup | Action | Check |
|---|---|---|---|
| `RowsSurviveCloseAndReopen` | a table on a fresh file gets ids 1 to 14 (username `user<id>`, email `user<id>@x.com`) through its `insert`, each checked with `ASSERT_EQ` to return `Success` (it's `[[nodiscard]]`); then `close` | a **new** table opens the same path and runs a select through `execute_statement`, as the other tests do | `split_lines` gives exactly 14 lines; the first is `(1, user1, user1@x.com)`, the last `(14, user14, user14@x.com)` |
| `PartialRowMeansDamagedFile` | a `File` on a fresh path gets 100 zero bytes at offset 0 | a table opens that path | `std::runtime_error` |
| `WholeLastPageMeansDamagedFile` | a `File` on a fresh path gets 1 zero byte at offset 4095, so the file is 4096 bytes | a table opens that path | `std::runtime_error` |
| `MoreRowsThanCapacityMeansDamagedFile` | a table with `max_pages` on a fresh file gets 14 rows (any valid rows, each insert checked), and is closed | a table with a page limit of **1** opens the same path | `std::runtime_error` |

- *Why 14 rows:* row number 13 is the first on page 1, so the file holds one whole page and one partial page.
- *Trap:* `too many arguments provided to function-like macro invocation`: a table built with `{path, 1}` inside `EXPECT_THROW` needs the extra parentheses from [tests that use files](#know-tests-that-use-files).

**Job 2: the transcript case `e2e.restart`**
- *Where:* three new files in `tests/e2e/`, and an `add_test` registered like the other cases.
- *What:*
  - `restart.in`: lesson 05's two inserts (alice, then bob), then `.exit`
  - `restart.reopen.in`: `select`, then `.exit`
  - `restart.expected`: exactly this, with no line break after the last `db > `:
    ```
    db > Executed.
    db > Executed.
    db > db > (1, alice, alice@example.com)
    (2, bob, bob@example.com)
    Executed.
    db > 
    ```
- *Why the third line has two prompts:* the first run's last one (answered by `.exit`), then the second run's first one.
- *How to write the file without a final line break:* `printf 'db > Executed.\ndb > Executed.\ndb > db > (1, alice, alice@example.com)\n(2, bob, bob@example.com)\nExecuted.\ndb > ' > tests/e2e/restart.expected`. Then `tail -c 1 tests/e2e/restart.expected | xxd` prints `00000000: 20`: the last byte is a space (hexadecimal 20), not a line break (`0a`).

✅ `cmake --build build` stops with `no member named 'close' in 'minidb::Table'`, twice.

**3b. Load on open, save on close**

*Why:* now the pages really move between the file and memory.

*You end with:* tables that remember their rows, and refuse damaged files.

**Job 1: the row count**
- *Where:* `table.cpp`, a helper in the unnamed namespace, used in the constructor's initializer list.
- *What:* gets the file's size, the table's capacity in rows and the path; returns the row count, or throws for each of the [three damaged sizes](#know-the-files-size-tells-the-row-count).
- *Trace:*

  | Size | Capacity | Result |
  |---|---|---|
  | 4389 | 1300 | 14 |
  | 4096 | 1300 | throws |
  | 4389 | 13 | throws |

**Job 2: bytes in use, load, save**
- *Where:* `table.cpp`: a second helper, the constructor's body, and the new member function `close` (declared in `table.hpp`).
- *What:* the helper gets a page's index and the row count (at least 1: it's only called for pages that exist), and returns how many bytes of that page are in use: 4096 for every page but the last, and the rows on the last page × 293 for the last one. Load reads that many bytes of each page from its place in the file. Save writes the same bytes back, then syncs and closes.
- *Trace of the helper,* for 14 rows: page 0 → `4096`, page 1 → `293`.

**Job 3: `.exit` saves**
- *Where:* `apps/main.cpp`, `run_session`, the `.exit` case.

✅ `ctest` ends with `100% tests passed out of 42`, in both folders · the *Goal* session works on a fresh `test.db` (its two starts, run once), and `ls -l test.db` then shows `293` bytes · after `ctest`, `build/table_full.db` is `409313` bytes.

**See your row on the disk.** Before you delete `test.db`, look at its bytes with `xxd test.db | head -3` (`xxd` prints a file as hexadecimal, 16 bytes per line):
```
00000000: 0100 0000 0561 6c69 6365 0000 0000 0000  .....alice......
00000010: 0000 0000 0000 0000 0000 0000 0000 0000  ................
00000020: 0000 0000 0011 616c 6963 6540 6578 616d  ......alice@exam
```
Find lesson 08's row format in it: the id `01 00 00 00` at offset 0 (smallest part first), the username's length byte `05` at offset 4, `alice` from offset 5, and the email's length byte `11` (17 in hexadecimal) at offset 37. Then delete `test.db`.

<details><summary>3b, hint 1</summary>How many pages to read? As many as the rows need. Lesson 09's page number of a row helps: the page of the last row, plus one. An empty file needs none.</details>
<details><summary>3b, hint 2</summary>The bytes in use of a page are a smaller view of it: lesson 08's <code>subspan</code>, starting at 0, that many bytes long. The same view works for reading into a page and for writing from it.</details>

---

## Step 4: One place for failures

**Why:** a failed call now throws, and something must catch it and tell the person.

**Done looks like:** `./build/mini-db tests` prints `Error: cannot open 'tests': Is a directory` and exits with `1`. `ctest` ends with `100% tests passed out of 43`.

**Try this first:** run `./build/mini-db tests` (`tests` is a folder):
```
libc++abi: terminating due to uncaught exception of type std::__1::system_error: cannot open 'tests': Is a directory
```
`echo $?` prints `134`. Nobody caught the exception, so the program was stopped the hard way (134 = 128 + 6, the number of the *abort* signal). The message is the library's, not yours. (With GCC on Linux the wording differs, but it names the same type and message.)

### Know: `try` and `catch`
```cpp
int main() {
    try {
        make_album();                                  // the snippet from Step 1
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
- **The `try` block runs normally.** If anything inside it throws, however deep down, the rest of the block is skipped and the first `catch` whose type fits runs. The program then goes on after the `catch`. If nothing throws, the `catch` never runs.
- **Catch by `const&`.** *Why:* nothing is copied, and the full message is kept (Core Guidelines **E.15**: *Throw by value, catch exceptions from a hierarchy by reference*).
- **A family of exceptions.** A `std::system_error` is a kind of `std::runtime_error`, which is a kind of `std::exception` (`<exception>`, the most general one). A `catch` for a general kind also takes every more specific kind:
  ```
  std::exception            .what()
    └─ std::runtime_error
         └─ std::system_error   + the error number
  ```
  How to make a new member of such a family comes in lesson 24.
- **Catch only where you can act** (Core Guidelines **E.17**: *Don't try to catch every exception in every function*). In this program, the only thing to do about a database that can't be used is to tell the person and stop, and only `main` can do that. The code in between lets exceptions pass through. (more: [cppreference: try block](https://en.cppreference.com/w/cpp/language/try))

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 4a | the test `e2e.open_directory` | it **fails**: `Required regular expression not found`, and its output ends with `exit code 134`. That's the goal of 4a |
| 4b | one `try`/`catch` in `main` | `100% tests passed out of 43` |

**Decided for you:**
- **One `try`, around the call to `run_session` only.** Its one `catch` takes `const std::exception&`, prints `Error: ` and the exception's `what()` to `std::cerr`, and returns `1`. *Why only that call:* the `try` shows exactly what can fail.

| Situation | Prints, to `std::cerr` | Exit code |
|---|---|---|
| no argument, or more than one | `Usage: mini-db <database file>` | `1` |
| the file can't be opened | `Error: cannot open '<path>': <the OS's reason>` | `1` |
| a damaged file | `Error: damaged database file '<path>'` | `1` |
| any other failed call | `Error: <your message>: <the OS's reason>` | `1` |
| `.exit` or end of input | nothing | `0` |

- **`Error: Table full.` stays on `std::cout`.** *Why:* it's the database's answer to a statement, part of the session like `Executed.`; `std::cerr` is for the program itself failing. (`e2e.table_full` also expects it in the normal output.)

**4a. The test comes first**
- *Where:* `CMakeLists.txt`, a new test **`e2e.open_directory`**, after `e2e.usage`.
- *What:* its command is `sh` with `exit_code.sh`, the program's path and `.` (the folder the test runs in, `tests/e2e`). Same working directory as the other cases. Its `PASS_REGULAR_EXPRESSION` is `Error: cannot open '.': Is a directory, exit code 1`.
- *Why that text:* without the `catch`, the library's message is printed instead, and the exit code is 134.

✅ `ctest --test-dir build -R open_directory --output-on-failure` fails with `Required regular expression not found`, and shows `… cannot open '.': Is a directory, exit code 134`.

**4b. The catch**
- *Where:* `apps/main.cpp`, `main`.
- *What:* the `try` around `run_session`, and the `catch` as decided.

✅ `ctest` ends with `100% tests passed out of 43`, in both folders · `./build/mini-db tests; echo $?` prints `Error: cannot open 'tests': Is a directory` and `1`.

---

## Clean up
**Why:** the new code follows the same rules as the old, and rule 20 is new.

**Done looks like:** every row of this table holds, and the output is the same as before.

| Rule | Do exactly this |
|---|---|
| 20: checked calls | every POSIX call in `file.cpp` has its result checked, and a failed one throws `std::system_error` with `errno` |
| 20: messages | every exception's message names what failed. The open's and the damaged file's also name the path |
| 20: one catch | `grep -rn 'catch' include src apps` prints exactly one line, in `apps/main.cpp` |
| 20: errors to `std::cerr` | the usage line and the `Error:` line of the `catch` go to `std::cerr`; everything the session prints goes to `std::cout` |
| 20: the OS in one file | `grep -rl -e unistd -e fcntl include src apps` prints only `src/file.cpp` (`-l` = list only the file names; each `-e` adds one word to look for), and every POSIX call has `::` in front |
| 3: `main` only routes | `main` checks the argument, calls `run_session` inside the `try`, and catches |
| 17: spans | `argv` is used only through its span |
| 19 and 5 | `File`'s constructor is `explicit`, `size` and `read_at` are `const`, `size` is `[[nodiscard]]` |

✅ Same output as before · `ctest` green in both folders.

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed out of 43`
- [ ] the same in `build-asan/`
- [ ] `./build/mini-db; echo $?` prints `Usage: mini-db <database file>` and `1` (checked by `e2e.usage`)
- [ ] rows survive a restart: the *Goal* session on `test.db`, twice (checked by `e2e.restart` and `Table.RowsSurviveCloseAndReopen`)
- [ ] a damaged file is refused (checked by the three `…MeansDamagedFile` tests)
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

<details><summary>2. A database file is 8485 bytes. How many rows does it hold? And a file of 8192 bytes?</summary>
8485 = 2 × 4096 + 293, so 2 × 13 + 1 = 27 rows. 8192 = 2 × 4096 + 0: two whole pages and nothing after them, and this program never writes a whole last page. That file is damaged.
</details>

<details><summary>3. Every <code>pwrite</code> succeeded, and then the power went out. Why can the rows still be lost?</summary>
<code>pwrite</code> only copies the bytes into the OS cache; the OS writes them to the disk later. Only <code>fsync</code> waits until they're really on the disk.
</details>

<details><summary>4. Why does <code>File</code>'s constructor throw instead of returning an outcome?</summary>
A constructor has no return value, so it can't return an outcome. And the failure is the environment's, not the user's: only <code>main</code> can act on it, far up the call chain, and an exception gets it there.
</details>

<details><summary>5. (From lesson 10) Why is <code>size</code> a <code>const</code> member function, but <code>close</code> isn't?</summary>
<code>size</code> only asks the OS a question and leaves the <code>File</code> as it was. <code>close</code> changes it: afterwards <code>fd_</code> is <code>-1</code>.
</details>

<details><summary>6. SQLite keeps its pages in one file too. Name one way its file differs from yours.</summary>
Any of these: SQLite numbers its pages from 1, not 0; its first page starts with a 100-byte header that records the page size and more; and each page records its own row count instead of leaving it to the file's size (this project does that from lesson 16). (more: <a href="https://www.sqlite.org/fileformat.html">SQLite: database file format</a>)
</details>

## Q&A
Questions asked while building this lesson.

**What is the *Type* in `EXPECT_THROW(statement, Type)`?**
The class name of the exception you expect: the name that would go inside `catch (const Type&)`. `EXPECT_THROW` runs the statement inside a `try` and judges what came out. An example outside this project:
```cpp
void check_age(int age) {
    if (age < 0) {
        throw std::invalid_argument{"age can't be negative"};   // <stdexcept>
    }
}

TEST(Age, NegativeAgeThrows) {
    EXPECT_THROW(check_age(-1), std::invalid_argument);
}
```

| The statement… | The test… | GoogleTest prints |
|---|---|---|
| throws `std::invalid_argument` | passes | — |
| throws another type (the test expected `std::out_of_range`) | fails | `Actual: it throws std::invalid_argument with description "age can't be negative".` |
| throws nothing (`check_age(30)`) | fails | `Actual: it throws nothing.` |

A type that is a **kind of** the expected one also passes. `std::system_error` is a kind of `std::runtime_error` (it *derives from* it), so `EXPECT_THROW(…, std::runtime_error)` also accepts a thrown `std::system_error`. Not the other way round: expecting `std::system_error` fails when the code throws a plain `std::runtime_error`. (more: [cppreference: the standard exception types](https://en.cppreference.com/w/cpp/error/exception))

**Can the statement build an object, so its constructor is what throws?**
Yes. Writing the class name and its arguments in braces builds a **temporary**: an object with no name, destroyed at the end of the statement. (When the constructor throws, the object never finishes being built.) No name is needed, because the test only asks whether building it throws.
```cpp
class Ticket {
  public:
    explicit Ticket(int price) {
        if (price < 0) {
            throw std::invalid_argument{"price can't be negative"};
        }
    }
};

TEST(Ticket, NegativePriceThrows) {
    EXPECT_THROW(Ticket{-5}, std::invalid_argument);
}
```
With two arguments, the comma between them isn't inside `( )`, so the macro splits there. For a class `Seat` whose constructor takes a row and a number, `EXPECT_THROW(Seat{-1, 2}, std::invalid_argument)` stops the build with `too many arguments provided to function-like macro invocation`. `EXPECT_THROW((Seat{-1, 2}), std::invalid_argument)` builds. A comma inside a function call's own `( )`, as in `check(Seat{-1, 2})`, is already safe.

## Compare with the reference code
```sh
git diff lesson-10-table-class..lesson-11-persistence
```

## Go deeper (optional)
- Linux manual pages: [`open`](https://man7.org/linux/man-pages/man2/open.2.html) · [`pread`/`pwrite`](https://man7.org/linux/man-pages/man2/pread.2.html) · [`errno`](https://man7.org/linux/man-pages/man3/errno.3.html)
- [cppreference: `std::system_error`](https://en.cppreference.com/w/cpp/error/system_error) · [`std::filesystem::remove`](https://en.cppreference.com/w/cpp/filesystem/remove)
- [Core Guidelines, E: error handling](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-errors)
- [SQLite: atomic commit](https://www.sqlite.org/atomiccommit.html): how a real database uses `fsync`, and what happens when the power fails mid-write
