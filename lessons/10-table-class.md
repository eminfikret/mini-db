# 10. Table as a class

## Goal
Only the table's own functions can change the table's data. Today any code can set `num_rows` or touch `pages` and silently lose rows. Lesson 11 saves these pages to a file, so a broken table would then be a broken file.

The program prints exactly what it printed before, and `ctest` still ends with `100% tests passed out of 33`. What's new is what the compiler refuses:
```
error: 'num_rows_' is a private member of 'minidb::Table'
```
(Error messages in this lesson are Clang's. GCC, another compiler, words them differently.)

**New in this lesson:** `class` with `private` members · `const` member functions · constructors (with `explicit`) · *clean-up tool:* `assert`

**Builds on:** `enum class` outcomes and `[[nodiscard]]` (lesson 04) · passing by `&` and `const&` (05) · declarations in the header, definitions in the source file, unnamed namespaces (06) · GoogleTest and `-Wshadow` (07) · `Page`, `page_number`, `byte_offset`, `ExecuteOutcome` (09).

## Where the rows are protected: now and later
| Lesson | Who can change the table's pages |
|---|---|
| 09 | any code that has the table |
| **10 (this one)** | only the functions that belong to `Table` |
| 11 | the same functions, which then also read the pages from a file and write them back |

## Words
| Word | Means |
|---|---|
| **invariant** | a promise about an object's data that holds whenever other code can look at it. *Invariant* = "doesn't vary" |
| **interface** | the part of a type that other code may use |
| **precondition** | what must be true **before** a function is called, for example "this row exists" |

The table's invariant has two parts:
- `num_rows_` is never more than the table's capacity.
- `pages_` holds exactly the pages those rows need: no page for 0 rows, one for 1 to 13 rows, two for 14.

## How the pieces connect (end of this lesson)
```
main.cpp, tests
   │  create a table with a page limit, then call execute_statement
   ▼
execute_statement ── insert ──▶ table.insert(row)
                  └─ select ──▶ execute_select ──▶ table.num_rows()
                                               ──▶ table.row_at(row number)
   ─────────────── only the functions below may touch the data ───────────────
class Table
   public:    constructor · insert · num_rows · row_at
   private:   max_rows_ · num_rows_ · pages_
```

---

## Step 1: Private data

**Why:** when only a few functions can change the data, only those few functions can break it.

**Done looks like:** 33 tests pass as before, but a line like `table.num_rows_ = 0;` outside the table stops the build:
```
Table before (lesson 09)          Table after (this step)
  struct: everyone may use          public:   insert · num_rows · row_at
    num_rows                        private:  num_rows_
    pages                                     pages_
```

**Try this first:** in `tests/table_test.cpp`, find `SelectPrintsRowsInInsertOrder`. Between the insert of alice and the insert of bob, add this line:
```cpp
table.num_rows = 0;
```
Predict what select prints at the end, then build and run `ctest --test-dir build --output-on-failure`.
<details><summary>Answer</summary>

```
Expected equality of these values:
  oss.str()
    Which is: "(2, bob, bob@x.com)\n"
  "(1, alice, alice@x.com)\n(2, bob, bob@x.com)\n"
```
Alice is gone. The table believed it was empty, so it wrote bob into slot 0, on top of alice. Nothing crashed and no insert reported a problem: the row was lost in silence.
</details>

Delete the line again.

### Know: `class`, `public:` and `private:`
A **`class`** is declared like a `struct`. The difference is that its members are private unless you say otherwise. Two labels say who may use the members that come after them:

| Label | Who may use those members |
|---|---|
| `public:` | all code |
| `private:` | only the functions that belong to the class |

A **member function** is a function that belongs to a type. You call it on an object with `.`, as in `text.size()`.

**Predict, then run** (save it as `toy.cpp` outside the project, then `c++ -std=c++20 toy.cpp -o toy && ./toy`). What does it print?
```cpp
#include <iostream>

class Volume {
  public:
    void turn_up();
    [[nodiscard]] int level() const;

  private:
    int level_{9};                      // invariant: never above 10
};

void Volume::turn_up() {                // Volume:: = "belongs to Volume"
    if (level_ < 10) {
        level_++;
    }
}

int Volume::level() const { return level_; }

void show(const Volume& volume) { std::cout << volume.level() << '\n'; }

int main() {
    Volume speaker{};
    speaker.turn_up();
    speaker.turn_up();
    show(speaker);
}
```
<details><summary>Answer</summary>
It prints <code>10</code>. The second <code>turn_up</code> changes nothing, because the function protects the limit.
</details>

Then add `speaker.level_ = 99;` before `show(speaker);`. The build stops with `'level_' is a private member of 'Volume'`. Remove the line again.

What to notice in the toy:
- **Declarations** are in the class, **definitions** after it. In a project, the class goes in the header and the definitions in the source file (rule 13).
- **`Volume::`** in front of the name is needed in the definition. Without it, the compiler takes the function for a separate one that has nothing to do with `Volume`, and it doesn't know what `level_` is.
- **Inside a member function,** `level_` means "the `level_` of the object I was called on". There's no `speaker.` in front.
- **The `_` at the end** marks private data. It lets the function `level` and the data `level_` exist side by side.

**When to use which:** a `struct` when any combination of values is fine, like a `Row`. A `class` when the members must agree with each other, like `num_rows_` and `pages_` (Core Guidelines [C.2](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-struct): *Use `class` if the class has an invariant; use `struct` if the data members can vary independently*). (more: [learncpp 14.5: Public and private members](https://www.learncpp.com/cpp-tutorial/public-and-private-members-and-access-specifiers/))

### Know: `const` member functions
`level()` has the word `const` after its brackets. It's a promise: **this function doesn't change the object.** The compiler checks the promise inside the function, and it uses it outside:

| You have the object as | You may call |
|---|---|
| `Volume&` | every public member function |
| `const Volume&` | only the `const` ones |

**Try it:** in `show`, add `volume.turn_up();` before the `std::cout`. The build stops, because `show` promised not to change the volume and `turn_up` makes no such promise:
```
'this' argument to member function 'turn_up' has type 'const Volume', but function is not marked const
```
(`this` is the object the function was called on, here `volume`.)

You need this now: `execute_select` gets the table as `const Table&`. So every function it calls on the table must be `const` (Core Guidelines [Con.2](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rconst-fct): *By default, make member functions `const`*). (more: [learncpp 14.4: Const member functions](https://www.learncpp.com/cpp-tutorial/const-class-objects-and-const-member-functions/))

Delete the toy.

### Your task
**The plan.** Two parts:

| Part | You do | Then you see |
|---|---|---|
| 1a | two tests ask the table for its row count, instead of reading `pages` | the build **stops** in `table_test.cpp`. That's the goal of 1a |
| 1b | `Table` becomes a class with three functions | `100% tests passed out of 33`, in both build folders |

**The three member functions:**

| Function | Gets | Returns, all `[[nodiscard]]` | Does | `const`? |
|---|---|---|---|---|
| **`insert`** | the row (`const Row&`) | an `ExecuteOutcome` | what `execute_insert` does today | no, it adds a row |
| **`num_rows`** | nothing | `std::size_t` | says how many rows the table holds | yes |
| **`row_at`** | a row number (`std::size_t`) | the `Row`, a new object | finds that row's slot and deserializes it | yes |

**Decided for you** (build exactly this):
- **Private data:** `num_rows_` and `pages_`. They are lesson 09's two members, with their `{}`, under new names.
- **`public:` comes first,** then `private:`. *Why:* someone who reads the header wants to know what they can call.
- **`execute_insert` disappears.** Its code becomes `Table::insert`, and `execute_statement` returns what `table.insert(…)` returns.
- **`execute_select` stays** a helper in the unnamed namespace. *Why:* printing is not the table's job.
- **`page_number` and `byte_offset` stay** where they are. *Why:* they only need a row number, not a table.

**Left to you:** the names of parameters and local variables.

**1a. The tests stop looking inside**

*Why:* a test should check what the table promises, not how it stores it. After this step, `pages` is private anyway.

*You end with:* two changed checks in `tests/table_test.cpp`. The build then stops on purpose.

| Test | Remove the check on `table.pages.size()` | Put in its place an `EXPECT_EQ` that `table.num_rows()` is |
|---|---|---|
| `RowsCrossThePageBoundary` | `2u` | `minidb::rows_per_page + 1`: the table counts the same rows that select prints |
| `InsertIntoFullTableFails` | `minidb::max_pages` | `minidb::max_rows`: the refused row was not counted |

✅ The build stops, once for each of the two checks, with `called object type 'std::size_t' (aka 'unsigned long') is not a function or function pointer`. Today `num_rows` is a number, and you can't call a number.

**1b. `Table` becomes a class**

*Why:* this is the change itself. The data moves behind three functions.

*You end with:* the same 33 tests passing, and no code outside `Table` that can touch its data.

**Job 1: the class**
- *Where:* `include/minidb/table.hpp`, replace the struct `Table`.
- *What:* the three declarations after `public:`, the two data members after `private:`.
- *Order:* `ExecuteOutcome` must now come **before** `Table`, because `insert` returns one.
- *Includes:* add `row.hpp`, because the class uses `Row` (rule 10).
- *Trap:* `'insert' is a private member of 'minidb::Table'` means the `public:` label is missing.

**Job 2: the three definitions**
- *Where:* `src/table.cpp`, inside `namespace minidb` but **after** the unnamed namespace ends. *Why:* a function that belongs to `minidb::Table` is defined in `namespace minidb` itself. The unnamed namespace is a different one, and the compiler refuses the definition there.
- *What:* move `execute_insert`'s code into `Table::insert`, and the part of `execute_select` that turns a row number into a `Row` into `Table::row_at`. `num_rows` returns `num_rows_`. The names change like this:

  | In lesson 09 | Inside a member function |
  |---|---|
  | `table.num_rows` | `num_rows_` |
  | `table.pages` | `pages_` |

- *`[[nodiscard]]`* is written only in the header. `const` is written in **both** places.
- *Trap 1:* `use of undeclared identifier 'num_rows_'` (or `'pages_'`), or `non-member function cannot have 'const' qualifier`: the `Table::` in front of the function's name is missing.
- *Trap 2:* `out-of-line definition of 'num_rows' does not match any declaration in 'minidb::Table'`: the header says `const` and the source doesn't, or the other way round.

**Job 3: the callers**
- *Where:* `src/table.cpp`, `execute_select` and `execute_statement`.
- *What:* select goes through every row number from 0 while it is below `table.num_rows()`, gets each row from `table.row_at(…)`, and prints it exactly as before. For an insert, `execute_statement` returns the outcome of `table.insert(…)`.
- *Trap 1:* `reference to non-static member function must be called`: the `()` after `num_rows` is missing.
- *Trap 2:* `'this' argument to member function 'num_rows' has type 'const Table', but function is not marked const`: the `const` is missing, in the header and the source.

✅ Build and test both folders, as in lesson 07. Each ends with `100% tests passed out of 33`:
```sh
cmake --build build && ctest --test-dir build --output-on-failure
cmake --build build-asan && ctest --test-dir build-asan --output-on-failure
```

✅ The line from the experiment no longer works: add `table.num_rows_ = 0;` to the same test as before, and the build stops with `'num_rows_' is a private member of 'minidb::Table'`. Delete it again.

<details><summary>1b, hint 1</summary>The class has the same shape as <code>Volume</code>: labels, declarations, data with a <code>_</code>. Start with <code>num_rows</code>, the shortest one, and compare it with <code>level</code>.</details>
<details><summary>1b, hint 2</summary><code>row_at</code> is the inside of select's loop without the printing: pick the page, cut out the slot, deserialize it, and return the row.</details>

---

## Step 2: Every table gets its own capacity

**Why:** the capacity is one constant for the whole program, so testing "the table is full" takes 1300 inserts. If each table gets its own limit, a test can make a small table.

**Done looks like:** `InsertIntoFullTableFails` fills a table of **one** page, and the program keeps its 100 pages:
```
test:  page limit 1     →  room for 13 rows    →  insert 14 is refused
main:  page limit 100   →  room for 1300 rows  →  insert 1301 is refused
```

### Know: constructors
A **constructor** is a member function that runs when an object is created. It has the name of the class and no return type. Its job is to make the invariant true from the first moment (Core Guidelines [C.40](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-ctor): *Define a constructor if a class has an invariant*).

**Predict, then run.** What does it print, and which line looks strange?
```cpp
#include <iostream>

class Timer {
  public:
    Timer(int minutes);
    [[nodiscard]] int seconds_left() const;

  private:
    int seconds_left_;
};

Timer::Timer(int minutes) : seconds_left_{minutes * 60} {}

int Timer::seconds_left() const { return seconds_left_; }

void show(const Timer& timer) { std::cout << timer.seconds_left() << '\n'; }

int main() {
    const Timer tea{3};
    show(tea);
    show(5);
}
```
<details><summary>Answer</summary>
It prints <code>180</code>, then <code>300</code>. The strange line is <code>show(5)</code>: <code>show</code> wants a <code>Timer</code>, and 5 is a number. The compiler silently made a 5-minute timer out of it.
</details>

The constructor's definition, piece by piece:
```
Timer::Timer(int minutes) : seconds_left_{minutes * 60} {}
└─┬─┘  └─┬─┘└─────┬─────┘   └────────────┬────────────┘ └┘
class  name  parameter      member initializer list:    the body:
                            the members' first values   nothing left to do
```
- **The member initializer list** comes after the `:`. It gives members their first value before the body runs (Core Guidelines [C.49](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-initialize): *Prefer initialization to assignment in constructors*).
- **`seconds_left_` has no `{}`** in the class, because the constructor always sets it. A member that starts the same way in every object keeps its `{}` there, like `level_{9}` in `Volume` (Core Guidelines [C.48](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-in-class-initializer)).
- **`Timer t{};` no longer compiles.** Once a class has a constructor with a parameter, every object must be given that value.

(more: [learncpp 14.10: Constructor member initializer lists](https://www.learncpp.com/cpp-tutorial/constructor-member-initializer-lists/))

### Know: `explicit`
**Try it:** write `explicit` in front of `Timer(int minutes);` in the class, and build again. `show(5)` now stops the build:
```
no matching function for call to 'show'
note: candidate function not viable: no known conversion from 'int' to 'const Timer' for 1st argument
```
**`explicit`** means "only when it's written out". `Timer tea{3}` still works, because it says that it makes a timer. A plain `5` no longer turns into one (Core Guidelines [C.46](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-explicit): *By default, declare single-argument constructors explicit*). (more: [learncpp 14.16: Converting constructors and `explicit`](https://www.learncpp.com/cpp-tutorial/converting-constructors-and-the-explicit-keyword/))

Delete the toy.

### Your task
**The plan.** Two parts:

| Part | You do | Then you see |
|---|---|---|
| 2a | `InsertIntoFullTableFails` uses a table of one page | the build **stops** in that test. That's the goal of 2a |
| 2b | `Table` gets a constructor, and every table gets a page limit | `100% tests passed out of 33`, in both build folders |

**The constructor:**

| Gets | Sets | Body |
|---|---|---|
| the most **pages** this table may have, a `std::size_t` | a new private member **`max_rows_`**: the most **rows** that fit in that many pages | empty |

**Decided for you** (build exactly this):
- **The constructor is `explicit`** and is the first thing after `public:`.
- **`max_rows_`** is a `std::size_t`, the first member after `private:`, without `{}`.
- **The constant `max_rows` is removed.** The capacity now belongs to each table. `rows_per_page` and `max_pages` stay.
- **`max_pages` is now the program's choice:** `main` creates its table with it.

**Left to you:** the parameter's name, except `max_pages` (job 1's trap says why).

**2a. A full table after 13 inserts**

*Why:* the rule is "a full table refuses the next row", whatever its size. A small table shows that just as well as a big one, and `e2e.table_full` still checks the program's real 1300.

*You end with:* one changed test, `InsertIntoFullTableFails`. Then the build stops on purpose.

| In the test | Before | After |
|---|---|---|
| the table | `table{}` | `table{1}`: a limit of one page |
| the three places that say | `minidb::max_rows` | `minidb::rows_per_page`: one page holds exactly that many rows |

*Why `rows_per_page` and not 13:* the test must stay right if the page size changes (rule 15).

✅ The build stops with `no matching constructor for initialization of 'minidb::Table'`.

**2b. The constructor**

*Why:* it's the one place where a table learns its limit, so no table can exist without one.

*You end with:* every table in the program and the tests created with a page limit.

**Job 1: the class and the constructor**
- *Where:* `table.hpp` for the declaration and `max_rows_`, `table.cpp` for the definition, right after the unnamed namespace ends.
- *What:* the constructor turns pages into rows. Two examples: a limit of 1 gives 13 rows, a limit of 100 gives 1300.
- *Then:* `insert` compares with `max_rows_`, and the constant `max_rows` goes away.
- *Trap 1:* `declaration shadows a variable in namespace 'minidb'`: the parameter is called `max_pages`, like the constant, and hides it. Choose another name.
- *Trap 2:* `unused parameter`: the member initializer list is missing.

**Job 2: the tables**
- *Where:* `main.cpp`, and the five other tests in `table_test.cpp`.
- *What:* each `table{}` becomes `table{minidb::max_pages}`.
- *Trap:* three tests fail, `ThousandInsertsAreAllSelected` among them, because an insert returned `TableFull` too early (shown as `4-byte object <01-00 00-00>`). The constructor stored the number of pages, not of rows.

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 33`, and the same in `build-asan`.

✅ `explicit` works: add `minidb::Table seven = 7;` to any test, and the build stops with `no viable conversion from 'int' to 'minidb::Table'`. Delete it again.

<details><summary>2b, hint 1</summary>The constructor has the same shape as <code>Timer</code>'s: it gets one unit (minutes) and stores another (seconds). Here the units are pages and rows.</details>
<details><summary>2b, hint 2</summary>The capacity is the same calculation the constant <code>max_rows</code> did in lesson 09, with the parameter in place of <code>max_pages</code>.</details>

---

## Clean up

**Why:** `row_at` trusts its caller. With one row in the table, `row_at(5)` reads an unused slot and returns a row with id 0 and empty texts, as if it were real.

**Done looks like:** a wrong row number stops the program at once and names the broken promise. The 33 tests pass as before.
```
Assertion failed: (row_number < num_rows_), function row_at, file table.cpp, line 50.
```

### Know: `assert`
**`assert(condition);`** (*assert* = state that something is true) checks the condition while the program runs. If it's false, the program prints the condition and the line, and stops. It comes from `<cassert>`, and it's a *macro*: a name the compiler replaces with code before it compiles, like `TEST`. Macros belong to no namespace, so there's no `std::` in front.
```cpp
int half(int number) {
    assert(number % 2 == 0);       // the caller promised an even number
    return number / 2;
}
```
`half(10)` returns 5. `half(7)` stops the program with `Assertion failed: (number % 2 == 0), function half, …`. (That's the macOS wording. Linux words it differently, but names the same condition, file and line.)

| The mistake was made by | Example | Use |
|---|---|---|
| the **programmer**: a precondition is broken | asking for row 5 of a table with 1 row | `assert` |
| the **user** | a typo, a full table | an outcome value (lesson 04) |
| checked **before** the program runs | a row must fit in a page | `static_assert` (lesson 09) |

An `assert` can be switched off: a *release build* (the fast version you give to users) usually defines `NDEBUG` (*no debug*), and then the line does nothing. So never put work the program needs inside the brackets. Your two build folders keep it on. (more: [learncpp 9.6: Assert and static_assert](https://www.learncpp.com/cpp-tutorial/assert-and-static_assert/))

### Your task
**Job 1: `row_at` checks its precondition**
- *Where:* `table.hpp`, a short comment above `row_at`'s declaration. Then `table.cpp`, the first line of `Table::row_at`.
- *What:* the comment tells the caller the precondition: the row number must be below `num_rows()`. The `assert` checks it.
- *Which number:* the rows **stored**, not how many fit. A new page is full of empty slots, so "the slot exists" isn't "a row was written there":

  | A table with 1 row | Number | `row_at(5)` passes a check against it? |
  |---|---|---|
  | rows that fit (`max_rows_`) | 13 | yes, and it reads an empty slot ❌ |
  | slots in the pages it has | 13 | yes, the same mistake ❌ |
  | rows stored (`num_rows_`) | 1 | no ✅ |
- *Why `<` and not `<=`:* rows are counted from 0. A table with 3 rows has row numbers 0, 1 and 2, all **below** 3. Row number 3 would be the fourth row. The select loop stops the same way.
- *Includes:* `<cassert>` in `table.cpp`.
- *Trap:* `row_number >= 0` is always true, because a `std::size_t` can't be negative. Leave it out.
- *See it work once:* add a temporary new test. In it, create a table with `minidb::max_pages`, then write `const minidb::Row row = table.row_at(0);`. The table is empty, so `ctest` reports the test as `Subprocess aborted` (macOS) or `Child aborted` (Linux). Delete the test again.

**Job 2: check the code against the [clean-code rules](clean-code.md) 1–19.** Rule 19 is new:

| Rule 19 says | Here that means |
|---|---|
| `class` when members must agree, `struct` when they don't | `Table` is the only `class`. `Row`, `Statement` and `PrepareResult` stay `struct`s |
| functions that don't change the object are `const` | `num_rows` and `row_at` |
| one-parameter constructors are `explicit` | `Table`'s constructor |
| private data ends in `_` | `max_rows_`, `num_rows_`, `pages_` |

✅ Same output as before · `ctest` → `100% tests passed out of 33` in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` → `100% tests passed out of 33`
- [ ] the same in `build-asan/`
- [ ] `grep -rnwE 'struct Table|execute_insert|max_rows' include src apps tests` prints nothing (`-w` = whole words only, so `max_rows_` doesn't count)
- [ ] `grep -rnE 'num_rows_ =|Table seven|row_at' tests` prints nothing: the experiments are gone
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] [clean-code rules](clean-code.md) 1–19 hold

## Check yourself
Answer before opening.

<details><summary>1. How do the members of a <code>struct</code> and a <code>class</code> differ, and when do you use which?</summary>
Members of a <code>struct</code> are public unless marked, members of a <code>class</code> are private unless marked. Use a <code>class</code> when the members must agree with each other.
</details>

<details><summary>2. Why can <code>execute_select</code> call <code>num_rows()</code> but not <code>insert(…)</code>?</summary>
It gets the table as <code>const Table&amp;</code>, and then only <code>const</code> member functions can be called. <code>insert</code> changes the table, so it isn't <code>const</code>.
</details>

<details><summary>3. A table is created with a page limit of 2. How many rows fit, and what are <code>num_rows()</code> and the number of pages after 14 inserts?</summary>
2 × 13 = 26 rows fit. After 14 inserts, <code>num_rows()</code> is 14, and there are 2 pages: row numbers 0 to 12 on page 0, row number 13 on page 1.
</details>

<details><summary>4. The user types an insert into a full table. Other code asks for row 5 of a table with one row. Which one is an <code>assert</code>, and why not both?</summary>
Asking for row 5 is a programmer's mistake, so it's an <code>assert</code>. A full table can happen in normal use, so the user must get a message and the program must go on: an outcome value.
</details>

<details><summary>5. (From lesson 09) Which page and byte offset hold row number 27?</summary>
27 / 13 = 2 and 27 % 13 = 1, so page 2, slot 1. The slot starts at byte 1 × 293 = 293.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-09-pages..lesson-10-table-class
```
