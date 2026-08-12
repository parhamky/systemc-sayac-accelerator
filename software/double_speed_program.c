#include <stdint.h>

#include "address_map.h"
#include "platform.h"

enum {
    AUDIO_MEMORY_BASE = SAYAC_AUDIO_MEMORY_BASE
};

void double_speed_program(uint16_t input_sample_count) {
    const uint16_t output_sample_count =
        (uint16_t)(input_sample_count / 2U);
    uint16_t output_index;

    for (output_index = 0; output_index < output_sample_count;
         ++output_index) {
        const uint16_t input_index = (uint16_t)(output_index * 2U);
        const int16_t sample =
            bus_read_word((uint16_t)(AUDIO_MEMORY_BASE + input_index));
        bus_write_word((uint16_t)(AUDIO_MEMORY_BASE + output_index), sample);
    }
}
