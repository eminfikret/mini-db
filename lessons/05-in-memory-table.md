# 05. In-memory table

## What you'll build
Inserted rows are kept, and `select` shows them:
```
db > insert 1 alice alice@example.com
Executed.
db > insert 2 bob bob@example.com
Executed.
db > select
(1, alice, alice@example.com)
(2, bob, bob@example.com)
Executed.
db > .exit
```
**New in this lesson:** `std::vector` · references (`&`, `const &`) · range-based `for`

| Word | Means |
|---|---|
| **table** | a collection of rows that share one schema |
| **append-only** | new rows always go at the end, and nothing gets removed (yet) |
| **full scan** | looking at every row, one after another. Here, `select` is a full scan |

The table lives in memory, so everything is gone when the program ends. Saving to a file comes in lesson 11.

## Where this fits
```
REPL           read what you type, handle .meta-commands   ← 01–02 ✅
Parser         text → statement + checked row               ← 03–04 ✅
Executor       insert into / scan the table                 ← you are here
Table          rows in memory                               ← you are here
B-tree         find rows fast                               ← 16+
Pager          read/write the file                          ← 11–14
```

## How the pieces connect (end of this lesson)
```
main ── owns ONE table for the whole session
  │
  ├─ PREPARE (lesson 04): text → statement
  │
  └─ EXECUTE: gets the statement AND the table
        insert → adds the row to the end of the table
        select → prints every row, in insert order
```

---

## Step 1: A table that grows

### Know
**`std::vector`** (`#include <vector>`) is a list that grows as you add to it:
```cpp
std::vector<int> scores;      // empty list of ints
scores.push_back(7);          // add 7 at the end
scores.push_back(9);          // now: 7, 9
scores.size();                // 2
scores[0];                    // 7 (counting starts at 0)
```
| Name | Means |
|---|---|
| `vector` | named after the math term for an ordered list of numbers. It keeps its elements side by side in one block of memory |
| `push_back` | "push onto the back": add at the end |
| `std::vector<int>` | the `<…>` says what the vector holds: here, `int`s |

⚠️ **Braces vs parentheses:** `std::vector<int> a{3, 0};` holds the two elements **3 and 0**, while `std::vector<int> b(3, 0);` holds **three zeros**. Braces list the elements. `{}` alone gives an empty vector.

*Why a vector:* you don't know in advance how many rows will be inserted, and it's the standard default container (Core Guidelines **SL.con.2**: *Prefer using STL `vector` by default unless you have a reason to use a different container*).

### Do
**Fixed:** a `struct` named `Table` with exactly **one member**, `rows`: a `std::vector` of `Row`. *Why fixed:* lessons 06 and 07 refer to these names. `main` creates **one** `Table` before the loop, so it lasts the whole session.

**Left to you:** the table variable's name in `main`, and how you initialize it (`{}` is the usual choice, rule 4).

✅ Builds with zero warnings, and the program behaves exactly as at the end of lesson 04

---

## Step 2: Insert into the table

**Try this first:** pass the table to execute the way you've passed everything so far (`Table table` as the parameter), add the row inside execute, then run `insert …` followed by `select`. Nothing is there. Why?

### Know
**Memory and addresses.** Every variable lives at a spot in memory. Each spot has a number, its **address**, like a house number.

**Copy vs reference.** A normal parameter gets a **copy** in a new spot. A **reference** (`&` after the type, read as "reference to") is another name for the **same spot**. It *refers* to the caller's variable:
```cpp
void add_by_copy(std::vector<int> scores)       { scores.push_back(10); }
void add_by_reference(std::vector<int>& scores) { scores.push_back(10); }

std::vector<int> mine{7};
add_by_copy(mine);        // mine is still: 7
add_by_reference(mine);   // mine is now:   7, 10
```
```
add_by_copy:       address 1000 │ 7 │ ← mine      address 2000 │ 7, 10 │ ← scores (copy, thrown away)
add_by_reference:  address 1000 │ 7, 10 │ ← mine and scores (same spot, two names)
```
| Parameter | Function gets | Use when |
|---|---|---|
| `T x` | a **copy** | small values (`int`, an `enum`) |
| `T& x` | the caller's spot | the function must **change** the caller's value |
| `const T& x` | the caller's spot, **read-only** | big values the function only **reads**. *Why:* no copy is made |

These are Core Guidelines **F.16** (*For "in" parameters, pass cheaply-copied types by value and others by reference to `const`*) and **F.17** (*For "in-out" parameters, pass by reference to non-`const`*). "In" means the function only reads it; "in-out" means it changes it.

### Do
Execute is split into three functions, one job each:

| Function | Gets | Does |
|---|---|---|
| `execute_statement` | the statement (`const&`) and the table (`&`, because an insert changes it) | a `switch` on the statement type, which calls one of the two below |
| `execute_insert` | the row (`const&`) and the table (`&`) | adds the row at the end of `rows`. Prints nothing |
| `execute_select` | the table (`const&`, because it only reads) | prints every row (Step 3) |

*Why these names and parameter kinds are fixed:* the parameter kinds are this lesson's topic, and lessons 06–07 refer to the function names.

**What changes in `main`:** it passes its table to `execute_statement`. It still prints `Executed.` after a successful execute. Nothing else in `main` changes.

**Until Step 3:** `execute_select` keeps printing the old placeholder, `This is where we would do a select.`

**Left to you:** the parameter names, and the order of the `case`s in the `switch`.

<details><summary>Hint</summary>For each parameter, ask two questions: does the function change it, and is it bigger than a number? The table in Know gives the kind.</details>

✅ Builds with zero warnings · `insert 1 alice alice@example.com` now prints only `Executed.` (the "This is where we would insert…" line is gone) · every lesson 04 error message is unchanged

---

## Step 3: Select = full scan

### Know
A **range-based `for`** runs once for every element of a list:
```cpp
std::vector<std::string> names{"ann", "ben"};

for (const std::string& name : names) {
    std::cout << name << '\n';      // prints ann, then ben
}
```
`const std::string&`: each element is **read** in place, with no copy and no changes. *Range-based* means it runs over the whole range of elements, start to end, so you can't get an index wrong. Core Guidelines **ES.71**: *Prefer a range-`for`-statement to a `for`-statement when there is a choice*.

### Do
**Fixed:** `execute_select` prints every row, oldest first, one per line, exactly as `(<id>, <username>, <email>)`, which replaces the placeholder. `main` then prints `Executed.` as usual. *Why fixed:* lesson 07's tests compare this output character by character.

**Left to you:** the loop variable's name.

<details><summary>Hint</summary>The loop variable is one row. Which parameter kind from Step 2 fits "only reads"?</details>

✅ The transcript at the top gives exactly that output · `select` on an empty table prints only `Executed.`

---

## Clean up
No new behavior. Check the code against the [clean-code rules](clean-code.md) 1–12. Two rules are new:

| Rule | Do exactly this |
|---|---|
| 11: read-only values as `const&` | these parameters become `const&`: the line in `do_meta_command`, the line in `prepare_statement`. (`execute_statement`, `execute_insert` and `execute_select` already got the right kinds in Step 2.) |
| 12: one job per function | `prepare_statement` keeps checks 1–3 from lesson 04 (read the first word, handle `select`, reject anything else). For `insert`, it calls a new function `prepare_insert`, which gets the string stream by `&` and returns the result. Checks 4–9 move into `prepare_insert` unchanged. *Why `&` and not `const&`:* reading from a stream moves its reading position, so it changes the stream |

*Why `prepare_insert` and its parameter kind are fixed:* lesson 06 puts it in a specific file.

**Left to you:** the parameter names, and whether `prepare_statement` handles `select` before or after it hands `insert` to `prepare_insert`.

✅ Same output as before the clean-up · the 1000-insert test still prints `1000`

---

## Done when
- [ ] clean build, zero warnings
- [ ] the transcript at the top gives exactly that output
- [ ] `select` on an empty table prints only `Executed.`
- [ ] every lesson 04 check still gives the same output (`insert -1 a b c`, `select x`, the 33/256-character limits, an empty line)
- [ ] 1000 inserts give 1000 rows:
  ```sh
  { for i in $(seq 1 1000); do echo "insert $i user$i user$i@x.com"; done; echo select; } | ./build/mini-db | grep -c '@x.com)'
  ```
  prints `1000` (`seq 1 1000` counts from 1 to 1000; `grep -c` counts matching lines)
- [ ] the clean-up is done: rules 1–12 hold (no function copies a value it only reads; insert parsing lives in `prepare_insert`)

## Check yourself
Answer before opening.

<details><summary>1. Execute takes the table as <code>Table table</code>. Insert "works", but select shows nothing. Why?</summary>
Execute changed a <b>copy</b> of the table. The copy was thrown away when the function ended, and main's table never changed.
</details>

<details><summary>2. Why does select take the table as <code>const</code> reference, not plain reference?</summary>
Select only reads. <code>const</code> makes the compiler stop any accidental change, and the reference avoids copying every row.
</details>

<details><summary>3. (From lesson 04) Why does every column have a maximum size?</summary>
So every row fits the same fixed-size slot of bytes when rows are stored (lesson 08).
</details>

## Pitfalls
Mistakes made while building this lesson.

| Symptom | Cause | Fix |
|---|---|---|
| `select` looks right, but the output doesn't match exactly | an extra space was printed after `)`: invisible in the terminal, but tests compare every character | print exactly the fixed format; check with `sed -n l`, which marks each line end with `$` |
| after the clean-up, every insert says "Unrecognized keyword" | the insert branch called `prepare_insert` but didn't `return` its result, so the code below ran and overwrote the outcome | every branch ends with a `return` (guard clauses, rule 6) |
| `prepare_insert` takes the result by `&` **and** returns it | two ways out for one value, so a reader can't tell where it comes from | the helper owns its result: it gets only the stream by `&` and returns a new result |
| `constexpr std::string` compiles, then breaks when the text gets longer | short text fits inside the string object; longer text needs heap memory, which `constexpr` can't keep | use `const` for now; a later lesson introduces the type made for constant text |
| the clean-up "improved" the prompt to `mini-db> ` | a clean-up changed behavior | a clean-up never changes output; tests compare the prompt too |

## Q&A
Questions asked while building this lesson.

_Added as they come up._

## Compare with the reference code
```sh
git diff lesson-04-rows..lesson-05-table
```

## DSA corner (optional)
**DSA** = *data structures and algorithms*. You don't need this section to finish the lesson. *Why it matters here:* a database is fast or slow depending on how many rows it has to look at.

**Big-O** describes how the work grows as the data grows (**n** = number of rows):
| Notation | Means | Example |
|---|---|---|
| O(1) | the same work, whatever n is | reading `scores[0]` |
| O(n) | work grows in step with n | a full scan |

**Dynamic array:** what `std::vector` is inside. One block of memory, with elements side by side:
```
size 3, capacity 4:  │ 7 │ 9 │ 4 │   │          a free spot is left
push_back(5):        │ 7 │ 9 │ 4 │ 5 │          free spot → just write it
push_back(8):        full → get a bigger block, copy everything, free the old block
                     │ 7 │ 9 │ 4 │ 5 │ 8 │   │   │   │
```
| Word | Means |
|---|---|
| size | how many elements are in use |
| capacity | how many fit before the vector has to grow |
| amortized O(1) | most `push_back`s are O(1). The rare grow is O(n), but capacity multiplies each time (often ×2), so grows get rarer and the **average** stays O(1) |

| Operation on a vector | Cost |
|---|---|
| read element `i` | O(1) |
| `push_back` | amortized O(1) |
| find a row by id (**linear search**, which is what a full scan does) | O(n) |
| insert at the front | O(n): every element moves one spot |

**Try it:** push ten numbers into a vector one at a time and print `size()` and `capacity()` after each. When does the capacity jump?

<details><summary>Check: the table has 1,000,000 rows. About how many does <code>select</code> look at to find id 500,000?</summary>
Up to all 1,000,000, because a full scan is O(n). In lesson 17, keys are kept sorted and found by <b>binary search</b>: about 20 checks, because halving 1,000,000 twenty times gets you to 1 (that's O(log n)).
</details>

- [Open Data Structures (C++ edition), ch. 2: array-based lists](https://opendatastructures.org/ods-cpp/2_Array_Based_Lists.html): how a growable array works and why `push_back` is amortized O(1)
- [VisuAlgo: array](https://visualgo.net/en/array): animations of insert and search
- [Big-O cheat sheet](https://www.bigocheatsheet.com/): the costs of common data structures in one table

## Go deeper (optional)
- [cppreference: `std::vector`](https://en.cppreference.com/w/cpp/container/vector)
- [cppreference: references](https://en.cppreference.com/w/cpp/language/reference)
- [cppreference: range-based `for`](https://en.cppreference.com/w/cpp/language/range-for)

---
**Version 1 (2026-11-29).** It's frozen once you start: from then on only blocking mistakes get fixed, and any change is listed here.
