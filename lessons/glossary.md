# Glossary

Every term the lessons define, in one place. The number is the lesson where it first appears.

## Database
| Term | Means | # |
|---|---|---|
| REPL | Read–Eval–Print Loop: read input → evaluate it → print the result → repeat | 01 |
| prompt | text a program prints to say "your turn, type here" (`db > `) | 01 |
| meta-command | an instruction for the program itself, starting with `.` (`.exit`) | 02 |
| statement | a request about the data (`insert`, `select`) | 03 |
| SQL | Structured Query Language, the standard language for talking to databases | 03 |
| parser | turns text into something the program can work with | 03 |
| executor | acts on a parsed statement | 03 |
| row | one record in a table | 04 |
| column | one named field of a row | 04 |
| schema | the list of columns, with their types and limits | 04 |
| table | a collection of rows that share one schema | 05 |
| append-only | new rows go at the end; nothing is removed | 05 |
| full scan | looking at every row, one after another | 05 |
| module | one part of the program with one job | 06 |
| layer | a module that only talks to the module below it | 06 |
| test | a small program that runs code with a fixed input and checks the result: pass or fail | 07 |
| edge case | an input at the edge of what's allowed (the longest accepted name, the first rejected one) | 07 |
| golden transcript | a recorded session (input + exact output), checked once by a human; the output must match it byte for byte | 07 |
| end to end (e2e) | a test of the whole program, from typed input to printed output | 07 |
| release | a version finished enough to stop at, with a tag (`v0.1`) and a short note | 07 |
| serialize / deserialize | turn a value into a flat sequence of bytes (*serial* = one after another) / rebuild it from them | 08 |
| round trip | serialize, then deserialize; the result equals the start | 08 |
| on-disk format | the exact byte layout a database stores | 08 |
| buffer | a block of bytes set aside to hold data (here the 293 bytes of one row) | 08 |
| field | one part of a row with a fixed size (id 4 bytes, username 32, email 255) | 08 |
| offset | how many bytes from the start of a buffer something **begins**; offset 0 is the first byte | 08 |
| length byte | one byte in front of a text field holding how many of its characters are real text | 08 |
| filler | the zeros after a text, up to the end of its field | 08 |
| buffer overflow | writing past the end of a buffer, over whatever lies after it; C and C++ don't check for it by default | 08 |
| byte order | the order of a number's bytes in memory. **Little-endian** = smallest part first (x86-64, ARM64); **big-endian** = largest first. **Host order** = the machine's own | 08 |
| page | a fixed-size block of bytes (here 4096) that is read and written as a whole | 09 |
| unit of I/O | the smallest amount moved between memory and disk at once (I/O = *input/output*) | 09 |
| row number | a row's position in the table, from 0 in insert order (not its id) | 09 |
| slot | the bytes in a page where one row lives | 09 |
| capacity | the most rows the table can hold | 09 |
| invariant | a promise about an object's members that holds whenever outside code can look at it | 10 |
| interface | the part of a type that other code may use | 10 |
| precondition | what must be true before a function is called, for example "this row exists" | 10 |
| durability | the promise that saved data survives the program ending and a restart | 11 |
| damaged file | a database file whose size this program could never have written; it is refused | 11 |
| database file | the one file that holds the whole database; here page N lives at byte N × 4096 | 11 |
| environment failure | something outside the program goes wrong (the file can't be opened, the disk is full, the file is damaged), as opposed to bad input | 11 |

## C++
| Term | Means | # |
|---|---|---|
| compile | turn one `.cpp` file into an object file | 01 |
| object file | `.o`, machine code that isn't runnable yet | 01 |
| link | join object files + the standard library into an executable | 01 |
| executable | a program you can run | 01 |
| standard library | ready-made code that ships with every C++ compiler | 01 |
| namespace | a named group of names (`std`, short for *standard*) | 01 |
| `::` | "look inside": `std::cout` = the `cout` inside `std` | 01 |
| stream | a flow of characters (`std::cin` in, `std::cout` out; *c*in/*c*out = *character* input/output) | 01 |
| EOF | End Of File: there's no more input (Ctrl-D) | 01 |
| flush | push waiting output to the screen now | 01 |
| literal | a value written directly in code (`"text"`, `'a'`, `42`) | 01 |
| exit code | the number a program ends with; `0` = success | 01 |
| function | a named block of code you can call | 02 |
| parameter | an input of a function | 02 |
| return type | what a function gives back (`void` = nothing) | 02 |
| `enum class` | a type with a fixed list of named values (*enum* = *enumeration*, a numbered list) | 02 |
| `switch` | picks one branch based on a value | 02 |
| `struct` | groups related values (members) into one type (short for *structure*) | 03 |
| member | a value inside a struct, reached with `.` | 03 |
| `std::optional` | holds a value or nothing (`std::nullopt` = *null optional*, the empty one) | 03 |
| fixed-width integer | a whole-number type with an exact size. `std::uint32_t` = *unsigned integer, 32 bits, type* | 04 |
| signed / unsigned | can be negative / 0 and up only | 04 |
| bit / byte | one binary digit / 8 bits | 04 |
| string stream | `std::istringstream` (*input string stream*): reads from text like `std::cin` reads from the keyboard | 04 |
| attribute | a note to the compiler in `[[ ]]` | 04 |
| `[[nodiscard]]` | *no discard*: "don't throw away this function's result" | 04 |
| `constexpr` | *constant expression*: a value fixed while compiling, which can never change | 04 |
| `std::size_t` | *size type*: the standard library's type for sizes and counts, never negative | 04 |
| `std::numeric_limits` | *numeric limits*: a number type's limits, e.g. its largest value with `::max()` | 04 |
| macro | an old C text replacement done before compiling, with no type (`UINT32_MAX`) | 04 |
| `static_cast` | an explicit, visible conversion. *Cast* = convert a value to another type; *static* = checked while compiling, not while running | 04 |
| early return | leaving a function as soon as a check fails | 04 |
| `std::vector` | a list that grows (named after the math term for an ordered list of numbers) | 05 |
| `push_back` | "push onto the back": adds an element at the end of a vector | 05 |
| address | the number of a spot in memory | 05 |
| reference | `T&`: another name for an existing variable | 05 |
| `const` reference | `const T&`: read-only access to the caller's variable, no copy | 05 |
| range-based `for` | runs once for every element of a list | 05 |
| declaration | "this exists": a name and type, no body | 06 |
| definition | the actual body | 06 |
| header / source | `.hpp` (*header plus plus*) with declarations and types / `.cpp` (*C plus plus*) with definitions | 06 |
| preprocessor | the step before compiling that edits the text: `#include` pastes a file in, `#ifndef`/`#define` work with macros | 06 |
| include guard | `#ifndef`/`#define`/`#endif` that makes a header count only once | 06 |
| library | compiled code that programs can use | 06 |
| unnamed namespace | `namespace { … }`: its contents are visible only in that one source file | 06 |
| `std::ostream` | *output stream*: anything you can write characters to (`std::cout` is one) | 07 |
| `std::ostringstream` | *output string stream*: collects what you write into a string; `.str()` returns it | 07 |
| `std::to_string` | turns a number into text: `std::to_string(42)` is `"42"` | 07 |
| undefined behavior (UB) | code whose result the C++ standard doesn't define: it may crash, print garbage, or seem to work | 07 |
| `sizeof` | *size of*: how many bytes a type or variable takes, known while compiling | 08 |
| padding | unused bytes the compiler puts between a struct's members | 08 |
| `std::byte` | one raw byte: 8 bits, not a character or a number | 08 |
| `std::to_integer` | *to integer*: reads a `std::byte` as a number | 08 |
| `std::span` | a view (start + count) of elements side by side in memory; owns nothing. Named after the stretch of memory it covers | 08 |
| `std::memcpy` | *memory copy*: copies a given number of raw bytes from one address to another, unchecked | 08 |
| `&x` | the address of variable `x` (`&` before a variable; after a type it means a reference) | 08 |
| `.data()` | the address where a container's, span's or string's elements start | 08 |
| `reinterpret_cast` | reads memory as if it were another type; reading an object as an unrelated type is undefined behavior, so this project never uses it | 08 |
| `std::array` | a list with a fixed size that is part of its type; elements live inside the object | 09 |
| stack | the memory area for the local variables of the running function; given back automatically when the function returns | 09 |
| heap | the memory area for blocks a program asks for while running, of any size; given back by their owner (`std::vector` keeps its elements here) | 09 |
| type alias | a second name for an existing type: `using Page = …;` | 09 |
| `static_assert` | a check while compiling (*static*) that stops the build with a message if false (*assert*) | 09 |
| `/` and `%` on whole numbers | divide and drop the remainder / the remainder alone (*modulo*) | 09 |
| `.fill(value)` | a `std::array` member function: sets every element to `value` | 09 |
| `.front()` / `.back()` | the first / last element of a vector or array | 09 |
| `class` | like `struct`, but members are private unless marked; used when the type keeps an invariant | 10 |
| `public:` / `private:` | access specifiers: the members after them may be used by everyone / only by the type's own member functions | 10 |
| member function | a function declared inside a type, called on an object with `.`; defined as `Type::name` | 10 |
| `const` member function | a member function with `const` after its parameters: it promises not to change the object, and it's the only kind callable through a `const&` | 10 |
| constructor | a member function named like its class, with no return type, that runs when an object is created and makes the invariant true | 10 |
| member initializer list | `: member_{value}` between a constructor's parameters and its body: gives members their starting values | 10 |
| `explicit` | on a one-parameter constructor: stops it from silently converting a value into an object (`Table t = 7;`) | 10 |
| `assert(condition)` | (macro) checks a condition while the program runs; if it's false, prints the condition and the line and stops. For a programmer's mistake, not a user's. Switched off when `NDEBUG` (*no debug*) is defined | 10 |
| `argc` / `argv` | *argument count* (including the program's name) / *argument vector* (the words, `argv[0]` = the program): `main`'s two parameters | 11 |
| `std::cerr` | *character error*: the standard error stream, for error messages; `>` and `\|` don't take it, and it's never held back | 11 |
| exception | a failure carried up past every caller until a `catch` takes it | 11 |
| `throw` | starts an exception: the function stops at once, and so do its callers, until one catches it | 11 |
| `[[noreturn]]` | *no return*: "this function never returns normally; it always throws (or ends the program)" | 11 |
| `try` / `catch` | runs a block / takes an exception thrown anywhere inside that block, if the type fits | 11 |
| `std::exception` | the most general standard exception; every one has `.what()`, its message | 11 |
| `std::runtime_error` | the standard exception for an error found while the program runs (`<stdexcept>`) | 11 |
| `std::system_error` | the standard exception for a failed system call: error number + category + your text (`<system_error>`) | 11 |
| `std::generic_category()` | tells a `std::system_error` that its number is an `errno` value, so it can add the OS's reason to `what()` | 11 |
| uncaught exception | an exception nobody catches: the program is stopped (abort, exit code 134) with the library's message | 11 |
| derives from | is a kind of: `std::system_error` derives from `std::runtime_error`, so a `catch` or `EXPECT_THROW` for `std::runtime_error` also takes a `std::system_error` | 11 |
| temporary | an object with no name, built inside a statement (`Ticket{-5}`) and destroyed at the end of it | 11 |
| `::name` | a name from the global namespace (not inside any namespace), e.g. `::close`, not a member called `close` | 11 |
| global namespace | the names that aren't inside any namespace, like every POSIX function | 11 |
| POSIX | *Portable Operating System Interface*: the standard functions macOS and Linux give programs for files and more | 11 |
| operating system (OS) | the software that runs programs and owns the files and the disk (macOS, Linux) | 11 |
| system call | a call that asks the OS to do something (`open`, `pread`, …) | 11 |
| file descriptor | the small `int` the OS hands out for an open file; `-1` = the call failed | 11 |
| `open` / `close` | (POSIX) open a file and get its descriptor (`O_RDWR` = read and write, `O_CREAT` = create if missing, mode `0644` = owner reads and writes, others read) / give the descriptor back | 11 |
| octal | base 8; a number literal starting with `0` (`0644`) is octal | 11 |
| `.c_str()` | a `std::string` as a *C string* (characters + a zero byte), the form POSIX functions want | 11 |
| `pread` / `pwrite` | (POSIX) *positioned read / write*: move a number of bytes between memory and a given byte offset of a file | 11 |
| `fsync` | (POSIX) *file synchronize*: waits until everything written to a file is on the disk | 11 |
| OS cache | the OS's memory where written bytes wait before it writes them to the disk | 11 |
| `fstat` / `struct stat` | (POSIX) *file status*: `fstat` fills a `struct stat`, which you pass by address, with facts about an open file. Its members start with `st_`; `st_size` is the file's size in bytes, `st_mode` its kind and permissions | 11 |
| `ssize_t` / `off_t` | (POSIX) *signed size type* (a count, or `-1`) / *offset type* (a byte position in a file); both signed | 11 |
| `errno` | *error number*: where the OS stores why the last call failed (`EISDIR` = is a directory) | 11 |
| destructor | `~Name()`: a member function that runs by itself when an object's lifetime ends, also when an exception leaves the block | 12 |
| RAII | *Resource Acquisition Is Initialization*: an object takes a resource in its constructor and gives it back in its destructor | 12 |
| `noexcept` | *no exception*: a promise that a function never throws; if it throws anyway, the program stops at once. Destructors are `noexcept` | 12 |
| resource / leak / lifetime | something borrowed from the OS that must be given back (a file descriptor) / a resource never given back / the time from an object's creation to its destruction | 12 |
| rule of zero | a class whose members manage their own resources declares no destructor (nor copy or move operations) of its own | 12 |
| `static_cast<void>(…)` | marks a result that is ignored on purpose | 12 |
| `std::filesystem::remove` | deletes a file; does nothing if there's none (`<filesystem>`) | 11 |

## Standard headers
`#include <name>` pastes in a file of ready-made names. A header starting with **`c`** is a C header brought into C++: `c` + the C name without `.h` (`stddef.h` → `<cstddef>`).

| Header | The name stands for | Gives you | # |
|---|---|---|---|
| `<iostream>` | **i**nput/**o**utput **stream** | `std::cout`, `std::cin`, `std::cerr` | 01 |
| `<string>` | the type `std::string` | `std::string`, `std::getline` | 01 |
| `<optional>` | the type `std::optional` | `std::optional` (a value, or nothing) | 03 |
| `<sstream>` | **s**tring **stream** | `std::istringstream` (read words out of a string), `std::ostringstream` | 04 |
| `<cstdint>` | **C** **st**andar**d** **int**eger types | `std::uint32_t` and other integers with an exact size | 04 |
| `<cstddef>` | **C** **st**an**d**ard **def**initions | `std::size_t`, `std::byte` | 04 |
| `<limits>` | the limits of number types | `std::numeric_limits` (largest and smallest value of a type) | 04 |
| `<vector>` | the type `std::vector` | `std::vector` (a growable array) | 05 |
| `<ostream>` | **o**utput **stream** | `std::ostream` (the type of `std::cout`), without the rest of `<iostream>` | 07 |
| `<gtest/gtest.h>` | **G**oogle **Test** (not standard; `.h` = header) | `TEST`, `ASSERT_EQ`, `EXPECT_EQ` | 07 |
| `<cstring>` | **C** **string** functions (C's `string.h`) | `std::memcpy`, `std::memset`: raw-byte functions. Not `<string>` | 08 |
| `<cassert>` | **C** **assert** (C's `assert.h`) | `assert` (a macro, so no `std::`) | 10 |
| `<span>` | a span: a stretch of memory | `std::span` (a view of elements side by side) | 08 |
| `<array>` | the type `std::array` | `std::array` (a fixed-size array) | 08 |
| `<algorithm>` | the standard algorithms (ready-made loops) | `std::ranges::fill` (set every element of a range to one value) | 08 |
| `<filesystem>` | the file system | `std::filesystem::remove`, paths | 11 |

## Data structures and algorithms (optional DSA corners)
| Term | Means | # |
|---|---|---|
| DSA | data structures and algorithms | 05 |
| Big-O | how the work grows as the data grows: O(1) stays the same, O(n) grows in step with n | 05 |
| dynamic array | one block of memory with elements side by side, which moves to a bigger block when full (`std::vector`) | 05 |
| size / capacity | elements in use / elements that fit before the array has to grow | 05 |
| amortized O(1) | usually O(1), sometimes slower, but O(1) on average | 05 |
| linear search | checking elements one by one until a match is found, O(n) | 05 |
| fixed-size records | every record has the same size, so record `r`'s address is computed in O(1) instead of searched for | 09 |

## Tools
| Term | Means | # |
|---|---|---|
| CMake | generates build files from `CMakeLists.txt` | 01 |
| Ninja | a fast build tool that runs the compiler | 01 |
| target | something CMake builds (a program or library) | 01 |
| flag | an option for a tool (`-Wall`, `-Werror`) | 01 |
| pipe | `\|` sends one program's output into another program's input | 01 |
| `PUBLIC` / `PRIVATE` | (CMake) for this target and its users / for this target only | 06 |
| GoogleTest (gtest) | *Google Test*: the C++ test library this project uses | 07 |
| `TEST(Suite, Name)` | defines one GoogleTest test; the suite groups related tests | 07 |
| `EXPECT_EQ` / `ASSERT_EQ` | *expect / assert equal*: on a mismatch the test fails and keeps going / stops at once | 07 |
| `GTest::gtest_main` | GoogleTest's CMake target with a ready-made `main` that runs every test | 07 |
| `FetchContent` | (CMake) *fetch content*: downloads a dependency at configure time and builds it with the project | 07 |
| CTest | CMake's test runner; `ctest --test-dir build` runs every registered test | 07 |
| `enable_testing` / `add_test` / `gtest_discover_tests` | (CMake) turn on CTest / register any command as a test / register every GoogleTest test of a program | 07 |
| generator expression | (CMake) `$<…>`, filled in at build time: `$<TARGET_FILE:mini-db>` = the built program's path | 07 |
| `${NAME}` | (CMake) reads a variable, e.g. `${CMAKE_CURRENT_SOURCE_DIR}`, the folder of the current `CMakeLists.txt` | 07 |
| `sh -c` | runs one line in the standard shell (`sh` = *shell*) | 07 |
| `<` / `>` | input redirection (a program reads a file as if typed) / output redirection (what it prints goes into a file) | 07 |
| `diff` | *difference*: compares two texts line by line; exit code 0 when equal | 07 |
| sanitizer | a compiler option that adds checks to a program and stops it at the first error | 07 |
| ASan / UBSan | *AddressSanitizer* (memory errors) / *UndefinedBehaviorSanitizer* (other undefined behavior) | 07 |
| `-fsanitize=…` / `-fno-omit-frame-pointer` / `-fno-sanitize-recover=all` | turn sanitizers on / keep readable call reports / stop at the first UBSan error instead of carrying on | 07 |
| `CMAKE_CXX_FLAGS` | (CMake) flags for every C++ compile and link of every target | 07 |
| `INTERFACE` library | (CMake) a target with no sources that only carries settings for the targets using it (`minidb_warnings`) | 07 |
| `-Wshadow` / `-Wconversion` / `-Wsign-conversion` / `-Wold-style-cast` / `-Wimplicit-fallthrough` | warn on a name hiding another / a conversion that may lose data / may flip a sign / a C-style cast / a `case` running into the next | 07 |
| clang-format | the Clang project's formatter; reads `.clang-format`. `-i` rewrites in place, `--dry-run --Werror` only reports | 07 |
| `EXPECT_THROW(statement, Type)` | the test fails unless the statement throws an exception of that type | 11 |
| `set_tests_properties` / `PASS_REGULAR_EXPRESSION` | (CMake) sets a test's properties / the test passes when its output (stdout + stderr) contains the text; the exit code is ignored | 11 |
| regular expression | a search pattern for text; plain letters match themselves | 11 |
| `${CMAKE_CURRENT_BINARY_DIR}` | (CMake) the build folder that belongs to the current `CMakeLists.txt` | 11 |
| `$@` / `2>&1` / `$( … )` / `$?` | (shell) all the script's arguments / send standard error where standard output goes / the output of a command / the exit code of the last command | 11 |
| shell script | a file of shell commands, run with `sh <file> <arguments…>`; `$1` = its first argument, `name=value` / `$name` = store / read a variable | 11 |
| `rm -f` / `[ -f file ]` | *remove* a file, with no error if it's missing (*force*) / true when the file exists | 11 |
