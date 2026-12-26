#include "VirtualMemory.h"

#include <cstdio>

static int failures = 0;

static void check(bool condition, const char *description) {
    if (!condition) {
        printf("failed: %s\n", description);
        failures++;
    }
}

int main() {
    VMinitialize();
    word_t value = -1;

    // invalid arguments
    check(VMread(VIRTUAL_MEMORY_SIZE, &value) == 0, "read past the end is rejected");
    check(VMwrite(VIRTUAL_MEMORY_SIZE, 1) == 0, "write past the end is rejected");
    check(VMread(0, nullptr) == 0, "read into a null pointer is rejected");

    // first and last valid addresses
    check(VMwrite(0, 11) == 1, "write to the first address");
    check(VMwrite(VIRTUAL_MEMORY_SIZE - 1, 22) == 1, "write to the last address");
    check(VMread(0, &value) == 1 && value == 11, "read the first address");
    check(VMread(VIRTUAL_MEMORY_SIZE - 1, &value) == 1 && value == 22,
          "read the last address");

    // fill RAM, so that new pages reuse frames that held other data
    const int num_pages = 2 * NUM_FRAMES;
    for (int page = 0; page < num_pages; page++) {
        for (int i = 0; i < PAGE_SIZE; i++) {
            VMwrite(page * PAGE_SIZE + i, 1000 + page);
        }
    }
    bool all_zero = true;
    for (int page = num_pages; page < 2 * num_pages; page++) {
        for (int i = 0; i < PAGE_SIZE; i++) {
            all_zero = VMread(page * PAGE_SIZE + i, &value) == 1 && value == 0 && all_zero;
        }
    }
    check(all_zero, "pages that were never written read as zero");

    if (failures == 0) {
        printf("success\n");
    }
    return failures == 0 ? 0 : 1;
}
