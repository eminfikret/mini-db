# 09. Pages

> Lesson v1 (draft, 2026-12-02; re-checked 2026-12-05 against `lesson-07-tests` and a prototype of lessons 08–09). Re-checked once more against `lesson-08-row-serialization` before you start it.

## What you'll build
The table now keeps its rows as bytes in 4096-byte pages, and it has a fixed capacity:
```
db > insert 1 alice alice@example.com
Executed.
db > select
(1, alice, alice@example.com)
Executed.
  … 1299 more inserts …
db > insert 1301 user1301 user1301@x.com
Error: Table full.
```
Everything else prints exactly as before. `ctest` ends with `100% tests passed, 0 tests failed out of 33`.

**New in this lesson:** `std::array` (with `constexpr` sizes) · type aliases (`using`) · `static_assert`

| Word | Means |
|---|---|
| **page** | a fixed-size block of bytes, here 4096. A database reads and writes whole pages, never single rows |
| **unit of I/O** | the smallest amount moved between memory and disk at once (I/O = *input/output*). Disks and the operating system work in blocks, so reading 1 byte costs as much as reading the whole block |
| **row number** | a row's **position** in the table, counted from 0 in insert order. Not the same as its `id`, which is whatever the user typed |
| **slot** | the 293 bytes in a page where one row lives |
| **capacity** | the most rows the table can hold |

The table still lives in memory. The pages go to a file in lesson 11. The Clean up applies one new rule (18: sizes are `constexpr`, derived from each other, and checked with `static_assert`).

## Where this fits
```
REPL, Parser, Executor   text → statement → run it           ← 01–07 ✅
Row format               Row ⇄ 293 bytes                     ← 08 ✅
Table                    rows as bytes, inside pages          ← you are here
Pager, file              pages on disk                        ← 11–14
```

## How the pieces connect (end of this lesson)
```
page.hpp           page_size (4096) + the type Page: 4096 bytes
table.hpp ──includes──▶ page.hpp, row_serialization.hpp, statement.hpp
   capacity        rows_per_page = 4096 / 293 = 13 · max_pages = 100 · max_rows = 1300
   Table           how many rows it holds + its pages
   execute_statement ──▶ returns an outcome: success, or "table full"

insert:  row number → (page, byte offset) → serialize_row into that slot
select:  for each row number → (page, byte offset) → deserialize_row → print
main:    its helper run_statement prints "Executed." or "Error: Table full." from the outcome
```

---

## Step 1: A page type

**Try this first:** in a throwaway test, make a local `std::size_t n = 4096;` and try to declare a `std::array` of `n` `std::byte`s (the type is in the Know box below). The build fails with `non-type template argument is not a constant expression` (GCC says `the value of 'n' is not usable in a constant expression`). Delete the test.

### Know
**`std::array`** (`#include <array>`) is a list with a **fixed** size. Its elements sit inside the object itself, side by side:
```cpp
std::array<int, 7> daily_steps{};     // exactly 7 ints, all 0
daily_steps[0] = 8000;
daily_steps.size();                   // 7, always
daily_steps.fill(0);                  // set every element to 0
```
- The size is **part of the type**: `std::array<int, 7>` and `std::array<int, 8>` are different types. So the size must be known while compiling: a number written in the code, or a `constexpr` constant. That's the Try-this-first error.
- *Why not `std::vector`:* a vector can grow, and its elements live elsewhere in memory. A page never changes size, so the type should say so (Core Guidelines **SL.con.1**: *Prefer using STL `array` or `vector` instead of a C array*).
- `{}` sets every element to zero. For `std::byte`, that's 8 zero bits.

**A type alias** gives an existing type a second, shorter name that says what it's for:
```cpp
using Week = std::array<int, 7>;      // "Week" now means exactly std::array<int, 7>

Week steps{};                         // the same as std::array<int, 7> steps{};
```
`using` here = "use this name for that type". It creates no new type. *Why:* `Page` says what something is, and the long type is written once (Core Guidelines **T.43**: *Prefer `using` over `typedef` for defining aliases*; `typedef` is the older keyword for the same thing).

### Do
**Fixed:** a new header **`include/minidb/page.hpp`**, with no source file (lesson 06's rule for headers with no function bodies). Inside `namespace minidb`:
- **`page_size`**: `constexpr`, `std::size_t`, `4096`. *Why 4096:* it's the block size of most disks and operating systems, and SQLite's default page size.
- **`Page`**: a type alias for a `std::array` of `page_size` `std::byte`s.

✅ Builds with zero warnings · `ctest --test-dir build --output-on-failure` still ends with `out of 30` and 100% passed

---

## Step 2: Capacity, checked while compiling

**Try this first:** set `max_email_length` to `300` and rebuild. It builds. Run `ctest`: only `RowSerialization.RowSizeIs293` fails (`Which is: 338`). Nothing says what really broke: a length of 300 doesn't fit in the email's one length byte, so a 300-character email would come back 44 characters long. Change it back.

### Know
**`static_assert`** (*static* = while compiling, *assert* = state that something must be true) checks a condition while compiling. If it's false, the build stops with your message:
```cpp
constexpr int days_per_week = 7;
constexpr int hours_per_week = days_per_week * 24;

static_assert(hours_per_week == 168, "a week must have 168 hours");
```
- The condition may use only values known while compiling: `constexpr` constants and `sizeof`.
- A test tells you **that** something changed, and only when it runs. A `static_assert` tells you **which assumption** broke, before anything runs (Core Guidelines **P.5**: *Prefer compile-time checking to run-time checking*).
- It may stand anywhere a declaration can, including in a header, inside or outside a namespace.

**Sizes derived from sizes.** A `constexpr` constant can be computed from other `constexpr` constants (Core Guidelines **Con.5**: *Use `constexpr` for values that can be computed at compile time*). `/` on whole numbers drops the remainder: `4096 / 293` is `13`.

### Do
**Fixed:** these constants in `table.hpp`, inside `namespace minidb`, each `constexpr std::size_t`:

| Name | Value | Computed as | Why |
|---|---|---|---|
| `rows_per_page` | 13 | `page_size / row_size` | whole rows only. A row never crosses into the next page, so reading one page gives whole rows |
| `max_pages` | 100 | written as `100` | every database has a maximum size. This one is small on purpose, so a test can fill it in a blink |
| `max_rows` | 1300 | `rows_per_page * max_pages` | the table's capacity |

`table.hpp` includes `page.hpp` and `row_serialization.hpp` for these.

**Fixed:** these `static_assert`s, with exactly these messages:

| Where | Checks | Message |
|---|---|---|
| `page.hpp`, after `Page` | a `Page` takes exactly `page_size` bytes | `"a page must be exactly page_size bytes"` |
| `table.hpp`, after `rows_per_page` | `rows_per_page` is at least 1 | `"a row must fit in one page"` |
| `row_serialization.cpp` | `max_username_length` fits in a length byte (at most the largest `std::uint8_t`, from `std::numeric_limits`) | `"a username length must fit in one byte"` |
| `row_serialization.cpp` | the same for `max_email_length` | `"an email length must fit in one byte"` |

*Why these four:* each is an assumption from lessons 08 and 09 that nothing checked so far. *Why the messages are fixed:* the ✅ below looks for one.

**Left to you:** where exactly the two asserts go inside `row_serialization.cpp`.

✅ Builds with zero warnings, `ctest` still 30 and green · with `max_email_length` set to `300`, the build stops with `an email length must fit in one byte` (then change it back)

---

## Step 3: Rows live in pages

### Know
**Where row number `r` lives.** Two whole-number operations: `/` (divide, dropping the remainder) and `%` (*modulo*: the remainder alone). `17 / 13` is `1`, and `17 % 13` is `4`.

| | Formula |
|---|---|
| page number | `r / rows_per_page` |
| slot in that page | `r % rows_per_page` |
| byte offset in that page | slot × `row_size` |

| Row number `r` | Page | Slot | Byte offset |
|---|---|---|---|
| 0 | 0 | 0 | 0 |
| 1 | 0 | 1 | 293 |
| 12 | 0 | 12 | 3516 |
| 13 | 1 | 0 | 0 |
| 14 | 1 | 1 | 293 |
| 1299 (the last) | 99 | 12 | 3516 |

The 13 slots fill bytes 0 to 3808 of each page. The last 287 bytes stay unused, the price of whole rows per page.

### Do
**Fixed:**
- `Table` has exactly **two members**: **`num_rows`** (`std::size_t`, how many rows it holds, starting at 0) and **`pages`** (a `std::vector` of `Page`). The `rows` vector is gone. *Why a vector of pages:* pages are added one at a time, only when needed, so an empty table uses no page memory. Lessons 10 and 14 build on these two names.
- **Insert** puts the new row at row number `num_rows`. If that row's page doesn't exist yet (its page number equals the number of pages), insert first adds a new, all-zero page at the end. It serializes the row into its slot (`serialize_row` with the slot as the destination), then adds 1 to `num_rows`.
- **Select** goes through the row numbers from 0 to `num_rows − 1`, deserializes each slot, and prints the row exactly as before.
- The page-and-offset math is written **once** in `table.cpp`, in its unnamed namespace, and both insert and select use it. *Why:* rule 12, and two copies of the math could disagree.
- `table.hpp` includes what it uses now: `Table` no longer holds `Row`s (rule 10).
- A new test, **`ExecuteStatement.RowsCrossThePageBoundary`**: insert ids 1 to 14 (username `user<id>`, email `user<id>@x.com`), then select. The output has exactly 14 lines. Line 13 is `(13, user13, user13@x.com)` and line 14 is `(14, user14, user14@x.com)`. *Why 14:* row number 13, the 14th row, is the first one on page 1.

**Left to you:** the shape and names of the slot math (one or two helpers), and the variable names.

<details><summary>Hint 1</summary>A slot is a smaller view of one page: lesson 08's <code>subspan</code>, starting at the byte offset, <code>row_size</code> long.</details>
<details><summary>Hint 2</summary>Select gets the table as <code>const&</code> and insert as <code>&</code>. Helpers that take only a row number and return a number work for both.</details>

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 31` · the same in `build-asan/` · the lesson 05 transcript gives the same output

---

## Step 4: Table full

### Do
The table can now be full, and only execute can know it. The error policy (expected situations are outcome values) gives the design:

**Fixed:**
- A new `enum class` **`ExecuteOutcome`** in `table.hpp`, with exactly two options: **`Success`** and **`TableFull`**.
- `execute_statement` **returns** an `ExecuteOutcome` and is marked `[[nodiscard]]` (rule 5).
- `execute_insert` returns one too. Its **first** check: if `num_rows` equals `max_rows`, it returns `TableFull` and changes nothing. Otherwise it inserts as in Step 3 and returns `Success` (rule 6).
- `execute_select` still returns nothing. *Why:* it can't fail. `execute_statement` returns `Success` after it.
- `main.cpp` gets one helper, **`run_statement`**, in an unnamed namespace (lesson 06). It gets the table (`&`) and the statement (`const&`), executes the statement with `std::cout` as the stream, and prints from the outcome. `main`'s `Success` case for a prepared statement calls it instead of executing and printing itself. *Why a helper:* a `switch` on the outcome written inside `main` would sit inside a `switch` inside an `if` inside the loop, far past rule 7's nesting limit, and rule 3 says `main` only routes.

| Outcome | `run_statement` prints |
|---|---|
| `Success` | `Executed.` |
| `TableFull` | `Error: Table full.` |

- Every existing `ExecuteStatement` test now checks the outcome of each call it makes (`Success`), because ignoring it no longer compiles.
- A new test, **`ExecuteStatement.InsertIntoFullTableFails`**: insert ids 1 to 1300 (all `Success`), then id 1301 gives `TableFull`. A select after that prints exactly 1300 lines, the last `(1300, user1300, user1300@x.com)`. The numbers are literal (rule 15).
- A new transcript case, **`e2e.table_full`**, registered like lesson 07's. Create its input with:
  ```sh
  { for i in $(seq 1 1301); do echo "insert $i user$i user$i@x.com"; done; echo .exit; } > tests/e2e/table_full.in
  ```
  Record `table_full.expected` as in lesson 07, then check it: `grep -c 'Executed\.' tests/e2e/table_full.expected` prints `1300`, and `tail -n 2 tests/e2e/table_full.expected` shows `db > Error: Table full.` and then `db > ` (with no line break after it).

**Left to you:** the order of the `case`s in `run_statement` and in `execute_statement`.

<details><summary>Hint</summary>The full check comes before anything else in insert, before a page might be added.</details>

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 33` · the same in `build-asan/`

---

## Clean up
No new behavior. Apply this lesson's tools to the earlier code, and check every file against the [clean-code rules](clean-code.md) 1–18. Rule 18 is new:

| Rule | Do exactly this |
|---|---|
| 18: sizes checked while compiling | in `row_serialization.cpp`, a `static_assert` that the email's offset plus `max_email_length` equals `row_size`, with the message `"the row layout must add up to row_size"`. *Why:* the offsets live in the source and `row_size` in the header; now they can't drift apart |
| 18: fixed sizes are `std::array` | in `row_serialization_test.cpp`, the byte buffers become `std::array`s of 293 `std::byte`s instead of vectors. `.fill` sets the 255s |
| 18: no retyped sizes | 4096 and 100 each appear once, and 293, 13 and 1300 nowhere in the code (only in tests) |

✅ Same output as before · `ctest` green in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 33`
- [ ] the same in `build-asan/`
- [ ] with `max_email_length` set to `300`, the build stops with `an email length must fit in one byte` (then undo)
- [ ] `grep -rnwE '4096|293|13|100|1300' include src apps` prints exactly two lines: the one with `page_size` and the one with `max_pages`
- [ ] the 1301st insert prints `Error: Table full.` (checked by `e2e.table_full`)
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–18 hold

## Check yourself
Answer before opening.

<details><summary>1. Why must <code>page_size</code> be <code>constexpr</code> and not a plain <code>const</code> filled in at run time?</summary>
It's part of the type <code>std::array&lt;std::byte, page_size&gt;</code>, and a type must be fully known while compiling.
</details>

<details><summary>2. A row has id 500 and is the 3rd row inserted. Which page and byte offset hold it?</summary>
The id doesn't matter, only the position: row number 2 → page 0, offset 2 × 293 = 586.
</details>

<details><summary>3. Why are 287 bytes of every page left unused?</summary>
Rows never cross a page boundary: 13 × 293 = 3809, and a 14th row wouldn't fit in the 287 bytes left.
</details>

<details><summary>4. (From lesson 08) Why does <code>serialize_row</code> zero the whole slot first, now that pages start as zeros anyway?</summary>
Each serialized row must be the same bytes whatever the slot held before. From lesson 11, pages come from a file and may hold old data.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-08-row-serialization..lesson-09-pages
```

## DSA corner (optional)
**Fixed-size records in fixed-size blocks.** The table is now a two-level array: the vector of pages, and inside each page an array of 13 slots:
```
row numbers:   0 … 12      13 … 25      26 … 38
             ┌──────────┐┌──────────┐┌──────────┐
pages:       │ page 0   ││ page 1   ││ page 2   │ …   each: 13 slots × 293 B + 287 B unused
             └──────────┘└──────────┘└──────────┘
```
Because every row has the same size, a row's address is **computed**, never searched for.

| Operation | Cost | Why |
|---|---|---|
| find the slot of row number `r` | O(1) | one division and one remainder |
| insert at the end | amortized O(1) | a new page every 13 rows; the vector of pages grows like any vector (lesson 05) |
| select (full scan) | O(n) | every row is deserialized once |
| find the row with a given **id** | O(n) | rows are in insert order, not sorted by id. The B+tree (lesson 16 on) fixes this |

**Try it:** by hand, find the page and byte offset of row number 1000. Then imagine a row of 2049 bytes: how many fit in a page, and how much of each page is wasted?

<details><summary>Check: which page and byte offset hold row number 500?</summary>
500 / 13 = 38, remainder 6 → page 38, offset 6 × 293 = 1758.
</details>

- [CMU 15-445 notes, lecture 3: database storage](https://15445.courses.cs.cmu.edu/fall2025/notes/03-storage1.pdf): pages, and why databases manage them themselves
- [SQLite file format: pages](https://www.sqlite.org/fileformat2.html#pages): a real database's page sizes and layout

## Go deeper (optional)
- [cppreference: `std::array`](https://en.cppreference.com/w/cpp/container/array) · [type alias](https://en.cppreference.com/w/cpp/language/type_alias) · [`static_assert`](https://en.cppreference.com/w/cpp/language/static_assert)
