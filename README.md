# Virtual Memory Simulator

A C++ simulation of virtual memory built on hierarchical page tables. It translates virtual addresses to physical ones, handles page faults, and swaps pages out when RAM is full.

The page tables themselves live in the simulated RAM, so tables and data pages compete for the same frames.

## How it works

A virtual address is split into a page number and an offset within the page. The page number is split again into one index per table level:

```
| index 0 | index 1 | index 2 | index 3 | offset |
```

Translation starts at the root table, which is always in frame 0, and follows one index per level. An entry of `0` means the next table or page is not in RAM, which is a page fault.

On a page fault, a depth-first traversal of the table tree picks a frame, in this order:

1. **An empty table.** A table whose entries are all `0` is detached from its parent and reused. The table currently being used for the translation is never chosen.
2. **An unused frame.** If the highest frame index in use is below the last frame, the next frame is taken.
3. **An evicted page.** Otherwise, the page with the largest cyclic distance from the requested page is swapped out:

   ```
   min(|requested - p|, NUM_PAGES - |requested - p|)
   ```

The chosen frame is cleared before use. If it will hold a page that was swapped out before, the page is then restored from the swap file.

## API

Declared in `src/VirtualMemory.h`:

| Function | Description |
|---|---|
| `void VMinitialize()` | Clears the root table. Call it once, before any other function. |
| `int VMread(uint64_t virtualAddress, word_t* value)` | Reads a word into `*value`. |
| `int VMwrite(uint64_t virtualAddress, word_t value)` | Writes a word. |

`VMread` and `VMwrite` return `1` on success and `0` if the address is out of range. `VMread` also returns `0` if `value` is null.

```cpp
#include "VirtualMemory.h"

VMinitialize();
VMwrite(1234, 42);

word_t value;
VMread(1234, &value);  // value == 42
```

Addresses that have never been written read as `0`.

## Build and test

Requires CMake 3.14 or later and a C++14 compiler.

```sh
cmake -S . -B build
cmake --build build
cd build
ctest --output-on-failure
```

With Visual Studio, use `ctest -C Debug --output-on-failure` for the last step.

There are three tests:

- **SimpleTest** writes to twice as many pages as there are frames in RAM, then reads every value back.
- **EdgeCaseTest** checks invalid arguments, the first and last addresses, and that new pages read as zero.
- **StressTest** performs 20,000 random reads and writes and compares the results with a plain map.

## Configuration

The memory layout is set at compile time in `src/MemoryConstants.h`:

| Constant | Default | Meaning |
|---|---|---|
| `OFFSET_WIDTH` | 4 | Offset bits, giving 16-word pages |
| `PHYSICAL_ADDRESS_WIDTH` | 10 | Physical address bits, giving 1,024 words of RAM in 64 frames |
| `VIRTUAL_ADDRESS_WIDTH` | 20 | Virtual address bits, giving 65,536 pages |

The number of table levels follows from these values, and is 4 by default. Two rules are checked at compile time:

- `VIRTUAL_ADDRESS_WIDTH` must be larger than `OFFSET_WIDTH`.
- RAM needs at least `TABLES_DEPTH + 1` frames, enough for one full path from the root table to a page.

The tests assume a virtual address space of at least 640 pages, so they may fail with a much smaller one.

## Project structure

```
src/
  MemoryConstants.h      Memory layout
  PhysicalMemory.h/.cpp  Simulated RAM and swap file
  VirtualMemory.h/.cpp   Address translation and page replacement
tests/
  SimpleTest.cpp         Write and read-back test
  EdgeCaseTest.cpp       Argument, boundary and zeroed page checks
  StressTest.cpp         Random reads and writes
```
