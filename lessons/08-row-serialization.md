# 08. Row serialization

> Lesson v1 (draft, 2026-12-02): written ahead. Re-checked against the real code at the previous lesson's tag before you start it.

## What you'll build
Two functions that turn a `Row` into exactly **293 bytes** and back. The program behaves as before, because nothing calls them yet (lesson 09 does). The tests show the result:
```
$ ctest --test-dir build --output-on-failure
...
100% tests passed, 0 tests failed out of 30
```
Every row becomes the same 293-byte block, laid out like this:
```
byte  0    4  5                              37 38                                   292
      │ id │L│ username, then zeros (32)      │L│ email, then zeros (255)               │
      └4 B─┘ └ L = the length of the text that follows (1 byte)
```
**New in this lesson:** `std::byte` · `std::span` · `std::memcpy` (with `sizeof` and the `&` that gives an address)

| Word | Means |
|---|---|
| **serialize** | turn a value into a flat sequence of bytes that can be stored or sent (*serial* = one after another) |
| **deserialize** | the reverse: rebuild the value from its bytes |
| **round trip** | serialize, then deserialize. The result must equal what you started with |
| **on-disk format** | the exact byte layout a database stores. It's fixed once, because files written today must be readable tomorrow |

The Clean up applies one new rule (17: raw bytes are `std::byte`, passed as `std::span`, copied with `std::memcpy`).

## Where this fits
```
REPL, Parser, Executor   text → statement → run it       ← 01–05 ✅
Table                    rows in memory                  ← 05 ✅ (pages: 09)
Row format               Row ⇄ 293 bytes                 ← you are here
Pager, file              pages of bytes on disk          ← 11–14
```

## How the pieces connect (end of this lesson)
```
row.hpp                  Row + the three limits (lesson 04)
row_serialization.hpp ──includes──▶ row.hpp
   row_size              how many bytes one row takes (293), computed from its parts
   serialize_row         Row ──▶ writes 293 bytes into a block it's given
   deserialize_row       293 bytes ──▶ a new Row

tests/row_serialization_test.cpp ── checks the exact bytes and the round trip
(table.cpp doesn't use any of it yet. Lesson 09 does.)
```

---

## Step 1: An object is not its bytes

**Try this first:** add a throwaway test to `tests/row_serialization_test.cpp` (a new file, added to `minidb_tests`) that expects `sizeof(minidb::Row)` to equal `0`. Run it. The failure message says what it really is: `Which is: 56` (with GCC on Linux, `72`). A row can hold a 255-character email, yet the whole `Row` is 56 bytes. Delete the throwaway test.

### Know
**`sizeof`** (*size of*) gives how many bytes a type or variable takes, as a `std::size_t`, known while compiling: `sizeof(std::uint32_t)` is `4`.

**Why a `Row` can't be stored as it is in memory:**
- A `std::string` holds only the **address** of its characters (somewhere else in memory) and their count. Those characters aren't inside the `Row`. Stored to disk, the address would point to nothing next time the program runs.
- The compiler may add **padding**: unused bytes between members so that each member starts at a convenient address. In `Row`, 4 such bytes follow the id. Their contents are leftovers.
- The size of `std::string` differs between standard libraries, so the same `Row` has a different size on Linux.

So a database defines its own **format**: which byte means what, the same on every run.

**`std::byte`** (`#include <cstddef>`) is the type for **one raw byte** that isn't a character or a number, just 8 bits (Core Guidelines **SL.str.5**: *Use `std::byte` to refer to byte values that do not necessarily represent characters*):
```cpp
std::byte flags{65};                       // a byte holding the bits of 65
std::byte letter{'a'};                     // a character is a small number: 'a' is 97
int value = std::to_integer<int>(flags);   // 65: turn a byte back into a number
std::byte half = static_cast<std::byte>(value / 2);
```
- You can't do arithmetic on a `std::byte`. *Why:* it isn't a number, so `flags + 1` is a compile error, not a silent mistake.
- `std::to_integer<T>` (*to integer*) reads a byte as a number of type `T`. `static_cast<std::byte>` goes the other way.

### Do
**The row format.** Fixed exactly. *Why:* a file format has no freedom, and every later lesson reads these bytes.

| Offset (byte number) | Size | Contents |
|---|---|---|
| 0 | 4 | `id`, a `std::uint32_t`, in the machine's byte order (Step 2) |
| 4 | 1 | the username's length, 0 to 32 |
| 5 | 32 | the username's characters, then zeros up to the end of the field |
| 37 | 1 | the email's length, 0 to 255 |
| 38 | 255 | the email's characters, then zeros up to the end of the field |
| **293** | | total |

*Why a length byte and not a zero at the end of the text:* the length tells deserialize how many characters to copy, with no searching, and 255, the longest email, still fits in one byte (a byte holds 0 to 255). *Why zeros after the text:* the same row always gives exactly the same bytes, so tests can compare them, and no leftover bytes from earlier data reach the disk later.

**Fixed:**
- A new header **`include/minidb/row_serialization.hpp`**, which includes `row.hpp`. For now it holds one constant, **`row_size`** (`constexpr`, `std::size_t`), computed from its parts: the size of the id's type, one length byte, `max_username_length`, one length byte, `max_email_length`. The number 293 is never typed. *Why:* rule 8, each limit once. A changed limit changes `row_size` by itself.
- A test, suite **`RowSerialization`**, name **`RowSizeIs293`**: `minidb::row_size` equals `293`, written literally (rule 15).

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 27`

---

## Step 2: Serialize a row

**Try this first:** in your scratch folder, build this toy with the sanitizer flags from lesson 07 and run it:
```cpp
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::vector<char> small(4);
    const std::string text = "too long for it";
    std::memcpy(small.data(), text.data(), text.size());   // copies 15 bytes into 4
    std::cout << small[0] << '\n';
}
```
Without the flags, it prints `t` and exits with `0`. With them, ASan stops with `heap-buffer-overflow`. `std::memcpy` copies exactly as many bytes as it's told and never checks whether they fit. (The `.data()` and `std::memcpy` in the toy are explained just below.)

### Know
**`std::span`** (`#include <span>`) is a **view** of elements that sit side by side in memory: where they start and how many there are, in one object. It owns nothing, and copying a span copies only that view, never the elements:
```cpp
int total(std::span<const int> scores) {    // works for any block of ints
    int sum = 0;
    for (int score : scores) { sum += score; }
    return sum;
}

std::vector<int> week{3, 5, 2, 7, 1, 4, 6};
total(week);                                // 28: the vector becomes a span by itself
total(std::span{week}.subspan(5, 2));       // 10: only elements 5 and 6
```
| Name | Means |
|---|---|
| `span` | the stretch of memory it covers, like a bridge's span |
| `std::span<const T>` | read-only view. `std::span<T>`: the function may change the elements |
| `.subspan(offset, count)` | a smaller view: `count` elements starting at `offset`. Leave out `count` to go to the end |
| `.size()`, `[i]`, `.data()` | how many elements, element `i`, where they start |

- Pass a span **by value**. *Why:* it's two small numbers, cheaper than a reference to it (F.16).
- *Why a span and not "a pointer plus a length":* the start and the count travel together, so they can't get out of step (Core Guidelines **I.13**: *Do not pass an array as a single pointer*; **F.24**: *Use a `span<T>` to designate a half-open sequence*).
- ⚠️ `[i]` and `.subspan` don't check the bounds. Going past the end is undefined behavior, which ASan catches in `build-asan`.

**`std::memcpy`** (*memory copy*, `#include <cstring>`) copies raw bytes: `std::memcpy(to, from, count)` copies `count` bytes from address `from` to address `to`.
- It works on **addresses** (lesson 05). `&x`, with the `&` **before** a variable, gives the address of `x`. (After a type, `&` still means a reference.) `.data()` gives the address where a container's or span's elements start. You only pass these addresses on. Pointers, the type that holds an address, come in lesson 15.
- Bytes go into and out of a buffer **only** this way. You'll see code that reads a buffer *as if* it were a struct with `reinterpret_cast`. That's undefined behavior: an object may be read only as its own type (Core Guidelines **ES.48**: *Avoid casts*).

**Byte order.** A 4-byte number has to be stored in some byte order. 258 = 1 × 256 + 2, so its bytes are 2 and 1 (plus two zeros):

| Byte order | 258 is stored as | Used by |
|---|---|---|
| **little-endian** | `2 1 0 0` (smallest part first) | every x86-64 and ARM64 machine, including Apple silicon Macs |
| **big-endian** | `0 0 1 2` (largest part first) | network protocols, some old processors |

`std::memcpy` of a number copies its bytes in the machine's own order, the **host order**.

### Do
**Fixed:**
- `row_serialization.hpp` declares **`serialize_row`**. It gets the row (`const&`) and then the destination: a `std::span` of (non-`const`) `std::byte`, by value, exactly `row_size` bytes long. It returns nothing. It first sets **every** destination byte to zero, then writes the fields of Step 1's table.
- A new source **`src/row_serialization.cpp`** defines it, and is added to `minidb_core`. The offsets (0, 4, 5, 37, 38) are named constants in an unnamed namespace there, each computed from the one before it. *Why there:* only this file needs them; everyone else needs only `row_size`.
- **Byte order: host order.** *Why:* `std::memcpy` gives it for free, and every machine this project runs on is little-endian. **Known simplification:** a file written here can't be read on a big-endian machine. Lesson 16 brings bit shifts, the tool for writing numbers in one fixed byte order.
- **Known simplification:** `serialize_row` trusts that the destination is `row_size` bytes and that the row passed prepare's checks (so each text fits its field). Lesson 18's `assert` checks such promises. Until then, ASan catches a broken one in the tests.
- A test, **`RowSerialization.GoldenBytes`**: a buffer of 293 bytes (a `std::vector<std::byte>`), all set to 255 first, so a zero in the result can only come from `serialize_row`. Serialize the row `258, ann, a@b.cd` into it. The buffer must then equal, in one comparison, an expected buffer of 293 zeros in which only these bytes are set:

| Offset | Byte | Why |
|---|---|---|
| 0, 1 | 2, 1 | id 258, smallest part first |
| 4 | 3 | the username's length |
| 5, 6, 7 | `'a'`, `'n'`, `'n'` | the username |
| 37 | 6 | the email's length |
| 38 to 43 | `'a'`, `'@'`, `'b'`, `'.'`, `'c'`, `'d'` | the email |

**Left to you:** the offset constants' names, how the bytes get zeroed (lesson 05's range-based `for` over a reference works), and how a length byte is written (a `static_cast<std::byte>`, or a `std::memcpy` of a one-byte number).

<details><summary>Hint 1</summary>Each field is "a smaller view of the destination, starting at this field's offset". Copy into the start of that view.</details>
<details><summary>Hint 2</summary>The text's characters come from the string's <code>.data()</code>, and the count is its <code>.size()</code>, not the field's size.</details>

✅ `ctest --test-dir build --output-on-failure` ends with `out of 28` and 100% passed. If `GoldenBytes` fails, GoogleTest prints the bytes in hexadecimal (base 16): `<61>` is 97, the letter `a`.

---

## Step 3: Deserialize, and the round trip

### Know
Filling a `std::string` with `std::memcpy`:
- `.resize(n)` makes the string exactly `n` characters long (new ones are zero), so there's room to copy into.
- `.data()` on a non-`const` string gives the address of its first character, a place `std::memcpy` can write to.

### Do
**Fixed:**
- `row_serialization.hpp` declares **`deserialize_row`**, marked `[[nodiscard]]` (rule 5). It gets the source, a `std::span` of `const std::byte` exactly `row_size` bytes long, by value, and **returns a new `Row`**. It reads each text's length from its length byte and copies exactly that many characters.
- **Known simplification:** it trusts the length bytes. Only `serialize_row` has written them so far. Bytes from a damaged file arrive with persistence (lesson 11), as an environment error (the error policy).
- Two tests:

| Test (suite `RowSerialization`) | Row | Expected after serialize, then deserialize |
|---|---|---|
| `RoundTripKeepsAllFields` | `1, alice, alice@example.com` | the same id, username and email |
| `RoundTripAtMaxLengths` | id `4294967295`, a 32-character username, a 255-character email | the same three values |

  Compare the three fields one by one. *Why:* `Row` has no `==` yet, so `EXPECT_EQ` on two whole rows doesn't compile.

**Left to you:** the order in which deserialize reads the fields.

<details><summary>Hint</summary>Deserialize is serialize in a mirror: the same offsets, with the "from" and "to" swapped. Start with a value-initialized <code>Row</code> (rule 4).</details>

✅ `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 30`

---

## Clean up
No new behavior. This lesson's tools apply to no earlier code: nothing before it handled raw bytes. Check every file against the [clean-code rules](clean-code.md) 1–17. Rule 17 is new:

| Rule | Do exactly this |
|---|---|
| 17: bytes | raw bytes are `std::byte`, functions get byte buffers as `std::span`, and bytes are copied with `std::memcpy`. No `reinterpret_cast` anywhere |
| 16: tools | zero warnings with the nine flags (`-Wconversion` reports a length written into a byte without `static_cast`), formatter clean, tests green in `build-asan` |

✅ Same output as before · `ctest` green in both folders

---

## Done when
- [ ] clean build from an empty `build/` folder, zero warnings
- [ ] `ctest --test-dir build --output-on-failure` ends with `100% tests passed, 0 tests failed out of 30`
- [ ] the same in `build-asan/`
- [ ] the throwaway test is gone: `grep -rn 'sizeof(minidb::Row)' tests` prints nothing
- [ ] 293 is computed, never typed: `grep -rnw 293 include src` prints nothing (`-w` = whole number only)
- [ ] `grep -rn reinterpret_cast include src apps tests` prints nothing
- [ ] `clang-format --dry-run --Werror include/minidb/*.hpp src/*.cpp apps/*.cpp tests/*.cpp` prints nothing
- [ ] the clean-up is done: [clean-code rules](clean-code.md) 1–17 hold

## Check yourself
Answer before opening.

<details><summary>1. Why can't you store a <code>Row</code> by copying its <code>sizeof(Row)</code> bytes?</summary>
Its strings hold only the address of their characters, which live elsewhere and mean nothing in a file. The struct also has padding with leftover bytes, and its size differs between standard libraries.
</details>

<details><summary>2. The username field is 32 bytes. Why does the row still need a length byte for it?</summary>
A username can be shorter than 32. Without the length, deserialize can't tell where the name ends and the zeros begin.
</details>

<details><summary>3. On a little-endian machine, what are the 4 bytes of id 513?</summary>
513 = 2 × 256 + 1, so: 1, 2, 0, 0.
</details>

<details><summary>4. (From lesson 07) <code>GoldenBytes</code> fills the buffer with 255 before serializing. What bug would it miss without that?</summary>
Forgetting to zero the unused bytes. A new buffer is already all zeros, so the test would pass anyway.
</details>

## Pitfalls
Mistakes made while building this lesson.

_Added as they come up._

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-07-tests..lesson-08-row-serialization
```

## Go deeper (optional)
- [cppreference: `std::byte`](https://en.cppreference.com/w/cpp/types/byte) · [`std::span`](https://en.cppreference.com/w/cpp/container/span) · [`std::memcpy`](https://en.cppreference.com/w/cpp/string/byte/memcpy)
- [cppreference: type aliasing](https://en.cppreference.com/w/cpp/language/reinterpret_cast#Type_aliasing): why reading bytes as another type is undefined behavior
- [SQLite file format, record format](https://www.sqlite.org/fileformat2.html#record_format): how a real database lays out a row (with variable sizes, unlike this one)
