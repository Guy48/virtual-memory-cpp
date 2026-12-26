#include "VirtualMemory.h"

#include <cstdio>

// Writes to more pages than fit in RAM, then checks that every value survived
// being swapped out and back in.
int main() {
    VMinitialize();

    const int num_values = 2 * NUM_FRAMES;
    for (int i = 0; i < num_values; ++i) {
        if (!VMwrite(5 * i * PAGE_SIZE, i)) {
            printf("write %d failed\n", i);
            return 1;
        }
    }

    for (int i = 0; i < num_values; ++i) {
        word_t value = -1;
        if (!VMread(5 * i * PAGE_SIZE, &value) || value != i) {
            printf("read %d failed: got %d\n", i, value);
            return 1;
        }
    }

    printf("success\n");
    return 0;
}
