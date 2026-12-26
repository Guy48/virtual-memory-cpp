#include "VirtualMemory.h"

#include <cstdio>
#include <random>
#include <unordered_map>

// Performs random reads and writes, comparing every result with a plain map.
int main() {
    VMinitialize();

    std::mt19937_64 random(1);  // fixed seed, so that failures are reproducible
    std::unordered_map<uint64_t, word_t> expected;

    for (int i = 0; i < 20000; i++) {
        const uint64_t address = random() % VIRTUAL_MEMORY_SIZE;
        if (random() % 3 != 0) {
            if (!VMwrite(address, i)) {
                printf("write %d failed\n", i);
                return 1;
            }
            expected[address] = i;
        } else {
            // usually an address that was never written, which must read as zero
            const auto it = expected.find(address);
            const word_t wanted = it == expected.end() ? 0 : it->second;
            word_t value = -1;
            if (!VMread(address, &value) || value != wanted) {
                printf("read %d failed: expected %d, got %d\n", i, wanted, value);
                return 1;
            }
        }
    }

    for (const auto &entry : expected) {
        word_t value = -1;
        if (!VMread(entry.first, &value) || value != entry.second) {
            printf("final read failed: expected %d, got %d\n", entry.second, value);
            return 1;
        }
    }

    printf("success\n");
    return 0;
}
