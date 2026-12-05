# 10. Table as a class

> Lesson v1 (draft, 2026-12-05): written ahead. Re-checked against the real code at the previous lesson's tag before you start it.

## What you'll build
The program prints exactly what it printed at the end of lesson 09:
```
db > insert 1 alice alice@example.com
Executed.
db > select
(1, alice, alice@example.com)
Executed.
```
What changes is what **other code is allowed to do** with a table. At the end, a line like `table.num_rows_ = 5000;` doesn't compile anymore, and `ctest` still ends with `100% tests passed, 0 tests failed out of 33`.

**New in this lesson:** `class` with `private` members · constructors (member initializer list, `explicit`) · `const` member functions

| Word | Means |
|---|---|
| **invariant** | a promise about an object's members that holds whenever outside code can look at it. The table's: it never holds more rows than its capacity, and its pages are exactly the pages its rows need |
| **interface** | the part of a type other code may use. Everything else is the type's own business |

## Where this fits
```
REPL, Parser, Executor   text → statement → run it            ← 01–07 ✅
Row format               Row ⇄ 293 bytes                      ← 08 ✅
Table                    rows in pages, behind an interface    ← you are here
Pager, file              pages on disk                         ← 11–14
```

## How the pieces connect (end of this lesson)
```
table.hpp
  rows_per_page, max_pages      (lesson 09; max_pages is now the program's capacity)
  class Table
    public    constructor(page limit) · insert · num_rows · row_at    ← the only way in
    private   max_rows_ · num_rows_ · pages_                          ← only Table's own functions touch these
  execute_statement ──uses only the public part──▶ Table

main:   creates its table with max_pages
tests:  create tables with whatever page limit they need
```

---

## Step 1: Private data

**Try this first:** add a throwaway test to `tests/table_test.cpp`: make a table, set its `num_rows` to `5000` directly, then run a select through `execute_statement` and check that the outcome is `Success`. Build both folders and run `ctest` in each:

| Folder | What happens |
|---|---|
| `build` | the test crashes; CTest reports `SegFault` |
| `build-asan` | UBSan stops with `runtime error: reference binding to null pointer` |

The table now claims 5000 rows but owns no pages, so select reads pages that don't exist. Nothing stopped a test, or any other code, from breaking the table's invariant. Delete the throwaway test.

### Know
**`class`** declares a type exactly like `struct`, with one difference: its members are **private** unless marked otherwise. Two labels (*access specifiers*) set who may use the members that follow:

| Label | Who may use the members after it |
|---|---|
| `public:` | everyone |
| `private:` | only the type's own member functions |

**A member function** is a function declared inside the type. It's called on an object with `.`, and it may use that object's private members by their plain names:
```cpp
class Volume {
  public:
    void turn_up();
    [[nodiscard]] int level() const;

  private:
    int level_{0};                   // invariant: always 0 to 10
};

void Volume::turn_up() {             // Volume:: = "belongs to Volume"
    if (level_ < 10) {
        ++level_;
    }
}

int Volume::level() const { return level_; }
```
```cpp
Volume speaker{};
speaker.turn_up();                   // ✅ level_ is now 1
speaker.level();                     // ✅ 1
speaker.level_ = 99;                 // ❌ 'level_' is a private member of 'Volume'
```
- The declarations go in the header and the definitions in the source file, as with free functions (rule 13). In the source file, `Volume::` in front of the name says which type the function belongs to, the same `::` as in `minidb::`.
- *Why private data:* the only way to change `level_` is `turn_up`, and `turn_up` keeps the promise. To check the invariant, you read one class, not the whole program (Core Guidelines **C.9**: *Minimize exposure of members*).
- **Private data members end in `_`.** *Why:* the function `level()` and the data `level_` can both exist, and inside a member function you see at a glance which names are members.
- **`struct` or `class`?** A `struct` when any combination of member values is valid: a `Row` with any id, any name and any email is a fine row. A `class` as soon as members must agree with each other (Core Guidelines **C.2**: *Use `class` if the class has an invariant; use `struct` if the data members can vary independently*).

**A `const` member function** has `const` after its parameter list, in the declaration **and** the definition. It promises not to change the object, and the compiler holds it to that. On a `const` object, or through a `const&`, **only** `const` member functions can be called:
```cpp
void show(const Volume& volume) {
    volume.level();                  // ✅ level() is const
    volume.turn_up();                // ❌ turn_up() changes the object
}
```
*Why mark them:* `execute_select` gets the table as `const&` (lesson 05), so everything it calls must promise not to change the table (Core Guidelines **Con.2**: *By default, make member functions `const`*).

### Do
**Fixed:**
- `Table` becomes a `class`. Its data, both private, with their `{}` starting values (rule 4): **`num_rows_`** and **`pages_`**, lesson 09's two members renamed.
- Exactly three public member functions:

| Member function | Gets | Returns | Does | `const`? |
|---|---|---|---|---|
| **`insert`** | the row (`const&`) | `bool`, `[[nodiscard]]`: `true` = added, `false` = the table is full, and then nothing changed | lesson 09's insert logic, moved here, including the full check | no |
| **`num_rows`** | nothing | `std::size_t`, `[[nodiscard]]` | how many rows the table holds | yes |
| **`row_at`** | a row number (`std::size_t`) | a new `Row`, `[[nodiscard]]` | deserializes that row's slot | yes |

- Inside the class: `public:` first, then `private:`. *Why:* a reader of the header wants the interface first.
- `execute_insert`, `execute_select` and `execute_statement` stay free functions in `table.cpp` and use **only** the public member functions. `execute_insert` turns `insert`'s `false` into `TableFull`. `execute_select` goes through the row numbers from 0 to `num_rows() − 1` and prints `row_at` of each, exactly as before.
- The page-and-offset helpers stay in the unnamed namespace. *Why:* they need only a row number, no member, so they don't have to be member functions.
- Until Step 2, `insert`'s full check still compares with lesson 09's `max_rows` constant.
- **Known simplification:** `row_at` trusts that the row number is below `num_rows()`. Lesson 18's `assert` checks such promises.

**Left to you:** the order of the definitions in `table.cpp`, and the parameter and loop variable names.

<details><summary>Hint 1</summary>Most of lesson 09's insert code moves into <code>Table::insert</code> almost unchanged. Inside a member function, the members are used by their plain names, without <code>table.</code> in front.</details>
<details><summary>Hint 2</summary>If the build says <i>'this' argument … has type 'const Table', but function is not marked const</i>, a member function that <code>execute_select</code> calls is missing its <code>const</code>, in the header or in the source.</details>

✅ `ctest` ends with `out of 33` and 100% passed, in both folders · a throwaway line `table.num_rows_ = 5000;` stops the build with `'num_rows_' is a private member of 'minidb::Table'` · removing `const` from `num_rows` (in both places) stops it with `'this' argument to member function 'num_rows' has type 'const Table', but function is not marked const` (undo both)

---

## Step 2: Capacity from a constructor

**Try this first:** look at lesson 09's `InsertIntoFullTableFails`. It needs 1300 inserts, because every table has the same capacity: a constant. A test can't ask for a table of one page without changing `max_pages` for the whole program. And `minidb::Table table{};` makes a table whose capacity nobody chose.

### Know
**A constructor** is a member function with the class's name and no return type. It runs when an object is created, and its job is to make the invariant true from the first moment (Core Guidelines **C.40**: *Define a constructor if a class has an invariant*).

**The member initializer list** gives members their starting values from the constructor's parameters. It sits between the parameter list and the body, after a `:`:
```cpp
class Timer {
  public:
    explicit Timer(int seconds);

  private:
    int remaining_;                       // set by the constructor
    bool running_{false};                 // the same for every Timer
};

Timer::Timer(int seconds) : remaining_{seconds} {}
```
- Members are initialized **before** the body runs, in the order they're declared in the class. *Why use the list:* the member starts with its value, instead of starting empty and being assigned later (Core Guidelines **C.49**: *Prefer initialization to assignment in constructors*).
- A member whose start doesn't depend on the parameters keeps its `{…}` at its declaration, like `running_` (Core Guidelines **C.48**).
- Once a class has a constructor with parameters, `Timer t{};` no longer compiles. Here that's the point: every timer must be given its seconds.
- ⚠️ A parameter with the same name as a constant in the namespace hides that constant. `-Wshadow` (lesson 07) stops the build, so give the parameter its own name.

**`explicit`.** A constructor with one parameter is also a silent conversion: without `explicit`, `Timer t = 30;` compiles and quietly makes a 30-second timer, and so does passing `30` wherever a `Timer` is expected. `explicit` in front of the declaration turns that off. Only `Timer t{30};` still works (Core Guidelines **C.46**: *By default, declare single-argument constructors `explicit`*).

### Do
**Fixed:**
- `Table` gets exactly one constructor, `explicit`, with one parameter: the most pages the table may hold, a `std::size_t`. It computes the capacity in rows (`rows_per_page` × that limit) into a new private member **`max_rows_`**, in the member initializer list. Its body is empty.
- `max_rows_` has no `{}` at its declaration (the constructor sets it), and it's declared **first** among the members. *Why first:* members are initialized in declaration order, so the order in the class reads like the order things are set.
- `insert` compares with `max_rows_`. Lesson 09's `max_rows` constant is **removed**: the capacity now belongs to each table. `rows_per_page` and `max_pages` stay. `max_pages` is now the **program's** capacity: `main` creates its table with it.
- Every test table is created with `max_pages`, except in `InsertIntoFullTableFails`, which changes to a table with a page limit of **1**: ids 1 to 13 (username `user<id>`, email `user<id>@x.com`) all give `Success`, id 14 gives `TableFull`, and a select after that prints exactly 13 lines, the last `(13, user13, user13@x.com)`. Literal numbers (rule 15). *Why:* the test now checks the rule "full means no room left" with 14 inserts, while `e2e.table_full` still checks the program's real capacity of 1300.

**Left to you:** the parameter's name (anything but `max_pages`, see the ⚠️ above).

<details><summary>Hint</summary>The constructor's definition in <code>table.cpp</code> is one line: <code>Table::Table(…)</code>, a <code>:</code>, the member with its value in braces, and an empty body.</details>

✅ `ctest` ends with `out of 33` and 100% passed, in both folders · a throwaway `minidb::Table table = 7;` stops the build with `no viable conversion from 'int' to 'minidb::Table'`, and without `explicit` it compiles (try it, then put `explicit` back and delete the line) · `minidb::Table table{};` no longer compiles

---

## Clean up
No new behavior. Check every file against the [clean-code rules](clean-code.md) 1–19. Rule 19 is new:

| Rule | Do exactly this |
|---|---|
| 19: `struct` or `class` | `Row`, `Statement` and `PrepareResult` stay `struct`s: any combination of their members is valid. `Table` is the only `class` |
| 19: `const` | every member function that doesn't change the object is `const` |
| 19: `explicit` | every one-parameter constructor is `explicit` |
| 19: names | private data members end in `_` |
| 5: results | `insert`, `num_rows` and `row_at` are `[[nodiscard]]` |

✅ Same output as before · `ctest` green in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 33`
- [ ] the same in `build-asan/`
- [ ] `grep -n 'struct Table' include/minidb/table.hpp` prints nothing
- [ ] the capacity constant is gone: `grep -rnw max_rows include src apps tests` prints nothing (`-w` = whole word only, so `max_rows_` doesn't count)
- [ ] the throwaway lines are gone: `grep -rnE 'num_rows_ =|Table table = ' tests` prints nothing
- [ ] the 1301st insert still prints `Error: Table full.` (checked by `e2e.table_full`)
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–19 hold

## Check yourself
Answer before opening.

<details><summary>1. What is the only difference between <code>struct</code> and <code>class</code>?</summary>
The default access: members of a <code>struct</code> are public unless marked, members of a <code>class</code> are private unless marked. Which one you pick tells the reader whether the type keeps an invariant.
</details>

<details><summary>2. Why can <code>execute_select</code> call <code>num_rows()</code> but not <code>insert()</code>?</summary>
It gets the table as <code>const&amp;</code>, and on a <code>const</code> object only <code>const</code> member functions can be called. <code>insert</code> changes the table, so it isn't <code>const</code>.
</details>

<details><summary>3. What would go wrong without <code>explicit</code> on the constructor?</summary>
Any <code>std::size_t</code> could silently become a <code>Table</code>: <code>minidb::Table table = 7;</code> compiles and reads like "the table is 7", and passing a number where a table is expected would quietly build a new, empty table.
</details>

<details><summary>4. (From lesson 09) Which page and byte offset hold row number 27?</summary>
27 / 13 = 2, remainder 1 → page 2, offset 1 × 293 = 293.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-09-pages..lesson-10-table-class
```

## Go deeper (optional)
- [cppreference: classes](https://en.cppreference.com/w/cpp/language/classes) · [access specifiers](https://en.cppreference.com/w/cpp/language/access) · [member initializer lists](https://en.cppreference.com/w/cpp/language/constructor) · [`explicit`](https://en.cppreference.com/w/cpp/language/explicit) · [`const` member functions](https://en.cppreference.com/w/cpp/language/member_functions#member_functions_with_cv-qualifiers)
- [Core Guidelines, C.2: `class` or `struct`](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-struct)
