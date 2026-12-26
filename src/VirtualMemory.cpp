#include "VirtualMemory.h"
#include "PhysicalMemory.h"

#include <algorithm>
#include <cstdio>

static_assert(VIRTUAL_ADDRESS_WIDTH > OFFSET_WIDTH,
              "a virtual address must be wider than the page offset");
static_assert(NUM_FRAMES > TABLES_DEPTH,
              "RAM must fit one table per level and a page");

namespace {

bool trace_enabled = false;

// State collected while traversing the page table tree in search of a frame.
struct FrameSearch {
    // inputs
    uint64_t protected_frame;   // table currently in use, must not be reused
    uint64_t target_page;       // page that is about to be mapped
    const uint64_t *index_widths;

    // an empty table that can be reused, and the entry that points to it
    uint64_t empty_frame;
    uint64_t empty_frame_entry;

    // highest frame index referenced by any table
    uint64_t max_frame;

    // the mapped page with the largest cyclic distance from target_page
    uint64_t victim_distance;
    uint64_t victim_page;
    uint64_t victim_frame;
    uint64_t victim_entry;
};

uint64_t physical_address(uint64_t frame, uint64_t offset) {
    return (frame << OFFSET_WIDTH) | offset;
}

void clear_frame(uint64_t frame) {
    for (uint64_t i = 0; i < PAGE_SIZE; i++) {
        PMwrite(physical_address(frame, i), 0);
    }
}

bool is_empty_table(uint64_t frame) {
    for (uint64_t i = 0; i < PAGE_SIZE; i++) {
        word_t value = 0;
        PMread(physical_address(frame, i), &value);
        if (value != 0) {
            return false;
        }
    }
    return true;
}

uint64_t cyclic_distance(uint64_t a, uint64_t b) {
    const uint64_t distance = a > b ? a - b : b - a;
    return std::min<uint64_t>(distance, NUM_PAGES - distance);
}

// Depth-first traversal of the page table tree. `entry` is the physical address
// of the table entry pointing to `frame`, and `path` holds the page number bits
// resolved so far.
void search_frames(uint64_t frame, int depth, uint64_t entry, uint64_t path,
                   FrameSearch &search) {
    search.max_frame = std::max(search.max_frame, frame);

    if (depth == TABLES_DEPTH) {
        // reached a page
        const uint64_t distance = cyclic_distance(search.target_page, path);
        if (distance > search.victim_distance) {
            search.victim_distance = distance;
            search.victim_page = path;
            search.victim_frame = frame;
            search.victim_entry = entry;
        }
        return;
    }

    if (frame != search.protected_frame && is_empty_table(frame)) {
        search.empty_frame = frame;
        search.empty_frame_entry = entry;
        return;
    }

    const uint64_t index_width = search.index_widths[depth];
    for (uint64_t i = 0; i < (1ULL << index_width); i++) {
        const uint64_t child_entry = physical_address(frame, i);
        word_t child = 0;
        PMread(child_entry, &child);
        if (child != 0) {
            search_frames(child, depth + 1, child_entry,
                          (path << index_width) | i, search);
            if (search.empty_frame != 0) {
                return;
            }
        }
    }
}

// Returns a frame that is free to use, evicting a page if there is no other way.
uint64_t find_frame(uint64_t protected_frame, uint64_t target_page,
                    const uint64_t *index_widths) {
    FrameSearch search = {};
    search.protected_frame = protected_frame;
    search.target_page = target_page;
    search.index_widths = index_widths;
    search_frames(0, 0, 0, 0, search);

    // first priority: an empty table, detached from its parent
    if (search.empty_frame != 0) {
        PMwrite(search.empty_frame_entry, 0);
        return search.empty_frame;
    }

    // second priority: a frame that was never used
    if (search.max_frame + 1 < NUM_FRAMES) {
        return search.max_frame + 1;
    }

    // third priority: evict the page with the largest cyclic distance
    if (trace_enabled) {
        printf("  evict: page %llu from frame %llu\n",
               (unsigned long long) search.victim_page,
               (unsigned long long) search.victim_frame);
    }
    PMevict(search.victim_frame, search.victim_page);
    PMwrite(search.victim_entry, 0);
    return search.victim_frame;
}

// Splits the page number bits between the table levels. If they do not divide
// evenly, the deeper levels get one extra bit.
void compute_index_widths(uint64_t *index_widths) {
    const int page_number_width = VIRTUAL_ADDRESS_WIDTH - OFFSET_WIDTH;
    const int base_width = page_number_width / TABLES_DEPTH;
    const int remainder = page_number_width % TABLES_DEPTH;
    for (int i = 0; i < TABLES_DEPTH; i++) {
        index_widths[i] = base_width + (i >= TABLES_DEPTH - remainder ? 1 : 0);
    }
}

// Splits a page number into the index to use at each table level.
void compute_indices(uint64_t page, const uint64_t *index_widths,
                     uint64_t *indices) {
    for (int i = TABLES_DEPTH - 1; i >= 0; i--) {
        indices[i] = page & ((1ULL << index_widths[i]) - 1);
        page >>= index_widths[i];
    }
}

// Translates a virtual address to a physical one, creating missing tables and
// loading the page into RAM if needed.
uint64_t translate(uint64_t virtual_address) {
    const uint64_t page = virtual_address >> OFFSET_WIDTH;
    const uint64_t offset = virtual_address & (PAGE_SIZE - 1);

    uint64_t index_widths[TABLES_DEPTH];
    uint64_t indices[TABLES_DEPTH];
    compute_index_widths(index_widths);
    compute_indices(page, index_widths, indices);

    uint64_t frame = 0;
    for (int depth = 0; depth < TABLES_DEPTH; depth++) {
        const uint64_t entry = physical_address(frame, indices[depth]);
        word_t next = 0;
        PMread(entry, &next);
        if (next == 0) {
            // page fault
            next = static_cast<word_t>(find_frame(frame, page, index_widths));
            clear_frame(next);
            if (depth == TABLES_DEPTH - 1) {
                // leaves the frame zeroed if the page was never swapped out
                PMrestore(next, page);
            }
            if (trace_enabled) {
                printf("  page fault at level %d: %s placed in frame %d\n", depth,
                       depth == TABLES_DEPTH - 1 ? "page" : "table", next);
            }
            PMwrite(entry, next);
        }
        frame = next;
    }
    const uint64_t result = physical_address(frame, offset);
    if (trace_enabled) {
        printf("  translate: virtual %llu (page %llu, offset %llu) -> physical %llu\n",
               (unsigned long long) virtual_address, (unsigned long long) page,
               (unsigned long long) offset, (unsigned long long) result);
    }
    return result;
}

}  // namespace

void VMsetTrace(bool enabled) {
    trace_enabled = enabled;
}

void VMinitialize() {
    clear_frame(0);
}

int VMread(uint64_t virtualAddress, word_t *value) {
    if (virtualAddress >= VIRTUAL_MEMORY_SIZE || value == nullptr) {
        return 0;
    }
    PMread(translate(virtualAddress), value);
    return 1;
}

int VMwrite(uint64_t virtualAddress, word_t value) {
    if (virtualAddress >= VIRTUAL_MEMORY_SIZE) {
        return 0;
    }
    PMwrite(translate(virtualAddress), value);
    return 1;
}
