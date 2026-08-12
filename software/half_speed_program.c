#include <stdint.h>

#include "address_map.h"
#include "platform.h"

enum {
    AUDIO_MEMORY_BASE = SAYAC_AUDIO_MEMORY_BASE
};

void half_speed_program(uint16_t input_sample_count) {
    uint32_t index;

    /*
     * Traverse backward so expanded output overwrites only source samples that
     * have already been consumed.
     */
    for (index = input_sample_count; index-- > 0;) {
        const int16_t current =
            bus_read_word((uint16_t)(AUDIO_MEMORY_BASE + index));
        const int16_t next =
            (index + 1U < input_sample_count)
                ? bus_read_word(
                      (uint16_t)(AUDIO_MEMORY_BASE + index + 1U))
                : current;
        const int16_t mean =
            (int16_t)(((int32_t)current + (int32_t)next) / 2);

        bus_write_word((uint16_t)(AUDIO_MEMORY_BASE + index * 2U), current);
        bus_write_word((uint16_t)(AUDIO_MEMORY_BASE + index * 2U + 1U),
                       mean);
    }
}
