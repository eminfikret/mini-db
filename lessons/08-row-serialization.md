# 08. Row serialization

> Lesson v5 (2026-12-08): every step opens with **Why** and **Done looks like**; Step 3 shows both round-trip rows byte by byte and has its own toy; each explanation links to one page to read more. Same design, names and tests as before.

## Goal
Turn a `Row` into exactly **293 bytes**, and those bytes back into the same `Row`. Lesson 09 stores rows in pages of bytes, and lesson 11 writes those pages to a file. Both need rows as bytes, so this lesson builds the translation.

**New in this lesson:** `std::byte` · `std::span` · `std::memcpy`

**Builds on:** `Row` and the limits `max_username_length`, `max_email_length` (lesson 04) · `constexpr`, `static_cast` (04) · references, range-based `for` (05) · headers, sources, unnamed namespace (06) · GoogleTest, CTest, ASan (07).

## Where the bytes go: now and later
| Lesson | Who calls `serialize_row` | Where the 293 bytes end up |
|---|---|---|
| **08 (this one)** | the tests | a `std::vector<std::byte>` the test creates. It disappears when the test ends |
| 09 | the table, on every `insert` | a slot inside a **page**: a 4096-byte block in memory that holds 13 rows |
| 11 | nobody new: the rows stay in their pages, and the pages are written whole to a file when the database closes | a **file on disk**. From here on, data survives a restart |

In this lesson **nothing is saved permanently**. The functions only translate.

## Words
| Word | Means |
|---|---|
| **byte** | 8 bits: a number from 0 to 255. A plain letter like `a` is one byte (number 97) |
| **buffer** | a block of bytes set aside to hold data. Here: 293 bytes for one row |
| **field** | one part of the row with a fixed size: id 4 bytes, username 32, email 255 |
| **offset** | how many bytes from the start of the buffer something **begins**. Offset 0 = the first byte. Not the end |
| **length byte** | one byte in front of a text field, holding how many of its characters are real text |
| **serialize / deserialize** | turn a value into bytes / rebuild the value from bytes |
| **round trip** | serialize, then deserialize: you must get back exactly what you started with |

### Headers this lesson uses
A header is a file of ready-made names. `#include <name>` pastes those names into your file. A name starting with **`c`** (like `cstddef`) is an old **C** header brought into C++: `c` + the C name without `.h` (`stddef.h` → `<cstddef>`).

| Header | The name stands for | Gives you |
|---|---|---|
| `<cstddef>` | **C** **st**an**d**ard **def**initions (C's `stddef.h`) | `std::size_t`, `std::byte` |
| `<cstdint>` | **C** **st**andar**d** **int**eger types | `std::uint32_t`, `std::uint16_t` (whole numbers with an exact size; more: [learncpp 4.6: Fixed-width integers and size_t](https://www.learncpp.com/cpp-tutorial/fixed-width-integers-and-size-t/)) |
| `<cstring>` | **C** **string** functions (C's `string.h`) | `std::memcpy`, `std::memset`. Works on raw bytes; not the same as `<string>` |
| `<span>` | a span: a stretch of memory | `std::span` |
| `<algorithm>` | the standard algorithms (ready-made loops) | `std::ranges::fill` (set every element to one value) |
| `<array>`, `<vector>`, `<string>` | the type with that name | `std::array`, `std::vector`, `std::string` |
| `<iostream>` | **i**nput/**o**utput **stream** | `std::cout` (print), `std::cin` (read) |

All of them are in the [glossary](glossary.md#standard-headers) (more: [cppreference: C++ standard library headers](https://en.cppreference.com/w/cpp/headers)).

---

## Step 1: The row format

**Why:** both functions, and lessons 09 and 11, must agree on which byte means what, so the format is fixed once, here, with its total size.

**Done looks like:** a new header holding one constant, `row_size` = 4 + 1 + 32 + 1 + 255 = **293**, and one new test that checks it: `100% tests passed out of 27`.

**Try this first:** create `tests/row_serialization_test.cpp`, add it to `minidb_tests` in `CMakeLists.txt`, and write a throwaway test expecting `sizeof(minidb::Row)` to equal `0`. Run `ctest`. It fails with `Which is: 56` (GCC on Linux: `72`). A row can hold a 255-character email, yet a `Row` is only 56 bytes. Delete the throwaway test.

### Know: why a `Row` isn't its bytes
`sizeof` (*size of*) gives how many bytes a type takes: `sizeof(std::uint32_t)` is `4` (more: [learncpp 4.3: Object sizes and the sizeof operator](https://www.learncpp.com/cpp-tutorial/object-sizes-and-the-sizeof-operator/)).

A `Row` is 56 bytes because:
- a `std::string` holds only the **address** of its characters, which live elsewhere in memory. Saved to a file, that address means nothing the next time the program runs
- the compiler adds **padding**: unused bytes between members, with leftover contents (more: [Wikipedia: Data structure alignment](https://en.wikipedia.org/wiki/Data_structure_alignment))

So the database defines its own **format**: which byte means what.

### Know: the format, with a real row
The row `1, alice, a@x.co`:
```
offset:   0  1  2  3   4   5  6  7  8  9  10 … 36   37  38 39 40 41 42 43  44 … 292
        [ 1  0  0  0 ][ 5 ][ a  l  i  c  e  0 …  0 ][ 6 ][ a  @  x  .  c  o   0 …  0 ]
          id            ↑    username box (32)        ↑    email box (255)
            username's length byte        email's length byte
```
- Each text box has a **fixed size**. The unused rest is filled with zeros.
- The **length byte** in front of each box says how many characters are real: 5 for `alice`, 6 for `a@x.co`. Reading the row back, you copy exactly that many and ignore the zeros.

| Don't mix up | Fixed or per row? | Example |
|---|---|---|
| where a field **is** (its offset) | fixed for every row | the username always starts at offset 5 |
| the number **in** a length byte | different per row | 5 for `alice`, 3 for `bob` |

A text never overflows its box: lesson 04's prepare already rejects longer names (`String is too long.`).

| Offset | Size | Contents |
|---|---|---|
| 0 | 4 | `id` (`std::uint32_t`) |
| 4 | 1 | username's length byte, 0 to 32 |
| 5 | 32 | username's characters, then zeros |
| 37 | 1 | email's length byte, 0 to 255 |
| 38 | 255 | email's characters, then zeros |
| | **293** | total |

### Know: `std::byte`
`std::byte` (`#include <cstddef>`) is **one raw byte**: 8 bits, not a character, not a number (Core Guidelines [SL.str.5](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#slstr5-use-stdbyte-to-refer-to-byte-values-that-do-not-necessarily-represent-characters); more: [cppreference: std::byte and std::to_integer](https://en.cppreference.com/w/cpp/types/byte)).
```cpp
std::byte flags{65};                       // a byte holding 65
int value = std::to_integer<int>(flags);   // 65: byte → number
std::byte half = static_cast<std::byte>(value / 2);   // number → byte
```
- No arithmetic on bytes: `flags + 1` doesn't compile. *Why:* a byte isn't a number, so mistakes fail loudly.
- `sizeof(std::byte)` is 1.

### Your task
1. **Create `include/minidb/row_serialization.hpp`**, which includes `row.hpp`. *Tool:* a header with an include guard (lesson 06, rule 13). *Trap:* without `#include "minidb/row.hpp"` the build stops with `use of undeclared identifier 'max_username_length'`.
2. **Add the constant `row_size`** (`constexpr std::size_t`), built from the five sizes in the table's order: the id's type, one length byte, `max_username_length`, one length byte, `max_email_length`. Never type 293. *Why:* rule 8: if a limit changes, `row_size` follows. *Tool:* `sizeof` (above). *Trap:* `sizeof(std::string)` in place of the two limits measures the string object (24 bytes), not the text box, so the test below prints `Which is: 54`.
3. **Test `RowSerialization.RowSizeIs293`**: `minidb::row_size` equals `293`, written literally (rule 15). *Tool:* a GoogleTest check (lesson 07). *Trap:* comparing with a sum of the limits instead of `293` makes a test that agrees with any value.

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 27`

---

## Step 2: Serialize a row

**Why:** a page (lesson 09) and then a file (lesson 11) store bytes, not `Row` objects, so a function must write one row into a 293-byte buffer it's given.

**Done looks like:** `serialize_row` turns the row `258, ann, a@b.cd` into exactly the 293 bytes of the answer key in 2a, and the test `GoldenBytes` checks it: `100% tests passed out of 28`.

**Try this first:** predict what this prints, then run it. Save it **outside** the project as `~/toy.cpp`, then run `clang++ -std=c++20 ~/toy.cpp -o ~/toy && ~/toy`.
```cpp
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <span>
#include <string>
#include <vector>

int main() {
    // 1. copy text into the middle of a buffer
    const std::string word = "dog";
    std::vector<char> line(8, '.');
    std::memcpy(std::span{line}.subspan(2).data(), word.data(), word.size());
    for (char c : line) { std::cout << c; }
    std::cout << '\n';

    // 2. copy a number's bytes into a buffer
    const std::uint16_t year = 2026;
    std::array<std::byte, 2> raw{};
    std::memcpy(raw.data(), &year, sizeof(year));
    std::cout << std::to_integer<int>(raw[0]) << ' ' << std::to_integer<int>(raw[1]) << '\n';

    // 3. put a small count into ONE byte
    const std::string pet = "cat";
    std::array<std::byte, 4> box{};
    box[1] = static_cast<std::byte>(pet.size());
    for (std::byte b : box) { std::cout << std::to_integer<int>(b) << ' '; }
    std::cout << '\n';
}
```
<details><summary>Answer</summary>

```
..dog...
234 7
0 3 0 0
```
`dog` lands at position 2 of the dots. 2026 = 7 × 256 + 234, and the smallest part comes first (see byte order below). `cat` has 3 letters, so box 1 holds 3.
</details>

Then change `subspan(2)` to `subspan(5)` and predict again. Delete the toy when done.

### Know: text is already bytes (`.data()` and `.size()`)
A `char` is one byte, and a string keeps its characters side by side in memory. So a string's letters **already are** a run of bytes. Copying them needs no conversion and **no loop**: one `std::memcpy` copies all of them at once, like `dog` in the toy (more: [learncpp 5.7: Introduction to std::string](https://www.learncpp.com/cpp-tutorial/introduction-to-stdstring/)).

```
name (the string object)                    its characters, elsewhere in memory
[ address of the letters ──────────────▶ ]  [ a ][ n ][ n ]
[ count: 3                               ]    ↑
  ↑ &name = address of the OBJECT             name.data() = address of the LETTERS
```

| For `std::string name = "ann";` | Gives | Use it as `memcpy`'s |
|---|---|---|
| `name.data()` | the address of the first letter, `a` | `from` (where the letters are) |
| `name.size()` | how many letters: 3 (= how many bytes) | `count` |
| `&name` | the address of the string **object** (the box on the left) | never, for text: copying from here copies an address, not the letters |

Two pairs that look alike:

| | Means | Example |
|---|---|---|
| `&x` | address of **one variable** | `&row.id`: the id's 4 bytes |
| `x.data()` | address of the **elements** of a string, vector, array or span | `name.data()`: the letters |
| `sizeof(x)` | bytes of the **object itself**, the same for every value | `sizeof(name)` is 24 whatever the text; `sizeof` of a span is 16 |
| `x.size()` | how many **elements** it holds or views right now | `name.size()` is 3; a 293-byte span's `.size()` is 293 |

### Know: one byte is written directly, not copied
A length byte is **one** box, so it needs no `std::memcpy`. Part 3 of the toy shows the pattern:

| Piece | In the toy | Means |
|---|---|---|
| `box[1]` | the box at position 1 | one element of the buffer, type `std::byte`. You can assign to it with `=` |
| `pet.size()` | 3 | a `std::size_t`: **8** bytes big, even when it holds 3 |
| `static_cast<std::byte>(…)` | 3 as one byte | squeezes the number into 1 byte. Safe only when it is at most 255 (more: [learncpp 4.12: Type conversion and static_cast](https://www.learncpp.com/cpp-tutorial/introduction-to-type-conversion-and-static_cast/)) |

- *Why the cast?* An 8-byte number doesn't go into a 1-byte box by itself: `-Wconversion` stops the build. The cast says "I know it fits".
- *Why not `std::memcpy` 1 byte out of the number?* That copies whichever byte sits first in memory. It gives 3 only on little-endian machines, and the reader has to know that trick.

### Know: `std::memcpy`
`std::memcpy(to, from, count)` (*memory copy*, `#include <cstring>`) copies `count` raw bytes from one address to another (more: [cppreference: std::memcpy](https://en.cppreference.com/w/cpp/string/byte/memcpy)).

| Argument | Means | How you get it |
|---|---|---|
| `to` | address where the bytes go | one variable: `&x` · a vector, string or span: `.data()` · position N inside a buffer: `buffer.subspan(N).data()` |
| `from` | address the bytes come from | the same ways |
| `count` | how many bytes | a number: `sizeof(x)` · a text: `.size()` |

- `&x` (the `&` **before** a variable) = the address of `x`. After a type, `&` still means a reference (more: [learncpp 12.7: Introduction to pointers](https://www.learncpp.com/cpp-tutorial/introduction-to-pointers/)).
- ⚠️ It never checks that `count` bytes fit at `to`. Too many = a **buffer overflow** (writing over whatever comes next; more: [Wikipedia: Buffer overflow](https://en.wikipedia.org/wiki/Buffer_overflow)). ASan in `build-asan` catches it.
- Bytes go in and out of buffers **only** with `std::memcpy`, never by reading a buffer as another type with `reinterpret_cast`, which is undefined behavior (Core Guidelines [ES.48](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#es48-avoid-casts); more: [cppreference: type aliasing](https://en.cppreference.com/w/cpp/language/reinterpret_cast#Type_aliasing)).

### Know: `std::span`
`std::span<T>` (`#include <span>`) is a **view** of elements side by side in memory: where they start + how many. It owns nothing (more: [cppreference: std::span](https://en.cppreference.com/w/cpp/container/span)).
```cpp
int total(std::span<const int> scores) {
    int sum = 0;
    for (int score : scores) { sum += score; }
    return sum;
}
std::vector<int> week{3, 5, 2, 7, 1, 4, 6};
total(week);                            // 28: a vector becomes a span by itself
total(std::span{week}.subspan(5, 2));   // 10: elements 5 and 6 only
```
| | Means |
|---|---|
| `std::span<const T>` / `std::span<T>` | read-only view / the function may change the elements |
| `.subspan(offset, count)` | a smaller view starting at `offset`. Without `count`: to the end |
| `.size()`, `[i]`, `.data()` | element count, element `i`, address of the first element |

- Pass spans **by value** ([F.16](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#f16-for-in-parameters-pass-cheaply-copied-types-by-value-and-others-by-reference-to-const)): it's just two small numbers.
- *Why not "an address plus a length"?* In a span they travel together and can't get out of step ([I.13](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#i13-do-not-pass-an-array-as-a-single-pointer), [F.24](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#f24-use-a-spant-or-a-span_pt-to-designate-a-half-open-sequence)).

### Know: how a number bigger than 255 is stored (byte order)
*Why you need this:* the id is a 4-byte number, and your test must say which value sits in each of its 4 boxes.

One box (one byte) holds a single number from 0 to 255. A bigger number is spread over several boxes, and **each box has a worth**: box 0 counts ones, box 1 counts 256s, box 2 counts 65,536s (256 × 256), box 3 counts 16,777,216s (256 × 256 × 256). The number is each box's value times its worth, added up:

```
box:        0         1          2              3
value:    [ 2 ]     [ 1 ]      [ 0 ]          [ 0 ]
worth:     × 1      × 256     × 65,536     × 16,777,216
            2    +   256    +     0      +       0        = 258
```

It's the same rule as decimal digits, with 256 in place of 10. In 258 the digit 8 is worth 1 each, the 5 is worth 10 each and the 2 is worth 100 each: 8 + 50 + 200. Bytes count in 256s instead of 10s.

**One in each box.** Each box's worth on its own:

| Number | Boxes 0, 1, 2, 3 | Because |
|---|---|---|
| 1 | 1, 0, 0, 0 | 1 one |
| 256 | 0, 1, 0, 0 | 1 × 256 |
| 65,536 | 0, 0, 1, 0 | 1 × 65,536 |
| 16,777,216 | 0, 0, 0, 1 | 1 × 16,777,216 |

**From a number to its boxes:** divide by 256 again and again. Each remainder fills the next box, starting at box 0, and you stop when the result is 0. For 70,000:

```
70,000 ÷ 256 = 273, remainder 112   → box 0 = 112
   273 ÷ 256 =   1, remainder  17   → box 1 = 17
     1 ÷ 256 =   0, remainder   1   → box 2 = 1
                                      box 3 = 0 (nothing left)

check: 112 × 1 + 17 × 256 + 1 × 65,536 = 112 + 4,352 + 65,536 = 70,000
```

| Number | Boxes 0, 1, 2, 3 (your Mac) | Same number, big-endian |
|---|---|---|
| 258 | 2, 1, 0, 0 | 0, 0, 1, 2 |
| 70,000 | 112, 17, 1, 0 | 0, 1, 17, 112 |
| 16,909,060 | 4, 3, 2, 1 | 1, 2, 3, 4 |
| 4,294,967,295 (the largest `std::uint32_t`) | 255, 255, 255, 255 | 255, 255, 255, 255 |

**Why the smallest part comes first:** that's the order your machine keeps numbers in memory, called **little-endian** ("little end first"). Every x86-64 and ARM64 machine (your Mac too) does it this way, and `std::memcpy` copies the bytes exactly as they sit in memory. The other order, **big-endian** ("big end first", the last column), puts the largest part in box 0. It's how we write decimal numbers, and it's used in network messages and some file formats. The same 4 boxes then mean a different number, so a file written on one kind of machine reads wrong on the other (lesson 16 fixes this by choosing one order for the file; more: [Wikipedia: Endianness](https://en.wikipedia.org/wiki/Endianness)).

<details><summary>Check: which values go in boxes 0–3 for the id 300?</summary>

300 ÷ 256 = 1, remainder 44, so the boxes hold `44 1 0 0`. Check: 44 × 1 + 1 × 256 = 300.
</details>

### Know: offsets, each from the one before
Each field begins where the previous one ends (previous offset + previous size):

| Field | = previous + size | Offset |
|---|---|---|
| id | first | 0 |
| username's length byte | 0 + 4 | 4 |
| username's text | 4 + 1 | 5 |
| email's length byte | 5 + 32 | 37 |
| email's text | 37 + 1 | 38 |

Only 0 is typed. *Why:* change a limit, and every offset after it moves by itself. Typed 37 and 38 would stay wrong.

### Your task

**The function `serialize_row`:**

| | What it is | Who provides it | What `serialize_row` does with it |
|---|---|---|---|
| parameter 1: the row, `const Row&` | the row to store | the caller (today: the test; lesson 09: the table) | only **reads** its three fields |
| parameter 2: the destination, `std::span<std::byte>` by value, 293 bytes | a view of a buffer that lives in the **caller's** memory | the caller (today: a test vector; lesson 09: a slot in a page) | **writes** all 293 bytes |
| returns | nothing | | the result **is** the filled buffer. The caller already has it |

How the two parameters meet:
```
row.id                ──copy 4 bytes──▶  destination at offset 0
row.username.size()   ──one byte──────▶  destination at offset 4
row.username chars    ──copy──────────▶  destination from offset 5
row.email.size()      ──one byte──────▶  destination at offset 37
row.email chars       ──copy──────────▶  destination from offset 38
(every other byte: 0)
```

**Fixed:**
- Declared in `row_serialization.hpp`. Defined in a new **`src/row_serialization.cpp`**, added to `minidb_core` in `CMakeLists.txt`.
- The five offsets: `constexpr std::size_t` constants in an **unnamed namespace** in that `.cpp`, computed as above. Add each one in the sub-step that first uses it. *Why:* `-Werror` turns an unused constant into a build error.
- **Known simplifications:** it trusts that the destination is 293 bytes and the texts fit (lesson 18's `assert` checks this). It uses the machine's byte order, so files won't read on big-endian machines (lesson 16 fixes this).

**Left to you:** the constants' names (one style for all, e.g. all `_offset`). Everything else has one way, given below.

Each sub-step has the same parts: **Why** (what it's for) · **You end with** (the result, shown) · numbered **jobs**, each with its **tool** (where you saw it) and its **trap** (the mistake to avoid, and what it looks like) · a **✅** check · hints from a nudge to the full idea. Open a hint only when you're stuck.

**2a. The answer-key test**

*Why:* `serialize_row` will turn a row into 293 bytes. To know whether it did that right, you need the correct 293 bytes written down **before** the function exists, worked out by hand from the format picture in Step 1. That list is the **answer key**. It's like checking a calculator: you work out 7 × 8 = 56 on paper first, then see whether the calculator agrees.

*You end with:* a test that does these four things:

```
1. actual, before the call: 293 boxes, every one holding 255
   [255][255][255][255][255] … [255]

2. serialize_row( row {258, "ann", "a@b.cd"}, actual )      ← writes into actual

3. expected = the answer key, typed by you:
offset:  0  1  2  3    4    5  6  7  8 … 36    37    38 39 40 41 42 43  44 … 292
       [ 2  1  0  0 ][ 3 ][ a  n  n  0 …  0 ][ 6 ][ a  @  b  .  c  d   0 …  0 ]
         id 258        ↑   username box (32)    ↑   email box (255)
              length of "ann"         length of "a@b.cd"

4. one check: actual equals expected, all 293 boxes
```

Where each value in the answer key comes from:

| Offset | Value | Comes from |
|---|---|---|
| 0, 1, 2, 3 | 2, 1, 0, 0 | the id 258. One box holds 0 to 255, so 258 doesn't fit in one. 258 = **1** × 256 + **2**: a "ones" part (2) and a "256s" part (1). The id has 4 boxes and the smallest part goes first (byte order, below): 2, then 1, then 0, 0 |
| 4 | 3 | `ann` has 3 letters |
| 5, 6, 7 | `a`, `n`, `n` | the letters of `ann`, one per box |
| 37 | 6 | `a@b.cd` has 6 characters |
| 38 to 43 | `a`, `@`, `b`, `.`, `c`, `d` | the characters of `a@b.cd`, one per box |
| every other box | 0 | unused space is zeros (Step 1) |

| Don't mix up | In `serialize_row` (the code) | In the answer key (the test) |
|---|---|---|
| numbers | never type 293 or 37: derive them, so they follow when a limit changes | type every value by hand: 2, 1, 3, `'a'`… |
| why | the code must stay right when the format changes | the key must not share the code's reasoning. If the test computed the bytes the way the function does (from `row.id`, `.size()`, a loop), a mistake would appear in both, and the test would still pass |

1. **Make `actual`.** In `tests/row_serialization_test.cpp`, under `RowSizeIs293`, start the test `RowSerialization.GoldenBytes`. Make a `std::vector<std::byte>` of `minidb::row_size` boxes, every box holding 255. *Why 255:* the answer key has no 255 anywhere, so if `serialize_row` forgets a box, that box stays 255 and the check fails. A buffer that started at 0 would hide the mistake, because a forgotten box would already hold the right 0. *Tool:* a vector built from a count and a value, like `line(8, '.')` in the toy (more: [learncpp 16.2: std::vector and list constructors](https://www.learncpp.com/cpp-tutorial/introduction-to-stdvector-and-list-constructors/)). *Trap:* a plain `255` is an `int`, not a byte. Write it with braces, `std::byte{255}`, like `std::byte flags{65}` in Step 1.
2. **Type the answer key.** Make a second vector, `expected`, of `minidb::row_size` boxes. Given only a count, a vector starts with every box at 0. Then set the 14 non-zero boxes from the table, one line per box, with `[offset]`. *Trap 1:* one value per box. `std::byte{258}` stops the build with `constant expression evaluates to 258 which cannot be narrowed to type 'std::byte'`, because 258 doesn't fit in one box. *Trap 2:* no `row.id`, no `.size()`, no loop here. Every value is typed.
3. **Call, then compare.** Make the row `258, ann, a@b.cd` as a `const minidb::Row`, call `minidb::serialize_row` with the row and `actual` (a vector turns into a span by itself), then compare `actual` and `expected` in one `EXPECT_EQ`. Two vectors compare box by box.

<details><summary>Before you build: say it back</summary>

In one sentence: what is the answer key, and why do boxes 0 and 1 hold 2 and 1?

*Answer:* the 293 bytes `serialize_row` must produce for this row, worked out by hand from the format. 258 = 1 × 256 + 2, and the smallest part goes first.
</details>

✅ The build stops with `no member named 'serialize_row' in namespace 'minidb'`. *Expected:* the function comes in 2b. The test is ready and waiting for it.

<details><summary>2a, hint 1</summary>The answer key is one line that makes <code>minidb::row_size</code> zero bytes, plus 14 short lines that each set one box.</details>
<details><summary>2a, hint 2 (the data, in full)</summary>Box 0 gets <code>std::byte{2}</code>, box 1 gets <code>std::byte{1}</code>, box 4 gets <code>std::byte{3}</code>, boxes 5, 6, 7 get <code>std::byte{'a'}</code>, <code>std::byte{'n'}</code>, <code>std::byte{'n'}</code>, box 37 gets <code>std::byte{6}</code>, and boxes 38 to 43 get <code>'a'</code>, <code>'@'</code>, <code>'b'</code>, <code>'.'</code>, <code>'c'</code>, <code>'d'</code>, each written the same way.</details>

**2b. `serialize_row`: zeros and the id**

*Why:* every box the row doesn't use must be 0, and the id comes first in the format.

*You end with:* the test builds and runs. `actual` now starts like this, and the rest is all zeros:
```
offset:  0  1  2  3  4  5  6  7 …
       [ 2  1  0  0  0  0  0  0 … ]
```

1. **Create the function** as listed under *Fixed* above: declared in the header, defined in `src/row_serialization.cpp`, which is added to `minidb_core`. Add the constant `id_offset`.
2. **Zero the destination.** *Tool:* `std::ranges::fill(range, value)` from `<algorithm>` sets every element of a span or vector to `value`. The span knows its own size, so you don't pass a count (more: [cppreference: std::ranges::fill](https://en.cppreference.com/w/cpp/algorithm/ranges/fill)). *Trap:* the value is a byte, `std::byte{0}`, not `0`.
3. **Copy the id to offset 0.** *Tool:* `std::memcpy` (its argument table). *Trap:* `to` is a position inside the destination, `from` is the address of the id, `count` is the id's size. `sizeof(destination)` is the span object (16), not 293.

✅ zero warnings · 28 tests, only `GoldenBytes` fails. GoogleTest prints the first 32 boxes of each vector, each as `1-byte object <02>` (hexadecimal: `<61>` = 97 = `a`). Boxes 0–3 now match.

<details><summary>2b, hint</summary>The id's <code>to</code> is <code>destination.subspan(id_offset).data()</code>, its <code>from</code> is the address of <code>row.id</code>, its <code>count</code> is the size of <code>row.id</code>.</details>

**2c. The username**

*Why:* the reader of the row needs the username's length (box 4) to know how many of the 32 boxes are real letters.

*You end with:*
```
offset:  0  1  2  3    4    5  6  7  8 …
       [ 2  1  0  0 ][ 3 ][ a  n  n  0 … ]
```

1. **Add the constants you now need:** `username_length_offset` and `username_offset` (the offsets table).
2. **Write the length byte** at `username_length_offset`. *Tool:* "one byte is written directly" (toy part 3). *Trap:* `.size()` is 8 bytes and the box is 1, so the number needs the cast. Without it the build stops with `implicit conversion loses integer precision`. No `std::memcpy` here.
3. **Copy the letters** to `username_offset`. *Tool:* `std::memcpy` and "text is already bytes". *Trap:* the letters come from `.data()` with count `.size()`. `&row.username` and `sizeof(row.username)` are the string **object** (24 bytes), not its letters.

✅ zero warnings · still only `GoldenBytes` fails, but now the first 8 boxes of the two vectors match.

<details><summary>2c, hint 1</summary>The length byte is one element of <code>destination</code>, picked with <code>[ ]</code>, like <code>box[1]</code> in the toy.</details>
<details><summary>2c, hint 2</summary>Element <code>username_length_offset</code> of <code>destination</code> gets the username's <code>.size()</code>, turned into a <code>std::byte</code> with <code>static_cast</code>. Then one <code>std::memcpy</code>: to = the destination from <code>username_offset</code>, from = the username's <code>.data()</code>, count = its <code>.size()</code>.</details>

**2d. The email**

*Why:* the same as the username, for the second text.

*You end with:* box 37 holds 6, and boxes 38 to 43 hold `a@b.cd`: exactly the answer key.

The same three jobs as 2c, with `email_length_offset` and `email_offset`. *Trap:* the email's length byte goes at 37, not right after the username's letters (at 8). The username box is always 32 boxes, whatever the name.

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 28`

---

## Step 3: Deserialize, and the round trip

**Why:** lesson 11 reads rows back from a file after a restart, so the 293 bytes must turn back into exactly the row that was written. A database that can write rows but not read them back is useless.

**Done looks like:** two tests send a row through both functions and get the same three fields back, then `100% tests passed out of 30`. With the real values:

```
RoundTripKeepsAllFields: an ordinary row
row  {1, "alice", "alice@example.com"}
  ──serialize_row──▶
offset:  0  1  2  3    4    5 … 9       10 … 36    37     38 … 54             55 … 292
       [ 1  0  0  0 ][ 5 ][ a l i c e    0 …  0 ][ 17 ][ a l i c e @ … c o m   0 …  0 ]
  ──deserialize_row──▶
back {1, "alice", "alice@example.com"}       checks: id 1 · username "alice" · email "alice@example.com"

RoundTripAtMaxLengths: every box full, every number at its largest
row  {4294967295, 32 × 'x', 255 × 'y'}
  ──serialize_row──▶
offset:    0    1    2    3      4     5 … 36      37     38 … 292
       [ 255  255  255  255 ][ 32 ][ x … x    ][ 255 ][ y … y      ]
  ──deserialize_row──▶
back {4294967295, 32 × 'x', 255 × 'y'}        checks: the same three values
```

*Why the second row:* it's the other extreme. The id fills all four boxes (the largest `std::uint32_t`), both text boxes are full to the last box, and the email's length byte holds 255, the largest number one box can hold. A mistake at the edge of a box shows only here.

**Try this first:** predict what this prints, then run it the same way as the toy in Step 2.
```cpp
#include <array>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <string>

int main() {
    // 1. a byte back into a number
    const std::byte stored{200};
    const auto count = std::to_integer<std::size_t>(stored);
    std::cout << count << '\n';

    // 2. make room in a string, then copy letters into it
    const std::array<char, 6> letters{'p', 'l', 'a', 'n', 'e', 't'};
    std::string word;
    std::cout << word.size() << '\n';
    word.resize(4);
    std::cout << word.size() << '\n';
    std::memcpy(word.data(), letters.data(), word.size());
    std::cout << word << '\n';
}
```
<details><summary>Answer</summary>

```
200
0
4
plan
```
The byte 200 becomes the number 200. A new string has 0 characters, `resize(4)` makes it 4 long, and `std::memcpy` fills those 4 with `p l a n`. The `e` and `t` are never copied, like the zeros after a name in its box.
</details>

Then change `resize(4)` to `resize(6)` and predict again. Delete the toy when done.

### Know: filling a string from bytes
```
std::string word;     word: [ count: 0 ]   letters: (none)
word.resize(4);       word: [ count: 4 ]   letters: [\0][\0][\0][\0]
std::memcpy(…, 4);    word: [ count: 4 ]   letters: [ p][ l][ a][ n]   ← the first 4 of "planet"
```

| Piece | In the toy | Means |
|---|---|---|
| `std::to_integer<std::size_t>(b)` | 200 | the byte `b` as a number of type `std::size_t`, the type `.resize` and `count` take (the `std::byte` box in Step 1) |
| `text.resize(n)` | `word.resize(4)` | makes the string exactly `n` characters long; new characters are `\0` (more: [cppreference: std::string::resize](https://en.cppreference.com/w/cpp/string/basic_string/resize)) |
| `text.data()` on a non-`const` string | `word.data()` | the address of its letters, which `std::memcpy` may write to (more: [cppreference: std::string::data](https://en.cppreference.com/w/cpp/string/basic_string/data)) |

- ⚠️ `.resize` comes **before** the copy. A new string has `.size()` 0, so copying into it writes past its letters: a buffer overflow.

### Your task

**The function `deserialize_row`:** `serialize_row` in a mirror. Same offsets, with "to" and "from" swapped.

| | What it is | Who provides it | What `deserialize_row` does with it |
|---|---|---|---|
| parameter: the source, `std::span<const std::byte>` by value, 293 bytes | bytes that `serialize_row` wrote | the caller (today: the test; lesson 09: a slot in a page) | only **reads** |
| returns: a new `Row` | the rebuilt row | | the caller keeps or uses it |

How the source and the new row meet:
```
source, offset 0            ──copy 4 bytes──▶  row.id
source, offset 4            ──to_integer────▶  n = how many username letters
source, from offset 5       ──copy n bytes──▶  row.username (resized to n first)
source, offset 37           ──to_integer────▶  m = how many email letters
source, from offset 38      ──copy m bytes──▶  row.email (resized to m first)
(the zeros after each text are never read)
```

**Fixed:**
- Declared in `row_serialization.hpp` under `serialize_row`, marked `[[nodiscard]]` (rule 5: a caller that drops the row gets a build error; more: [cppreference: `[[nodiscard]]`](https://en.cppreference.com/w/cpp/language/attributes/nodiscard)). Defined in `src/row_serialization.cpp`, using the same five offset constants.
- **Known simplification:** it trusts the length bytes (damaged files come in lesson 11).
- The two tests (rule 15). Their job is a behavior that must hold at whatever the limits are (a full box survives the trip), so the full boxes use the named limits and keep testing the limits if they change. (Lesson 07's validation tests type `32` and `33` because their job is different: they state the limit itself.) The checks compare the row that comes back with the row that went in, because a round trip promises exactly that: out equals in.

| Test (suite `RowSerialization`) | Row that goes in |
|---|---|
| `RoundTripKeepsAllFields` | id `1`, username `"alice"`, email `"alice@example.com"` |
| `RoundTripAtMaxLengths` | id `minidb::max_id` (4294967295), username `std::string(minidb::max_username_length, 'x')` (32 × `x`), email `std::string(minidb::max_email_length, 'y')` (255 × `y`) |

Both tests check the same three things: `back.id == row.id`, `back.username == row.username`, `back.email == row.email`.

**Left to you:** names of local variables. Everything else has one way, given below.

**3a. The two round-trip tests**

*Why:* the tests say what "nothing gets lost" means before the function exists, like the answer key in 2a.

*You end with:* both tests in `tests/row_serialization_test.cpp`, under `GoldenBytes`, each made of these four parts:
```
1. row   = the row from the table, a const minidb::Row
2. bytes = a std::vector<std::byte> of minidb::row_size boxes, filled by serialize_row(row, …)
3. back  = the row deserialize_row rebuilds from bytes, a const minidb::Row
4. three checks: back.id, back.username, back.email, each against the same field of row
```

1. **Make the row and the bytes.** *Tool:* the row is built like the one in `GoldenBytes`. A full username box is `std::string(minidb::max_username_length, 'x')`: a count and a value, the same shape as the vector `line(8, '.')` in Step 2's toy (more: [cppreference: std::string constructors](https://en.cppreference.com/w/cpp/string/basic_string/basic_string)). The vector needs only a count: these tests check the fields, not the unused boxes. The largest id is `minidb::max_id`, the limit you defined in lesson 04 (`row.hpp`). Don't spell out `std::numeric_limits<std::uint32_t>::max()` again: the limit lives in one place. *Trap:* typing `32`, `255` or `4294967295` here works today, but if a limit changes the test quietly stops testing the limit, or overflows the box if the limit shrinks (more: [C++ Core Guidelines ES.45: avoid magic constants](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#Res-magic)).
2. **Send it through both functions.** Call `minidb::serialize_row` with `row` and `bytes`, then keep what `minidb::deserialize_row(bytes)` returns as `back`. *Tool:* a vector turns into a span by itself (Step 2), a read-only span too. *Trap:* calling `deserialize_row` without keeping its result stops the build with `ignoring return value of function declared with 'nodiscard' attribute`.
3. **Check the three fields.** One `EXPECT_EQ` per field, because `Row` has no `==` yet (more: [GoogleTest: EXPECT_EQ](https://google.github.io/googletest/reference/assertions.html#EXPECT_EQ)). Compare each field of `back` with the same field of `row`, so the values live in one place. *Why this differs from 2a:* there, the expected bytes were the *output format*, worked out by hand so they can't share a mistake with the code. Here, the expected values are your own *input*, which nothing computes.

✅ The build stops with `no member named 'deserialize_row' in namespace 'minidb'`. *Expected:* the function comes in 3b.

<details><summary>3a, hint</summary>Start each test with the first lines of <code>GoldenBytes</code>: the row and the vector. Then one line per function call and one line per check.</details>

**3b. `deserialize_row`: the id and the username**

*Why:* the id comes first in the format, and the username shows the pattern (length byte, then letters) that the email repeats.

*You end with:* both tests build and run. The id and username checks pass; only each test's email check fails, because the email is still empty:
```
Expected equality of these values:
  back.email
    Which is: ""
  "alice@example.com"
```

1. **Create the function** as listed under *Fixed*. It starts with a `Row` initialized with `{}` (rule 4: id 0, both texts empty) and returns that row at the end. *Trap:* without the `return`, the build stops with `non-void function does not return a value`.
2. **Copy the id back.** *Tool:* `std::memcpy` (Step 2), mirrored: `to` is the address of the row's id, `from` is the source at `id_offset`, `count` is the id's size. `.subspan(…).data()` works on a `std::span<const std::byte>` the same way. *Trap:* `to` and `from` the wrong way round stops the build with `cannot initialize a parameter of type 'void *' with an rvalue of type 'pointer' (aka 'const std::byte *')`: the source is read-only.
3. **Read the username.** *Tool:* the toy, in its order: the length with `std::to_integer<std::size_t>` on the element at `username_length_offset`, then `.resize` the username to that length, then `std::memcpy` that many bytes from `username_offset` into its `.data()`. *Trap:* copying before `.resize`. In `build`, the check prints `back.username` `Which is: ""`; in `build-asan`, the max-length test stops with `AddressSanitizer: stack-buffer-overflow` (more: [Clang: AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html)).

✅ zero warnings · 30 tests; only the two round-trip tests fail, each only on its email check (shown above).

<details><summary>3b, hint 1</summary>Every <code>to</code> and <code>from</code> of Step 2 swaps places. The offsets stay the same.</details>
<details><summary>3b, hint 2</summary>The username: take element <code>username_length_offset</code> of the source and turn it into a number with <code>std::to_integer</code>. Resize the username to that number. Then one <code>std::memcpy</code>: to = the username's <code>.data()</code>, from = the source from <code>username_offset</code>, count = that number.</details>

**3c. `deserialize_row`: the email**

*Why:* the email is the last field; with it, the rebuilt row is complete.

*You end with:* both round-trip tests pass, in both build folders.

1. **Read the email:** job 3 of 3b again, with `email_length_offset` and `email_offset`. *Trap:* reusing the username's offsets gives back the wrong text: the email check prints `Which is: "alice"`.

✅ `ctest --test-dir build --output-on-failure` → `100% tests passed out of 30`, and the same in `build-asan`

<details><summary>3c, hint</summary>The same three pieces as the username (length, resize, copy), with the email's two offsets and the row's <code>email</code>.</details>

---

## Clean up

**Why:** lesson 09 builds on these two functions, so anything left over from building them goes now, while no new behavior is changing.

**Done looks like:** the same 30 tests pass in both build folders, every check under *Done when* holds, and `row_serialization.cpp` reads as two short functions: only code, and comments that say *why*.

No new behavior. Check every file against the [clean-code rules](clean-code.md) 1–17. New in this lesson:

| Rule | Do exactly this |
|---|---|
| 17: bytes | raw bytes are `std::byte`, byte buffers are passed as `std::span`, bytes are copied with `std::memcpy`. No `reinterpret_cast` |
| 16: tools | zero warnings with the nine flags (`-Wconversion` flags a length written into a byte without `static_cast`), formatter clean, tests green in `build-asan` |

1. **Remove leftovers.** Delete commented-out code and comments that only repeat the next line, like `// copy id` above a copy of the id. *Why:* the code already says *what*; a comment earns its place by saying *why* (Core Guidelines [NL.1](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#nl1-dont-say-in-comments-what-can-be-clearly-stated-in-code)). *Trap:* nothing fails either way, so only reading the file finds them.
2. **Same parameter names in the header and the source.** `serialize_row`'s buffer is `destination` and `deserialize_row`'s is `source`, in both `row_serialization.hpp` and `row_serialization.cpp`. *Why:* callers read the header. *Trap:* the compiler ignores names in a declaration, so a mismatch builds without a warning (more: [clang-tidy: inconsistent-declaration-parameter-name](https://clang.llvm.org/extra/clang-tidy/checks/readability/inconsistent-declaration-parameter-name.html)).
3. **Let the tools judge** (rule 16): run the *Done when* checks below. *Trap:* includes out of order (for example `<cstring>` before `<cstddef>`) make `clang-format --dry-run --Werror` print `code should be clang-formatted [-Wclang-format-violations]`. Run `clang-format -i` on the file, never fix it by hand.

✅ Same output as before · `ctest` green in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` → `100% tests passed out of 30`
- [ ] the same in `build-asan/`
- [ ] the throwaway test is gone: `grep -rn 'sizeof(minidb::Row)' tests` prints nothing
- [ ] 293 is never typed: `grep -rnw 293 include src` prints nothing
- [ ] `grep -rn reinterpret_cast include src apps tests` prints nothing
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] [clean-code rules](clean-code.md) 1–17 hold

## Check yourself
<details><summary>1. Fill in the bytes of the row <code>3, bob, b@c.de</code> at offsets 0–3, 4, 5–7, 37.</summary>
0–3: <code>3 0 0 0</code> · 4: <code>3</code> · 5–7: <code>b o b</code> · 37: <code>6</code>
</details>

<details><summary>2. <code>bob</code> and <code>robert</code>: do their rows differ in size, or in where the email starts?</summary>
No. Both use the full 32-byte box, so the email starts at 38 either way. Only the length byte and the characters differ.
</details>

<details><summary>3. In <code>std::memcpy(to, from, count)</code>, what do you pass to write 4 bytes at offset 10 of a span <code>buf</code>, copied from a variable <code>n</code>?</summary>
<code>to</code> = <code>buf.subspan(10).data()</code>, <code>from</code> = <code>&n</code>, <code>count</code> = <code>sizeof(n)</code>.
</details>

<details><summary>4. <code>GoldenBytes</code> fills the buffer with 255 first. What bug would it miss without that?</summary>
Forgetting to zero the unused bytes: a new vector is already all zeros, so the test would pass anyway.
</details>

<details><summary>5. The row <code>7, "", z@y.x</code> has an empty username. What is in box 4, and what username does <code>deserialize_row</code> give back?</summary>
Box 4 holds <code>0</code>. The username is resized to 0 and 0 bytes are copied, so it comes back as <code>""</code>: the round trip holds at the smallest length too.
</details>

## Q&A
Questions asked while building this lesson.

<details><summary>In general, what happens when data is longer than the space reserved for it?</summary>
One of four things. <b>Rejected</b>: the program checks first and reports an error (this project). <b>Truncated</b>: only what fits is kept, and the rest is silently lost. <b>Overflow</b>: no check, and the extra bytes overwrite whatever comes next. The result can be wrong data, a crash, or a security hole, since an attacker can choose the extra bytes. <b>Grow</b>: store the length plus exactly the bytes needed, and make room when needed (<code>std::string</code> does this). Languages that check every array access turn an overflow into an error. C and C++ don't check by default.
</details>

<details><summary>Why is the email box so much bigger than the username box?</summary>
Email addresses can be up to 254 characters by the standards, and 255 is the largest box whose length still fits in one byte. Usernames have no standard limit, and 32 is a common choice. The cost: every row reserves all 255 bytes. Real databases store only the real characters plus the length.
</details>

## Compare with the reference code
```sh
git diff lesson-07-tests..lesson-08-row-serialization
```

## Go deeper (optional)
- [SQLite record format](https://www.sqlite.org/fileformat2.html#record_format): how a real database lays out a row, with variable sizes
