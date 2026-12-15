# 09. Pages

## Goal
The table stops keeping `Row` objects. It keeps each row as its 293 bytes, inside **pages** of 4096 bytes, and it has a fixed **capacity** of 1300 rows. Lesson 11 writes these pages to a file, page by page, so the rows must be in pages first.

Fed 1301 inserts (`insert 1 user1 user1@x.com` up to `insert 1301 …`) and `.exit`, the program prints:
```
db > Executed.
db > Executed.
  … 1296 more lines like these …
db > Executed.
db > Executed.
db > Error: Table full.
db > 
```
Everything else prints exactly as before. `ctest` ends with `100% tests passed out of 33`.

**New in this lesson:** `std::array` with a `constexpr` size · type aliases (`using`) · `static_assert`

**Builds on:** `enum class` + `switch` with no `default:` (lesson 02) · outcome enums, `[[nodiscard]]`, `constexpr` (04) · `std::vector`, `push_back`, the `Table` and `execute_*` functions (05) · headers, unnamed namespaces (06) · GoogleTest, `ASSERT_EQ` vs `EXPECT_EQ`, transcript tests, ASan (07) · `row_size`, `serialize_row`, `deserialize_row`, `std::span` and `.subspan` (08).

## Where the rows go: now and later
| Lesson | Where one row's 293 bytes live |
|---|---|
| 08 | a buffer a test creates; it disappears when the test ends |
| **09 (this one)** | a **slot** inside a **page**, and the pages sit in the table's `std::vector`, in memory. The program still forgets everything when it ends |
| 10 | the same pages, but only the table's own functions may touch them |
| 11 | a **file**: page N is written at byte N × 4096, so the rows survive a restart |

## Words
| Word | Means |
|---|---|
| **page** | a fixed-size block of bytes, here 4096. A database reads and writes whole pages, never single rows |
| **unit of I/O** | the smallest amount moved between memory and disk at once (I/O = *input/output*). Disks and the operating system work in blocks, so reading 1 byte costs as much as reading the whole block |
| **row number** | a row's **position** in the table, counted from 0 in insert order. Not its `id`, which is whatever the user typed |
| **slot** | the 293 bytes inside a page where one row lives |
| **capacity** | the most rows the table can hold |

| Don't mix up | Row number | `id` |
|---|---|---|
| what it is | where the row sits: 0, 1, 2, … in insert order | a value inside the row |
| who picks it | the table | the user |
| example: inserts `7 …`, then `3 …` | 0, then 1 | 7, then 3 |

One header is used in the project's code for the first time: `<array>` (it gives `std::array`; see the [glossary](glossary.md#standard-headers)).

## How the pieces connect (end of this lesson)
```
page.hpp     page_size (4096) · Page = 4096 bytes · a static_assert
table.hpp    rows_per_page (13) · max_pages (100) · max_rows (1300)
             Table: num_rows + pages · ExecuteOutcome: Success, TableFull
             execute_statement ──▶ returns an ExecuteOutcome

insert:  full? ──▶ TableFull. Else row number ──▶ (page, offset)
         ──▶ serialize_row into that slot ──▶ Success
select:  each row number ──▶ (page, offset) ──▶ deserialize_row ──▶ print
main:    run_statement prints "Executed." or "Error: Table full."
```

---

## Step 1: A page and the table's capacity

**Why:** lesson 11 moves whole pages between memory and a file, so the program needs a type for "exactly 4096 bytes" and the table needs to know how many rows fit.

**Done looks like:** one new header and four new constants (one in `page.hpp`, three in `table.hpp`). Nothing prints differently yet, and `ctest` still ends with `100% tests passed out of 30`.
```
page.hpp    page_size = 4096 · Page = a std::array of page_size std::bytes
table.hpp   rows_per_page = 4096 / 293 = 13 · max_pages = 100
            max_rows = 13 × 100 = 1300
```

**Try this first:** predict what this prints, then run it. Save it **outside** the project as `~/toy.cpp`, then run `clang++ -std=c++20 ~/toy.cpp -o ~/toy && ~/toy`.
```cpp
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

constexpr std::size_t days_per_week = 7;
using Week = std::array<int, days_per_week>;

int main() {
    Week steps{};
    steps[0] = 8000;
    steps[6] = 1200;
    std::cout << steps[0] << ' ' << steps[1] << ' ' << steps[6] << '\n';
    std::cout << steps.size() << ' ' << sizeof(steps) << '\n';

    std::vector<int> log(7);
    std::cout << log.size() << ' ' << sizeof(log) << '\n';
}
```
<details><summary>Answer</summary>

```
8000 0 1200
7 28
7 24
```
`{}` set all 7 days to 0, then two were changed. The array holds its 7 ints (4 bytes each) **inside** itself: 28 bytes. The vector also holds 7 ints, but `sizeof` measures only its handle (address + counts), 24 bytes whatever it holds.
</details>

Then remove `constexpr` from `days_per_week` and build again. This won't compile, on purpose:
```
error: non-type template argument is not a constant expression
    7 | using Week = std::array<int, days_per_week>;
note: read of non-const variable 'days_per_week' is not allowed in a constant
  expression
```
Put `constexpr` back and delete the toy.

### Know: `std::array`
`std::array<T, N>` (`#include <array>`) is a list of exactly `N` elements of type `T`, side by side **inside the object itself** (more: [learncpp 17.1: Introduction to std::array](https://www.learncpp.com/cpp-tutorial/introduction-to-stdarray/)).
```
Week steps       [ 8000 ][ 0 ][ 0 ][ 0 ][ 0 ][ 0 ][ 1200 ]  28 bytes, inside
std::vector log  [ address ──▶ 7 ints elsewhere ][ counts ]  24 bytes
```
| | `std::array<T, N>` | `std::vector<T>` |
|---|---|---|
| size | fixed, part of the **type**: `std::array<int, 7>` and `std::array<int, 8>` are different types | can grow (`push_back`) |
| elements | inside the object | elsewhere in memory, behind a handle |
| `{}` | every element zero (for `std::byte`: 8 zero bits) | empty |

- The size is part of the type, so it must be known while compiling: a number in the code or a `constexpr` constant. That's the error in the toy.
- *Why for a page:* a page never changes size, so the type says so (Core Guidelines [SL.con.1](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#slcon1-prefer-using-stl-array-or-vector-instead-of-a-c-array)).

**Where each one lives.** A running program keeps its data in several areas; this lesson needs two:

| Area | Holds | Given back |
|---|---|---|
| **stack** | the local variables of the function that is running | automatically, when the function returns |
| **heap** | blocks the program asks for while it runs, of any size | when their owner gives them back (a `std::vector` does it for you) |

A `std::array` is stored inside whatever holds it: `Week steps{};` declared inside `main` puts all 28 bytes on the stack, and the pages in this lesson's vector of pages sit inside the vector's heap block. A `std::vector` declared inside `main` puts only its **handle** there: three addresses (where the elements start, where the used part ends, where the reserved part ends), 8 bytes each. The elements are one block on the heap, side by side. When `push_back` finds no reserved room left, the vector asks for a bigger block, carries the elements over, gives the old block back and updates its three addresses (the numbers below are made-up addresses):
```
before push_back                        after push_back (no room was left)
handle: start 1000 · used to 1028       handle: start 5000 · used to 5032
        reserved to 1028                        reserved to 5056
heap at 1000: [ 7 ints ]                heap at 5000: [ 7 ints ][ new ][ 6 free ]
```
The handle is still three addresses, so `sizeof(log)` stays 24 however many elements there are. (24 bytes, and growing to about double, are what common 64-bit compilers do, not C++ rules.) (more: [learncpp 20.2: The stack and the heap](https://www.learncpp.com/cpp-tutorial/the-stack-and-the-heap/))

### Know: a type alias (`using`)
`using Week = std::array<int, 7>;` gives an existing type a second, shorter name. `Week steps{};` then means exactly `std::array<int, 7> steps{};`. It creates no new type. *Why:* `Page` says what something **is**, and the long type is written once (Core Guidelines [T.43](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#t43-prefer-using-over-typedef-for-defining-aliases); more: [learncpp 10.7: Typedefs and type aliases](https://www.learncpp.com/cpp-tutorial/typedefs-and-type-aliases/)).

### Your task
1. **Create `include/minidb/page.hpp`**, with an include guard and no source file (a header with no function bodies needs none, lesson 06). It includes `<array>` (for `std::array`) and `<cstddef>` (for `std::size_t` and `std::byte`). Inside `namespace minidb`: **`page_size`**, a `constexpr std::size_t` initialized with braces, `page_size{4096}` (like `row_size{…}` in lesson 08), then **`Page`**, a type alias for a `std::array` of `page_size` `std::byte`s. *Why 4096:* it's the block size of most disks and operating systems, and SQLite's default page size. *Tool:* both Know boxes. *Trap:* if you see `no template named 'array' in namespace 'std'`, the header is missing `#include <array>`.
2. **Add the capacity to `table.hpp`**, inside `namespace minidb`, above `Table`, three `constexpr std::size_t` constants:

   | Name | Value | Written as | Why |
   |---|---|---|---|
   | `rows_per_page` | 13 | `page_size / row_size` | whole rows only: `/` on whole numbers drops the remainder, so a row never crosses into the next page |
   | `max_pages` | 100 | `100` | every database has a size limit; this one is small so a test can fill it in a blink |
   | `max_rows` | 1300 | `rows_per_page * max_pages` | the table's capacity |

   *Tool:* constants computed from constants, like `row_size` in lesson 08 (rule 8). *Trap:* if you see `use of undeclared identifier 'page_size'`, `table.hpp` doesn't include `page.hpp` yet. It needs `row_serialization.hpp` too, for `row_size`.

✅ zero warnings · `ctest --test-dir build --output-on-failure` → `100% tests passed out of 30`

<details><summary>Step 1, hint</summary>The alias names <code>std::array</code> with two things in its angle brackets: the element type <code>std::byte</code>, then <code>page_size</code>.</details>

---

## Step 2: Assumptions checked while compiling

**Why:** the format from lesson 08 and the constants from Step 1 rest on assumptions nothing checks, and a broken one gives wrong data without any error.

**Done looks like:** four checks that cost nothing while the program runs. `ctest` still says `out of 30`, and a broken assumption stops the build with a sentence that names it:
```
error: static assertion failed due to requirement 'max_email_length <=
  std::numeric_limits<unsigned char>::max()': an email length must fit in
  one byte
note: expression evaluates to '300 <= 255'
```
(Clang prints `std::uint8_t` by its real name, `unsigned char`: the same one-byte type.)

**Try this first:** in `row.hpp`, set `max_email_length` to `300` and rebuild. It builds. Predict which tests fail, then run `ctest`:
```
90% tests passed, 3 tests failed out of 30
	 17 - PrepareStatement.EmailOverLimitIsTooLong (Failed)
	 24 - RowSerialization.RowSizeIs293 (Failed)
	 27 - RowSerialization.RoundTripAtMaxLengths (Failed)
```
`RowSizeIs293` says `Which is: 338`, and the round trip gets back an email of only **44** `y`s. Each test says **that** something changed. None says **why**: 300 doesn't fit in the email's one length byte (300 − 256 = 44). Change it back to `255`.

### Know: `static_assert`
`static_assert(condition, "message");` checks a condition **while compiling** (*static*) and, if it's false, stops the build with your message (*assert* = state that something must be true). Predict whether this builds, then build it the same way as the Step 1 toy:
```cpp
#include <cstddef>
#include <iostream>

constexpr std::size_t seats_per_bus = 50;
constexpr std::size_t buses = 3;
constexpr std::size_t seats = seats_per_bus * buses;

static_assert(seats_per_bus >= 1, "a bus must have a seat");
static_assert(seats <= 200, "the trip has at most 200 seats");

int main() { std::cout << seats << '\n'; }
```
<details><summary>Answer</summary>

It builds and prints `150`. Now change `buses` to `5` and build again. This won't compile, on purpose:
```
error: static assertion failed due to requirement 'seats <= 200': the trip has
  at most 200 seats
note: expression evaluates to '250 <= 200'
```
</details>

- The condition may use only what's known while compiling: `constexpr` constants, `sizeof`, `std::numeric_limits<…>::max()`. A plain variable gives `static assertion expression is not an integral constant expression`.
- It may stand anywhere a declaration can: in a header or a source file, inside or outside a namespace. It must come **after** the names it uses.

| | A test | A `static_assert` |
|---|---|---|
| when it checks | when `ctest` runs | while compiling, every build |
| what it reports | **that** a value changed (`Which is: 338`) | **which assumption** broke, in your words |
| costs while running | the test's time | nothing |

Core Guidelines [P.5](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#p5-prefer-compile-time-checking-to-run-time-checking): *Prefer compile-time checking to run-time checking* (more: [learncpp 9.6: Assert and static_assert](https://www.learncpp.com/cpp-tutorial/assert-and-static_assert/)).

### Your task
These four, with exactly these messages (the ✅ and *Done when* look for one):

| Where | Checks | Message |
|---|---|---|
| `page.hpp`, right after `Page` | `sizeof(Page)` equals `page_size` | `"a page must be exactly page_size bytes"` |
| `table.hpp`, right after `rows_per_page` | `rows_per_page` is at least `1` | `"a row must fit in one page"` |
| `row_serialization.cpp`, in the unnamed namespace, after the five offsets | `max_username_length` is at most `std::numeric_limits<std::uint8_t>::max()` (255, the largest number one byte holds) | `"a username length must fit in one byte"` |
| the same place, next line | the same for `max_email_length` | `"an email length must fit in one byte"` |

1. **The page and the row-per-page checks** in the two headers. *Why:* a page with extra bytes would not line up with the file in lesson 11, and a row bigger than a page would give `rows_per_page` = 0, a table that can't hold anything. *Trap:* if you see `use of undeclared identifier 'rows_per_page'`, the assert stands above the constant.
2. **The two length checks** in `row_serialization.cpp`. *Why there:* "a length fits in one byte" is a fact of the **row format**, and the format lives in this file, next to the offsets; `row.hpp`'s limits are only about which input is accepted. Include `<limits>` there (rule 10).

✅ zero warnings, `ctest` still `100% tests passed out of 30` · set `max_email_length` to `300` again: the build stops with the message under *Done looks like* (then change it back)

<details><summary>Step 2, hint</summary>Each line has the shape of the toy's: the condition, a comma, the message in quotes. The length checks compare with <code>&lt;=</code>.</details>

---

## Step 3: Rows live in pages

**Why:** from lesson 11 on, pages are what goes to the file, so the table must keep its rows as bytes inside pages, not as `Row` objects.

**Done looks like:** after 14 inserts, the table holds `num_rows` 14 and exactly two pages. Row number 13, the 14th row, is the first one on page 1:
```
table:   num_rows: 14 · pages: [ page 0 ][ page 1 ]

page 0
offset: 0        293      586     …   3516       3809       4095
       [ row 0  ][ row 1  ][ row 2  ] … [ row 12 ][ 287 unused ]
         slot 0    slot 1    slot 2       slot 12

page 1
offset: 0        293                              4095
       [ row 13 ][ zeros: not used yet …           ]
```
Select prints the rows exactly as before, and `ctest` says `100% tests passed out of 31`, in both build folders.

**The plan.** Three parts, each ending with something you can check:

| Part | You do | Then you see |
|---|---|---|
| 3a, job 1 | move the existing line-splitting loop into a helper | `100% tests passed out of 30`: nothing changed |
| 3a, job 2 | write the new test **first**, before the table can pass it | the build **stops** with `no member named 'pages' in 'minidb::Table'`. That's the goal of 3a |
| 3b | change the table to pages | `100% tests passed out of 31`, in both build folders |

*Why the test comes first:* you see it fail before the change, so you know it can tell "no pages" from "pages". When it passes after 3b, the change is what made it pass.

### Know first: `/` and `%` on whole numbers
On whole numbers (`int`, `std::size_t`), `/` and `%` answer one question: "how many **full** groups, and what is left over?" Take the group size away as many times as you can:

| `n` | take 4 away … | `n / 4` = times taken | `n % 4` = left over |
|---|---|---|---|
| 3 | can't: 3 is less than 4 | 0 | 3 |
| 4 | 4 → 0 | 1 | 0 |
| 9 | 9 → 5 → 1 | 2 | 1 |

- `/` never rounds. It drops what is after the point: `3 / 4` is 0 (not 0.75, not 1), and `7 / 4` is 1.
- `%` (*modulo*, the remainder; not "percent") is always between 0 and the group size − 1, for any `n` of 0 or more. (With a negative `n`, `%` can come out negative. This project only uses counts and positions, which are never negative.)
- Check any answer: (`n / 4`) × 4 + `n % 4` gives `n` back. For 9: 2 × 4 + 1 = 9.
- A **result** of 0 is normal. Dividing **by** 0 is undefined behavior (lesson 07). Here you always divide by a `constexpr` of at least 1; for the table, Step 2's `rows_per_page >= 1` check guarantees it.

(more: [learncpp 6.3: Remainder and exponentiation](https://www.learncpp.com/cpp-tutorial/remainder-and-exponentiation/))

**Try this first:** predict the five lines, then run it like the Step 1 toy. A train has 4 seats per car, and ticket numbers start at 0.
```cpp
#include <cstddef>
#include <iostream>

constexpr std::size_t seats_per_car = 4;

int main() {
    for (std::size_t ticket : {0u, 3u, 4u, 5u, 9u}) {
        std::cout << "ticket " << ticket << " -> car " << ticket / seats_per_car
                  << ", seat " << ticket % seats_per_car << '\n';
    }
}
```
<details><summary>Answer</summary>

```
ticket 0 -> car 0, seat 0
ticket 3 -> car 0, seat 3
ticket 4 -> car 1, seat 0
ticket 5 -> car 1, seat 1
ticket 9 -> car 2, seat 1
```
`/` counts the full cars before the ticket; `%` (*modulo*, the remainder) is the seat left over. `9 / 4` is `2`, and `9 % 4` is `1`. (`0u` is `0` written as an unsigned number, like `293u` in lesson 08's test, so it converts to `std::size_t` without a warning.)
</details>

Then change the line so the **car** uses `%` and the **seat** uses `/` (keep `ticket` on the left of both), and predict again: which tickets still print the right car and seat?
<details><summary>Answer</summary>

```
ticket 0 -> car 0, seat 0
ticket 3 -> car 3, seat 0
ticket 4 -> car 0, seat 1
ticket 5 -> car 1, seat 1
ticket 9 -> car 1, seat 2
```
Every line has the same two numbers as before, in swapped places. Only tickets 0 and 5 still look right, because their car and seat are the same number. A test that used only those would never notice the swap.
</details>

Delete the toy.

### Know: where row number `r` lives
The same idea with 13 slots per page:

| | Formula |
|---|---|
| page number | `r / rows_per_page` |
| slot in that page | `r % rows_per_page` |
| byte offset in that page | slot × `row_size` |

| Row number `r` | Page | Slot | Byte offset | Note |
|---|---|---|---|---|
| 0 | 0 | 0 | 0 | the first row. Every formula, right or wrong, gives 0 here, so it proves nothing |
| 1 | 0 | 1 | 293 | |
| 12 | 0 | 12 | 3516 | the last slot of page 0 |
| 13 | 1 | 0 | 0 | one more, and a new page starts |
| 14 | 1 | 1 | 293 | `14 / 13` and `14 % 13` are both 1: hides a swap of `/` and `%` |
| 1299 | 99 | 12 | 3516 | the last row that fits |
| 1300 | (100) | — | — | page 100 would be the 101st page: the table is full |

The 13 slots fill bytes 0 to 3808 of a page. The last 287 bytes stay unused, the price of whole rows per page.

### Know: a slot is a smaller view of one page
A `Page` turns into a span by itself, and lesson 08's `.subspan(offset, count)` cuts the slot out of it: `std::span{page}.subspan(offset, row_size)` (more: [cppreference: std::span::subspan](https://en.cppreference.com/w/cpp/container/span/subspan)).

| The page you reach | gives a slot of type | fits |
|---|---|---|
| through a `Page&` (insert: the table is `Table&`) | `std::span<std::byte>`: may be written | `serialize_row`'s destination |
| through a `const Page&` (select: the table is `const Table&`) | `std::span<const std::byte>`: read-only | `deserialize_row`'s source |

### Your task

**Two helpers, in `table.cpp`'s unnamed namespace,** used by both insert and select. *Why one place:* two copies of the math could disagree (rule 12).

| Helper | Parameter | Returns (`std::size_t`) | `[[nodiscard]]` |
|---|---|---|---|
| **`page_number`** | the row number, `std::size_t`, by value (a cheap type, rule 11). Insert passes `num_rows`; select passes its loop counter | which element of `pages` holds that row | yes: calling it without using the result does nothing (rule 5) |
| **`byte_offset`** | the same | where that row's slot starts inside its page | yes |

How they meet:
```
row number r ──page_number──▶ table.pages[…]          (which page)
             ──byte_offset──▶ offset inside that page  (where the slot starts)
page + offset + row_size ──▶ the slot (293 bytes)
                         ──▶ serialize_row / deserialize_row
```

**Decided for you** (build exactly this):
- `Table` has exactly **two members**, both initialized with `{}` (rule 4): **`num_rows`** (`std::size_t`, how many rows it holds) and **`pages`** (a `std::vector` of `Page`). The `rows` vector is gone. *Why a vector of pages:* pages are added one at a time, only when needed, so an empty table uses no page memory. Lessons 10 and 11 build on these two names.
  ```
  Table before (lesson 05)            Table after (3b)
    rows: a vector of Row               num_rows: 0, 1, 2, …            how many rows it holds
                                        pages:    a vector of Page      page 0, page 1, …
  ```
- **Known simplification:** any code can still change `num_rows` or `pages` directly and break the table. Lesson 10 makes them private.

**Left to you:** names of local variables.

**3a. The page-boundary test, written first**

*Why:* this test states what must be true once the table keeps pages: rows survive the step into a second page.

*You end with:* one helper and one new test in `tests/table_test.cpp`. Then the build stops on purpose, because the test uses `pages`, which only exists after 3b.

**Job 1: the helper `split_lines`**
- *Where:* `tests/table_test.cpp`, in an unnamed namespace at the top.
- *What it does:* it gets the printed text (`const std::string&`) and returns its lines as a `std::vector<std::string>`. It is `[[nodiscard]]`.
- *Where its code comes from:* `ThousandInsertsAreAllSelected` already splits text into lines. Move that loop into the helper, and let that test call the helper.
- *Why:* this test and Step 4's need the same splitting (rule 12: one place).
- *Trap:* if any of the 30 tests changes result, the move changed what the code does.

✅ zero warnings · `ctest --test-dir build --output-on-failure` → `100% tests passed out of 30`

**Job 2: the test `ExecuteStatement.RowsCrossThePageBoundary`**
- *Where:* the end of `tests/table_test.cpp`. Include `<cstddef>`, for `std::size_t`.

Setup:
1. An empty `Table` and an output string stream, like the other tests.
2. Three statements, each made once, as a `const minidb::Statement`:
   - insert `(1, a, a@x.com)`
   - insert `(2, b, b@x.com)`
   - select

Action:

3. Run the first insert `rows_per_page` times, with a `for` loop that counts with a `std::size_t`. Page 0 is now full.
4. Run the second insert once. It is row number 13, so it starts page 1.
5. Run the select, then split what it printed with `split_lines`.

Checks, in this order. `.front()` and `.back()` give a vector's first and last element.

| # | Check | Expected | Macro | Why |
|---|---|---|---|---|
| 1 | `table.pages.size()` | `2u` | `EXPECT_EQ` | one full page plus one row needs exactly two pages |
| 2 | how many lines | `rows_per_page + 1` | `ASSERT_EQ` | checks 3 and 4 read the first and last line. With no lines, that is undefined behavior, so the test stops here (lesson 07's gate) |
| 3 | the first line, `.front()` | `"(1, a, a@x.com)"` | `EXPECT_EQ` | if row 13 had landed on top of row 0, this would read `(2, b, b@x.com)` |
| 4 | the last line, `.back()` | `"(2, b, b@x.com)"` | `EXPECT_EQ` | the row on page 1 comes back |

- *`2u`, not `2`:* `.size()` is unsigned, and the `u` makes the 2 unsigned too, like `1000u` in `ThousandInsertsAreAllSelected`.
- *`rows_per_page`, not 13:* the test checks a behavior that must hold at any page size, so it uses the named constant (rule 15). The `2` is no limit: one page plus one row is two pages at any page size.
- *The ids repeat on purpose:* the table stores rows by position. Unique ids come in lesson 17.

✅ The build stops with `no member named 'pages' in 'minidb::Table'`. That is the goal of 3a: `pages` arrives in 3b.

<details><summary>3a, hint</summary>The two insert statements and the select statement are made once, before the loop, as <code>const minidb::Statement</code>. The loop only calls <code>execute_statement</code>.</details>

**3b. The table keeps pages**

*Why:* this is the change itself: insert writes bytes into a slot, select reads them back.

*You end with:* the same printed output as before, now read from bytes in pages, and the new test passing.

**Job 1: `Table` gets its two members**
- *Where:* `include/minidb/table.hpp`, the struct `Table`.
- *What:* replace `rows` with `num_rows` and `pages`, as decided above.
- *Includes:* `table.hpp` no longer uses `Row`, so it drops `row.hpp`, and it needs `<cstddef>` (rule 10).
- *Trap:* until jobs 2 and 3 are done, the build stops with `no member named 'rows' in 'minidb::Table'`. That's expected.

**Job 2: the two helpers, then insert**
- *Where:* `src/table.cpp`. The two helpers go in the unnamed namespace; then replace the body of `execute_insert`.
- *Includes:* add `page.hpp`, `row_serialization.hpp`, `<cstddef>` and `<span>`, and keep the others (rule 10).
- *What insert does,* in this order:
  1. Its row number is `num_rows`: the next free position.
  2. If that row's page doesn't exist yet (its page number equals `pages.size()`), add a new, all-zero page at the end.
  3. Serialize the row into its slot.
  4. Add 1 to `num_rows`.

  Three inserts, traced:

  | Table before | Row number | Page number | `pages.size()` | Add a page? | Byte offset | Table after |
  |---|---|---|---|---|---|---|
  | empty | 0 | 0 | 0 | yes (0 = 0) | 0 | 1 row, 1 page |
  | 1 row | 1 | 0 | 1 | no | 293 | 2 rows, 1 page |
  | 13 rows | 13 | 1 | 1 | yes (1 = 1) | 0 | 14 rows, 2 pages |

- *Tool:* `push_back` (lesson 05) of `Page{}` adds an all-zero page. The slot comes from the Know box "a slot is a smaller view of one page".
- *Trap 1:* tests crash with `SegFault`, and `build-asan` says `runtime error: reference binding to null pointer of type 'std::array<std::byte, 4096>'`. The page was used before it was added.
- *Trap 2:* a select prints `(0, , )`. The row went into the whole page instead of its slot: `serialize_row` zeroed the page, then wrote at offset 0. Give `.subspan` its count, `row_size`; without it, the slot runs to the end of the page.

**Job 3: select**
- *Where:* `src/table.cpp`, replace the body of `execute_select`.
- *What select does,* for every row number from 0 while it is below `num_rows`:
  1. find its page, read-only (a `const Page&`);
  2. cut out its slot;
  3. deserialize the slot and print the row exactly as before.
- *Example:* a table with 14 rows reads row numbers 0 to 13: page 0's slots 0–12, then page 1's slot 0.
- *Trap 1:* `binding reference of type 'array<...>' to value of type 'const array<...>' drops 'const' qualifier`. Select took a `Page&` from its `const` table; it needs a `const Page&`.
- *Trap 2:* `RowsCrossThePageBoundary` reports `table.pages.size()` with `Which is: 13`. `/` and `%` are swapped in the helpers.

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 31`, and the same in `build-asan`

<details><summary>3b, hint 1</summary>Insert needs one <code>if</code> (add a page or not) and three lines after it: pick the page, serialize into its slot, count the row.</details>
<details><summary>3b, hint 2</summary>The page is <code>table.pages</code> at index <code>page_number(row number)</code>. The slot is that page as a span, <code>.subspan</code> from <code>byte_offset(row number)</code>, <code>row_size</code> long. Select does the same with a <code>const Page&amp;</code> and keeps what <code>deserialize_row</code> returns.</details>

---

## Step 4: Table full

**Why:** the table has a capacity, and only execute can know when it's reached, so execute must report it and `main` must print it. The project's error policy says how: an expected situation (bad input, a full table) is an outcome value, like lesson 04's `PrepareOutcome`; a failure of the environment (a file that can't be opened) is an exception, from lesson 11.

**Done looks like:** the end of the transcript under *Goal*, and `100% tests passed out of 33` in both build folders.

**Try this first:** create the input file of 1301 inserts (Step 4c uses it), then count what the program says today:
```sh
{ for i in $(seq 1 1301); do echo "insert $i user$i user$i@x.com"; done
  echo .exit; } > tests/e2e/table_full.in
./build/mini-db < tests/e2e/table_full.in | grep -c 'Executed\.'
```
It prints `1301`. `max_rows` exists, but nothing enforces it: insert added a 101st page. (`seq 1 1301` = the numbers 1 to 1301; `grep -c` = count matching lines.)

**The plan.** Three parts, each ending with something you can check:

| Part | You do | Then you see |
|---|---|---|
| 4a | execute returns an outcome; insert refuses when the table is full | the build **stops** in the callers, which ignore the new result. Expected |
| 4b | every caller uses the outcome | `100% tests passed out of 31` again; the program prints exactly what it printed before |
| 4c | two tests prove "full" | `100% tests passed out of 33`, in both build folders |

**Where the outcome travels** (end of this step):
```
main's loop:  read a line ──▶ prepare ──▶ Success ──▶ run_statement(table, statement)

run_statement:  execute_statement(table, statement, std::cout) ──▶ an ExecuteOutcome
                ──▶ switch:  Success   ──▶ prints "Executed."
                             TableFull ──▶ prints "Error: Table full."

execute_statement:  insert ──▶ execute_insert's outcome
                    select ──▶ prints the rows, then Success
```

### Your task

| Function | Gets | Returns | Who keeps the result |
|---|---|---|---|
| `execute_statement` (changed) | as before | **`ExecuteOutcome`**, `[[nodiscard]]` | `run_statement` switches on it; tests compare it |
| `execute_insert` (changed) | as before | `ExecuteOutcome`, `[[nodiscard]]` (rule 5: its result must be used) | `execute_statement` returns it |
| **`run_statement`** (new, `main.cpp`'s unnamed namespace) | the table (`minidb::Table&`, changed by insert) and the prepared statement (`const minidb::Statement&`, only read) | nothing | — it prints |

**Decided for you** (build exactly this):
- A new `enum class` **`ExecuteOutcome`** in `table.hpp`, with exactly two options: **`Success`** and **`TableFull`**.
- `execute_select` still returns nothing. *Why:* it can't fail; `execute_statement` returns `Success` after it.
- `run_statement` executes the statement with `std::cout` as the stream and prints from the outcome, with a `switch` (no `default:`, rule 2). *Why a helper:* `main` only routes (rule 3), and a `switch` on the outcome written inside `main` would sit too deep: inside the loop, an `if` and another `switch` (rule 7's nesting limit).

| Outcome | `run_statement` prints |
|---|---|
| `Success` | `Executed.` |
| `TableFull` | `Error: Table full.` |

**4a. Execute reports the outcome**

*Why:* the outcome is born where the capacity is checked, in insert.

*You end with:* `table.cpp` compiles; its callers don't yet, because they ignore the new result.

1. **`table.hpp`:** the enum, and `execute_statement` returns it, marked `[[nodiscard]]` (rule 5).
2. **`table.cpp` → `execute_insert`:** its **first** check: if `num_rows` is `>=` `max_rows`, return `TableFull` and change nothing (`>=`, not `==`: if the count ever got past the limit, insert still refuses instead of writing further). Otherwise insert as in Step 3 and return `Success` (rule 6). *Why first:* before a page might be added.

   | `num_rows` before | Insert returns | Table after |
   |---|---|---|
   | 0 … 1299 | `Success` | one more row (and maybe one more page) |
   | 1300 (`max_rows`) | `TableFull` | unchanged: 1300 rows, 100 pages |

3. **`table.cpp` → `execute_statement`:** for an insert, return insert's outcome; for a select, run it, then return `Success`. *Trap:* if you see `non-void function does not return a value in all control paths [-Werror,-Wreturn-type]`, a `case` ends with `break` instead of `return`.

✅ The build stops in `apps/main.cpp` and `tests/table_test.cpp`, each with `ignoring return value of function declared with 'nodiscard' attribute [-Werror,-Wunused-result]`. Ninja stops at the first failed file, so you may see the error for one file or both; fix both. `cmake --build build -- -k 0` (*keep going*) lists every error at once. *Expected:* 4b fixes every caller.

<details><summary>4a, hint</summary>The full check is lesson 04's early return: one <code>if</code> at the top of <code>execute_insert</code>. In <code>execute_statement</code>, each <code>case</code> ends with a <code>return</code>.</details>

**4b. Every caller uses the outcome**

*Why:* an outcome nobody reads is a failure nobody sees.

*You end with:* the same 31 tests passing, and the program printing exactly what it printed before.

1. **`main.cpp`:** `run_statement` as decided above, and `main`'s `Success` case for a prepared statement calls it instead of executing and printing itself.
2. **`table_test.cpp`:** every existing `execute_statement` call becomes a check that it returns `Success`, with `ASSERT_EQ`. *Why `ASSERT`:* if an insert fails, the checks after it mean nothing (lesson 07's gate).

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 31`

<details><summary>4b, hint</summary><code>run_statement</code> is lesson 02's pattern again: a <code>switch</code> with one <code>case</code> per option of the enum, each printing its line and ending with <code>break</code>.</details>

**4c. Prove "full"**

*Why:* the capacity is a promise, so it gets a unit test (any capacity) and a transcript (this program's 1300).

*You end with:* two new tests, 33 in all:
```
InsertIntoFullTableFails (unit test)
1. insert (1, a, a@x.com)  max_rows times   ASSERT_EQ each: Success
2. insert (2, b, b@x.com)  once             EXPECT_EQ TableFull
3. table.pages.size() is max_pages          EXPECT_EQ (nothing changed)
4. select                                   ASSERT_EQ Success
5. lines printed: max_rows                  ASSERT_EQ (before .back())
6. the last line: "(1, a, a@x.com)"         EXPECT_EQ

e2e.table_full (transcript)
1301 inserts ──▶ 1300 × "Executed.", then "Error: Table full.", then "db > "
```

| Test | Its job (rule 15) | So its numbers are |
|---|---|---|
| `InsertIntoFullTableFails` | "full means no room left" must hold at **whatever** the capacity is | named: `minidb::max_rows`, `minidb::max_pages`. If the capacity changes, it still tests the edge |
| `e2e.table_full` | states what **this** program prints to a user | literal: 1301 inserts, recorded once and checked by you |

1. **The test `ExecuteStatement.InsertIntoFullTableFails`**, as in the picture. *Tool:* `RowsCrossThePageBoundary`'s statements and `split_lines`. Check the `TableFull` outcome with `EXPECT_EQ`, so the page check still runs if it fails. *Trap:* if `table.pages.size()` says `Which is: 101`, the full check comes after a page was added.
2. **The transcript `e2e.table_full`.** In `CMakeLists.txt`, copy the `e2e.errors` block, paste the copy directly below it, and change its three `errors` to `table_full`. Record the expected output as in lesson 07: `./build/mini-db < tests/e2e/table_full.in > tests/e2e/table_full.expected`. Then check it by hand: `grep -c 'Executed\.' tests/e2e/table_full.expected` prints `1300`, and `tail -n 2 tests/e2e/table_full.expected` shows `db > Error: Table full.` and then `db > ` with no line break after it.

<details><summary>4c, hint</summary>The unit test is <code>RowsCrossThePageBoundary</code> with <code>max_rows</code> in place of <code>rows_per_page</code>, every insert's outcome checked, and the page check after the refused insert.</details>

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 33`, and the same in `build-asan`. Without the full check, `InsertIntoFullTableFails` fails with `Which is: 4-byte object <00-00 00-00>` (that's `Success`, option 0) and `e2e.table_full` fails too.

---

## Clean up

**Why:** lesson 08 wrote its offsets and test buffers before `static_assert` and `std::array` existed. Now the code itself can say "these numbers add up" and "this size never changes".

**Done looks like:** the same 33 tests pass in both folders, and the only size numbers left in `include`, `src` and `apps` are `4096` and `100`:
```
$ grep -rnwE '4096|293|13|100|1300' include src apps
include/minidb/page.hpp:8:constexpr std::size_t page_size{4096};
include/minidb/table.hpp:16:constexpr std::size_t max_pages{100};
```
(`-w` = whole words only, `-E` = `|` means "or".) Your output should match this exactly, except perhaps the line numbers.

No new behavior. Check every file against the [clean-code rules](clean-code.md) 1–18. Rule 18 is new: sizes known while compiling are derived, checked with `static_assert`, and fixed-size buffers are `std::array`.

1. **`row_serialization.cpp`: the layout adds up.** Under the two length checks, a `static_assert` that `email_offset + max_email_length` equals `row_size`, with the message `"the row layout must add up to row_size"`. *Why:* the offsets live in the source and `row_size` in the header; now they can't drift apart. *Trap:* none today. Forget the `+ sizeof(std::byte)` in `email_offset`, and the build stops with `expression evaluates to '292 == 293'`.
2. **`row_serialization_test.cpp`: fixed-size buffers.** Four byte buffers change type; what they hold stays the same:

   | Buffer | Today | After |
   |---|---|---|
   | `expected` (`GoldenBytes`), `bytes` (both round-trip tests) | a `std::vector` of `row_size` zero bytes | a `std::array<std::byte, minidb::row_size>`, initialized with `{}` (all zeros) |
   | `actual` (`GoldenBytes`) | a `std::vector` of `row_size` bytes, all 255 | the same array type with `{}`, then `.fill(std::byte{255})` on the next line (`.fill(v)` sets every element to `v`; `std::array` has no "count and value" form like the vector's, so the fill is a separate line) |

   `<vector>` goes, `<array>` comes (rule 10). *Why `row_size` and not 293:* the buffer must be the size the functions use; `RowSizeIs293` is the one test that states 293. *Trap:* `.fill(255)` stops the build with `reference to type 'const value_type' (aka 'const std::byte') could not bind to an rvalue of type 'int'`.
3. **Let the tools judge** (rule 16): run the *Done when* checks.

✅ Same output as before · `ctest` → `100% tests passed out of 33` in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` → `100% tests passed out of 33` (30 + `RowsCrossThePageBoundary`, `InsertIntoFullTableFails`, `e2e.table_full`)
- [ ] the same in `build-asan/`
- [ ] with `max_email_length` set to `300`, the build stops with `an email length must fit in one byte` (then undo)
- [ ] `grep -rnwE '4096|293|13|100|1300' include src apps` prints exactly two lines: `page_size` and `max_pages`
- [ ] `grep -c 'Executed\.' tests/e2e/table_full.expected` prints `1300`, and `e2e.table_full` passes
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] [clean-code rules](clean-code.md) 1–18 hold

## Check yourself
<details><summary>1. Why must <code>page_size</code> be <code>constexpr</code>, and not a plain variable set while the program runs?</summary>
It's part of the type <code>std::array&lt;std::byte, page_size&gt;</code>, and a type must be fully known while compiling.
</details>

<details><summary>2. A row has id 500 and is the 3rd row inserted. Which page and byte offset hold it?</summary>
The id doesn't matter, only the position: row number 2 → page 0, offset 2 × 293 = 586.
</details>

<details><summary>3. Draw the table after 27 inserts: <code>num_rows</code>, how many pages, and which slots of the last page are used.</summary>
<code>num_rows</code> 27. Row numbers 0 to 26: page 0 holds 0–12, page 1 holds 13–25, page 2 holds only 26 (26 / 13 = 2, 26 % 13 = 0). So 3 pages, and the last page uses slot 0 only.
</details>

<details><summary>4. Why would a test that inserts only one row never notice swapped <code>/</code> and <code>%</code>?</summary>
Row number 0 gives page 0, slot 0 with either formula. Row 14 hides the swap too (both give 1). Row 13 shows it: page 1, slot 0, against page 0, slot 1.
</details>

<details><summary>5. (From lesson 08) Why does <code>serialize_row</code> zero its whole slot first, now that new pages start as zeros anyway?</summary>
A serialized row must be the same bytes whatever the slot held before. From lesson 11, pages come from a file and may hold old data.
</details>

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-08-row-serialization..lesson-09-pages
```

## DSA corner (optional)
**Fixed-size records in fixed-size blocks.** The table is now a two-level array: the vector of pages, and inside each page an array of 13 slots.
```
row numbers:   0 … 12      13 … 25      26 … 38
             ┌──────────┐┌──────────┐┌──────────┐
pages:       │ page 0   ││ page 1   ││ page 2   │ …
             └──────────┘└──────────┘└──────────┘
             each: 13 slots × 293 B + 287 B unused
```
Because every row has the same size, a row's address is **computed**, never searched for.

| Operation | Cost | Why |
|---|---|---|
| find the slot of row number `r` | O(1) | one division and one remainder |
| insert at the end | amortized O(1) | a new page every 13 rows; the vector of pages grows like any vector (lesson 05) |
| select (full scan) | O(n) | every row is deserialized once |
| find the row with a given **id** | O(n) | rows are in insert order, not sorted by id. The B+tree (lessons 16–22) fixes this |

**Try it:** by hand, find the page and byte offset of row number 1000. Then imagine a row of 2049 bytes: how many fit in a page, and how much of each page is wasted?

<details><summary>Check: which page and byte offset hold row number 500?</summary>
500 / 13 = 38, remainder 6 → page 38, offset 6 × 293 = 1758.
</details>

- [CMU 15-445 notes, lecture 3: database storage (PDF)](https://15445.courses.cs.cmu.edu/fall2025/notes/03-storage1.pdf): pages, and why databases manage them themselves
- [SQLite file format: pages](https://www.sqlite.org/fileformat2.html#pages): a real database's page sizes and layout
