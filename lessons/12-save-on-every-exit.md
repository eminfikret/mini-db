# 12. Save on every exit

## Goal
The rows are saved however the session ends, with `.exit` or with the end of the input (Ctrl-D), and every open file is closed on every path, even when an exception flies:
```
$ ./build/mini-db test.db
db > insert 1 alice alice@example.com
Executed.
db >                                   ← Ctrl-D here
$ ./build/mini-db test.db
db > select
(1, alice, alice@example.com)
Executed.
db > .exit
```
`ctest` ends with `100% tests passed out of 45`.

**New in this lesson:** destructors · RAII (*Resource Acquisition Is Initialization*) · `noexcept` · *small tool:* `static_cast<void>` to ignore a result on purpose

**Builds on:** `File`, `close`, exceptions, `run_session` and `run_case.sh` (lesson 11) · constructors and the member initializer list (10) · `{ }` blocks and scope (05).

## Where the rows are when the program ends: now and later
| Lesson | `.exit` | end of input (Ctrl-D) | open files |
|---|---|---|---|
| 11 | saved | **lost** | stay open until the program ends, unless `close` runs |
| **12 (this one)** | saved | saved | closed automatically, on every path |
| 13 | saved | saved | and a `File` can't be copied any more |

| Word | Means |
|---|---|
| **resource** | something a program borrows from the operating system and must give back: here, a file descriptor |
| **leak** | a resource that's never given back |
| **lifetime** | the time from an object's creation to its destruction |

## How the pieces connect (end of this lesson)
```
run_session   creates the table · run_loop(table) · table.flush()   ← one place, for every way out
run_loop      the REPL loop: returns on .exit and at the end of the input
Table         flush: writes every page, then syncs        (no close: the File closes itself)
File          destructor: closes the descriptor           (no close member any more)
```

---

## Step 1: The file closes itself

**Why:** in lesson 11, every path that skips `close` keeps a descriptor open: a test that never closes, and a table whose constructor throws on a damaged file.

**Done looks like:** a new test proves that a destroyed `File` gives its descriptor back. `ctest` ends with `100% tests passed out of 44`.

**Try this first:** run the lamp toy in [destructors](#know-destructors), and predict its output before you run it.

### Know: destructors
A **destructor** is a member function that runs by itself when an object's lifetime ends. Its name is the class's name with `~` (*tilde*, read as "not") in front, and it has no parameters and no return type. An object made in a `{ }` block ends at the block's closing `}`; several end in reverse order of creation.

**Predict, then run** (save it as `lamp.cpp` outside the project, then `c++ -std=c++20 lamp.cpp -o lamp && ./lamp`):
```cpp
#include <iostream>
#include <stdexcept>
#include <string>

class Lamp {
  public:
    explicit Lamp(const std::string& room) : room_{room} { std::cout << room_ << ": on\n"; }
    ~Lamp() noexcept { std::cout << room_ << ": off\n"; }

  private:
    std::string room_;
};

void visit_kitchen() {
    const Lamp lamp{"kitchen"};
    throw std::runtime_error{"the milk is gone"};
}

int main() {
    {
        const Lamp lamp{"hall"};
        std::cout << "reading in the hall\n";
    }
    try {
        visit_kitchen();
    } catch (const std::exception& error) {
        std::cout << "caught: " << error.what() << '\n';
    }
}
```
<details><summary>Answer</summary>

```
hall: on
reading in the hall
hall: off
kitchen: on
kitchen: off
caught: the milk is gone
```
The kitchen lamp goes off **before** the `catch` runs: the exception left `visit_kitchen`, which ended the lamp's lifetime on the way out.
</details>

- **On every path:** a destructor runs at the end of a block, at a `return`, and when an exception leaves the block.
- **Members too:** when an object dies, the destructors of its members run. And when a constructor throws, the members it had already built are destroyed.

**Predict, then run:** add this class to the toy, and replace its `main`. The room's constructor throws after its lamp member was built:
```cpp
class Room {
  public:
    explicit Room(int windows) : lamp_{"attic"} {
        if (windows == 0) {
            throw std::runtime_error{"a room needs a window"};
        }
    }

  private:
    Lamp lamp_;
};

int main() {
    try {
        const Room attic{0};
    } catch (const std::exception& error) {
        std::cout << "caught: " << error.what() << '\n';
    }
}
```
<details><summary>Answer</summary>

```
attic: on
attic: off
caught: a room needs a window
```
The room never existed, but its lamp did, so the lamp is switched off.
</details>

(more: [learncpp 15.4: Introduction to destructors](https://www.learncpp.com/cpp-tutorial/introduction-to-destructors/))

### Know: RAII
**RAII** (*Resource Acquisition Is Initialization*): an object takes a resource in its constructor and gives it back in its destructor. Then the giving back can't be forgotten, on any path (Core Guidelines **R.1**: *Manage resources automatically using resource handles and RAII*).

| | Without RAII (lesson 11) | With RAII |
|---|---|---|
| who closes the file | whoever remembers to call `close` | `File`'s destructor |
| a test that never closes | the descriptor stays open | closed at the test's end |
| `Table`'s constructor throws on a damaged file | `file_` stays open | `file_` is a built member, so it's destroyed and closes |
| what `Table` must write for this | `close` on every path | nothing: its member does it |

**The rule of zero:** a class whose members manage their own resources declares no destructor of its own, because the members' destructors already do the work (Core Guidelines **C.20**: *If you can avoid defining default operations, do*). `Table` is such a class.

**Descriptors are numbered.** POSIX promises that `open` returns the **lowest number not in use**. So if a file is opened and closed, the next `open` gets the same number back. If it isn't closed, the next `open` gets a bigger one. That's how a test can see a leak. (more: [cppreference: RAII](https://en.cppreference.com/w/cpp/language/raii))

### Know: `noexcept`
**`noexcept`** (*no exception*) is a promise: this function never throws. If it throws anyway, the program stops at once. A destructor is `noexcept` even when you don't write it (unless a member's destructor can throw), and the Core Guidelines ask you to write it anyway, so the promise is visible (**C.37**: *Make destructors noexcept*).

This toy breaks the promise on purpose. Save it as `fuse.cpp`, with the Lamp toy's three includes, and build it the same way. It compiles with a warning, then stops, and `echo $?` prints `134`:
```cpp
class Fuse {
  public:
    ~Fuse() noexcept { throw std::runtime_error{"blown"}; }
};

int main() {
    try {
        const Fuse fuse{};
    } catch (const std::exception& error) {
        std::cout << "caught: " << error.what() << '\n';
    }
}
```
```
warning: '~Fuse' has a non-throwing exception specification but can still throw [-Wexceptions]
libc++abi: terminating due to uncaught exception of type std::runtime_error: blown
```
The `catch` never runs. **So a destructor must never fail** (Core Guidelines **C.36**: *A destructor must not fail*). A failure it can't report, it ignores, on purpose and with a comment saying why. **`static_cast<void>(…)`** marks a result that's ignored on purpose: the reader sees the choice wasn't forgotten. (more: [cppreference: noexcept specifier](https://en.cppreference.com/w/cpp/language/noexcept_spec))

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 1a | the test `DestructorGivesTheDescriptorBack`, before the destructor exists | it **fails**: `after` is one bigger than `before`. That's the goal of 1a |
| 1b | `File`'s destructor | `100% tests passed out of 44` |

**Decided for you:**
- **`File` gets a destructor,** declared `noexcept` in `file.hpp`, right after the constructor, and defined right after the constructor in `file.cpp`. It closes the descriptor with `::close`, and ignores the result with `static_cast<void>`, with a one-line comment why: a destructor can't report a failure. *Why that's safe:* code that needs its data on the disk calls `sync` first, and Step 2's `flush` does.
- **`File::close` is deleted.** *Why:* closing is the destructor's job now, and a second way to close would leave the destructor closing a descriptor that's already closed.
- **`Table` gets no destructor.** Its `file_` member closes itself.
- **The test may use POSIX calls.** Rule 20 keeps the OS out of `include`, `src` and `apps`; a test that checks what the OS sees may call it directly.

**1a. The test comes first**
- *Where:* `tests/file_test.cpp`, suite `File`, a new test **`DestructorGivesTheDescriptorBack`**. Add the includes `<fcntl.h>` and `<unistd.h>`.
- *What,* in this order:
  1. *Setup:* a fresh path. Open it with `::open` (`O_RDWR | O_CREAT`, mode `0644`), store the number as `before`, and close it again with `::close`. Check each call with `ASSERT_…`: `before` isn't `-1`, and `::close` returns `0`.
  2. *Action:* in its own `{ }` block, create a `File` on that path. The block ends right after it.
  3. *Check:* open the path again with `::open` (`O_RDWR`), as `after`. Check that it isn't `-1`, then `EXPECT_EQ(after, before)`, then close it, checking that `::close` returns `0`.
- *Why it works:* `before`'s number is free again after its `close`, so the `File` gets that same number. Only if the `File` gives it back does `after` get it a third time.

✅ The test fails, with real numbers like:
```
Expected equality of these values:
  after
    Which is: 4
  before
    Which is: 3
```

**1b. The destructor**
- *Where:* `file.hpp` (the declaration; delete `close`) and `file.cpp` (the definition; delete `close`'s definition).
- *Trap 1:* `Undefined symbols for architecture x86_64: "minidb::File::~File()"` (`arm64` on Apple silicon): the destructor is declared but never defined. It's a link error, not a compile error.
- *Trap 2:* `function previously declared with an explicit exception specification redeclared with an implicit exception specification`: `noexcept` is in the header but not on the definition in `file.cpp`. It's a warning (`-Wimplicit-exception-spec-mismatch`) that `-Werror` turns into an error. Write it in both places.
- *Trap 3:* `no member named 'close' in 'minidb::File'`, in `table.cpp`: `Table::close` still calls it. That's Step 2's job, so for now delete only that one line in `Table::close`.

✅ `ctest` ends with `100% tests passed out of 44`, in both folders.

---

## Step 2: Save on every way out

**Why:** a session can end in two ways, `.exit` and the end of the input, and both must save.

**Done looks like:** the *Goal* session works: rows typed before Ctrl-D are there on the next start. `ctest` ends with `100% tests passed out of 45`.

**Try this first:** run `./build/mini-db test.db`, insert alice, and press Ctrl-D (end of input). Start again and `select`: nothing. `ls -l test.db` shows `0` bytes. Only `.exit` saves. Delete `test.db`.

### Know: why saving isn't the destructor's job
The destructor gives back the descriptor on every path. It would be tempting to let it save the pages too, but saving can fail (the disk is full), and a destructor must not fail. A failure it can't report would lose the rows **silently**. So saving stays an ordinary member function that **can** throw, and the code calls it at the one place every normal way out passes through:

| | Can fail? | Where it happens |
|---|---|---|
| saving the pages (`flush`) | yes: it throws, and `main` reports it | called explicitly, once, after the loop ends |
| closing the descriptor | its failure is ignored: the data was synced | the destructor, on every path |

(Core Guidelines **E.16**: *Destructors, deallocation, and swap must never fail*.)

### Your task
**The plan.**

| Part | You do | Then you see |
|---|---|---|
| 2a | the transcript case `e2e.restart_after_eof`, and `RowsSurviveFlushAndReopen` | the build **stops**: `no member named 'flush' in 'minidb::Table'`. That's the goal of 2a |
| 2b | `flush`, and one place for every way out | `100% tests passed out of 45` |

**Decided for you:**
- **`Table::close` becomes `Table::flush`:** it writes every page's bytes in use, then `sync`s. It doesn't close: the `File` does that itself.
- **The loop moves** out of `run_session` into a new helper **`run_loop`**, in `main.cpp`'s unnamed namespace. It gets the table (`minidb::Table&`), prints the prompts and runs statements, and returns on `.exit` and at the end of the input. It doesn't save.
- **`run_session` is now three lines:** create the table, `run_loop(table)`, `table.flush()`. *Why:* both ways out of the loop pass through the one line after it. A second `flush` on the `.exit` path would be the same promise written twice.
- **In the tests, a first table that saves lives in its own `{ }` block** before a second table opens the same file. *Why:* the first table is destroyed, and its file closed, before the second one opens it: the order of a real restart.

**2a. The tests come first**
- *Where:* `tests/table_test.cpp` and `tests/e2e/`.
- *What:*
  1. `RowsSurviveCloseAndReopen` becomes **`RowsSurviveFlushAndReopen`**: the first table lives in its own `{ }` block and calls `flush` instead of `close`. Everything else stays.
  2. `MoreRowsThanCapacityMeansDamagedFile`: the same, its first table in a `{ }` block, with `flush`.
  3. A new transcript case **`e2e.restart_after_eof`**, registered like `e2e.restart`:
     - `restart_after_eof.in`: lesson 05's two inserts, **without** `.exit`
     - `restart_after_eof.reopen.in`: `select`, then `.exit`
     - `restart_after_eof.expected`: exactly the same text as `restart.expected`. *Why:* after the last insert the prompt is printed, then the input ends instead of `.exit`, and neither prints anything more.

✅ `cmake --build build` stops with `no member named 'flush' in 'minidb::Table'`, twice.

**2b. One place for every way out**
- *Where:* `table.hpp` and `table.cpp` (`close` renamed to `flush`), `apps/main.cpp` (`run_loop`, then `run_session`).
- *What:* the `.exit` case in `run_loop` only returns. `run_session` creates the table, runs the loop, then flushes.
- *Trace:*

  | The session ends with | `run_loop` returns because | then |
  |---|---|---|
  | `.exit` | the `.exit` case returns | `run_session` flushes |
  | Ctrl-D | `std::getline` fails, so the `while` ends | `run_session` flushes |
  | a failed call (an exception) | the exception passes through | no flush; the file still closes; `main` prints `Error: …` |

✅ `ctest` ends with `100% tests passed out of 45`, in both folders · the *Goal* session works on `test.db`, and `ls -l test.db` then shows `293` bytes. Delete `test.db`.

<details><summary>2b, hint</summary>Most of <code>run_session</code> moves into <code>run_loop</code> unchanged. Only the table's creation stays behind, and the flush is added after the call.</details>

---

## Clean up
**Why:** rule 21 is new: who gives a resource back, and what may fail.

**Done looks like:** every row holds, and the output is the same as before.

| Rule | Do exactly this |
|---|---|
| 21: RAII | `grep -rn '::close' include src apps` prints one line, in `File`'s destructor |
| 21: destructors never fail | `File`'s destructor is `noexcept` in both places, and ignores `::close`'s result with `static_cast<void>` and a comment |
| 21: what can fail is called explicitly | `grep -rn 'flush()' apps` prints one line, in `run_session` |
| 20: one catch | still exactly one `catch`, in `main` |
| 21: rule of zero | `Table` declares no destructor |

✅ Same output as before · `ctest` green in both folders.

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed out of 45`
- [ ] the same in `build-asan/`
- [ ] rows typed before Ctrl-D survive a restart (checked by `e2e.restart_after_eof`)
- [ ] rows survive `.exit` and a restart, as before (checked by `e2e.restart` and `Table.RowsSurviveFlushAndReopen`)
- [ ] a destroyed `File` gives its descriptor back (checked by `File.DestructorGivesTheDescriptorBack`)
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–21 hold

## Check yourself
Answer before opening.

<details><summary>1. A function creates a <code>File</code>, then a statement in it throws. Is the descriptor closed?</summary>
Yes. The exception ends the function, which ends the <code>File</code>'s lifetime, so its destructor runs and closes the descriptor.
</details>

<details><summary>2. Why doesn't the destructor save the pages?</summary>
Saving can fail, and a destructor must not fail: it can't throw, so a failed save would be lost silently. <code>flush</code> can throw, and <code>main</code> reports it.
</details>

<details><summary>3. A table's constructor throws, because the file is damaged. Which destructors run?</summary>
The destructors of the members that were already built: <code>max_rows_</code> (nothing to do) and <code>file_</code>, which closes the file, plus <code>num_rows_</code> and <code>pages_</code> if the throw came from the constructor's body. The table itself never existed, so no table destructor runs.
</details>

<details><summary>4. (From lesson 11) Why does <code>flush</code> call <code>sync</code>?</summary>
<code>pwrite</code> only copies the bytes into the OS cache. <code>sync</code> waits until they're on the disk, so a power cut after <code>flush</code> loses nothing.
</details>

<details><summary>5. What goes wrong if you copy a <code>File</code> now?</summary>
Both copies hold the same descriptor number, so both destructors close it: the second close hits a number that's already closed, or, worse, one the OS has since given to another file. Lesson 13 makes the copy a build error.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-11-persistence..lesson-12-save-on-every-exit
```

## Go deeper (optional)
- [Core Guidelines, R: resource management](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-resource)
- [CppCon 2019, Arthur O'Dwyer: Back to Basics: RAII and the Rule of Zero](https://www.youtube.com/watch?v=7Qgd9B1KuMQ)
