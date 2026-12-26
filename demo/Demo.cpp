#include "VirtualMemory.h"

#include <cstdio>

static void write(uint64_t address, word_t value) {
    printf("write %d to address %llu\n", value, (unsigned long long) address);
    VMwrite(address, value);
}

static void read(uint64_t address) {
    word_t value = 0;
    printf("read address %llu\n", (unsigned long long) address);
    VMread(address, &value);
    printf("  value: %d\n", value);
}

int main() {
    VMinitialize();
    VMsetTrace(true);

    printf("--- First access: every table on the path is missing\n");
    write(3, 42);

    printf("\n--- Same page again: no page fault\n");
    read(3);

    printf("\n--- Next page: the tables already exist\n");
    write(3 + PAGE_SIZE, 43);

    printf("\n--- Fill RAM with %d more pages (trace off)\n", (int) NUM_FRAMES);
    VMsetTrace(false);
    for (int page = 2; page < NUM_FRAMES + 2; page++) {
        VMwrite(page * PAGE_SIZE, page);
    }
    VMsetTrace(true);

    printf("\n--- RAM is full: a new page needs an eviction\n");
    write((NUM_FRAMES + 2) * PAGE_SIZE, 44);

    printf("\n--- Back to the first page: its value survived\n");
    read(3);

    return 0;
}
