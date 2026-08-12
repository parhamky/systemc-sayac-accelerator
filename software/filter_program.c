#include <stdint.h>

#include "address_map.h"
#include "platform.h"

enum {
    COEFFICIENT_MEMORY_BASE = SAYAC_COEFFICIENT_MEMORY_BASE,
    AUDIO_MEMORY_BASE = SAYAC_AUDIO_MEMORY_BASE,
    FIR_BASE = SAYAC_FIR_BASE,
    FIR_DMA_BASE = SAYAC_FIR_DMA_BASE,

    FIR_CONTROL = SAYAC_FIR_CONTROL,
    FIR_STATUS = SAYAC_FIR_STATUS,
    FIR_SAMPLE_COUNT = SAYAC_FIR_SAMPLE_COUNT,
    FIR_COEFFICIENT_BASE = SAYAC_FIR_COEFFICIENT_BASE,
    FIR_DMA_BASE_ADDRESS = SAYAC_FIR_DMA_BASE_ADDRESS,
    FIR_DMA_CONFIG = SAYAC_FIR_DMA_CONFIG,
    FIR_DMA_STATUS = SAYAC_FIR_DMA_STATUS,

    FIR_TAPS = SAYAC_FIR_TAPS,
    CHUNK_SAMPLES = SAYAC_FIR_CHUNK_SAMPLES
};

enum {
    FIR_DMA_ENABLE = SAYAC_FIR_DMA_ENABLE,
    FIR_DMA_ACCELERATOR_TO_MEMORY = SAYAC_FIR_DMA_FIR_TO_MEMORY,
    FIR_DMA_INTERRUPT_ENABLE = SAYAC_FIR_DMA_INTERRUPT_ENABLE
};

enum {
    FIR_CLEAR_HISTORY = SAYAC_FIR_CLEAR_HISTORY,
    FIR_STATUS_IRQ_PENDING = SAYAC_FIR_STATUS_IRQ_PENDING,
    FIR_DMA_STATUS_IRQ_PENDING = SAYAC_FIR_DMA_STATUS_IRQ_PENDING
};

static uint16_t make_fir_dma_config(uint16_t count,
                                    int accelerator_to_memory) {
    const uint16_t burst_size = (count % 8U == 0U) ? 8U : 1U;
    const uint16_t burst_count = count / burst_size;
    return (uint16_t)(
        FIR_DMA_ENABLE |
        (accelerator_to_memory ? FIR_DMA_ACCELERATOR_TO_MEMORY : 0U) |
        ((burst_size - 1U) << SAYAC_FIR_DMA_BURST_SIZE_SHIFT) |
        ((burst_count - 1U) << SAYAC_FIR_DMA_BURST_COUNT_SHIFT) |
        FIR_DMA_INTERRUPT_ENABLE);
}

static void start_fir_dma(uint16_t base, uint16_t count,
                          int accelerator_to_memory) {
    bus_write_word((uint16_t)(FIR_DMA_BASE + FIR_DMA_BASE_ADDRESS),
                   (int16_t)base);
    bus_write_word((uint16_t)(FIR_DMA_BASE + FIR_DMA_CONFIG),
                   (int16_t)make_fir_dma_config(
                       count, accelerator_to_memory));
}

void filter_program(uint16_t input_sample_count) {
    uint16_t tap;
    uint32_t offset;

    for (tap = 0; tap < FIR_TAPS; ++tap) {
        const int16_t coefficient =
            bus_read_word((uint16_t)(COEFFICIENT_MEMORY_BASE + tap));
        bus_write_word((uint16_t)(FIR_BASE + FIR_COEFFICIENT_BASE + tap),
                       coefficient);
    }

    /* One independent invocation is one stream; ordinary chunks retain it. */
    bus_write_word((uint16_t)(FIR_BASE + FIR_CONTROL),
                   (int16_t)FIR_CLEAR_HISTORY);

    for (offset = 0; offset < input_sample_count; offset += CHUNK_SAMPLES) {
        const uint16_t remaining =
            (uint16_t)(input_sample_count - offset);
        const uint16_t count =
            remaining < CHUNK_SAMPLES ? remaining : CHUNK_SAMPLES;
        const uint16_t in_place_address =
            (uint16_t)(AUDIO_MEMORY_BASE + offset);

        bus_write_word((uint16_t)(FIR_BASE + FIR_SAMPLE_COUNT),
                       (int16_t)count);
        bus_write_word((uint16_t)(FIR_BASE + FIR_CONTROL),
                       (int16_t)SAYAC_FIR_START);

        start_fir_dma(in_place_address, count, 0);
        wait_for_fir_dma_interrupt();
        bus_write_word((uint16_t)(FIR_DMA_BASE + FIR_DMA_STATUS),
                       (int16_t)FIR_DMA_STATUS_IRQ_PENDING);

        start_fir_dma(in_place_address, count, 1);
        wait_for_fir_dma_interrupt();
        bus_write_word((uint16_t)(FIR_DMA_BASE + FIR_DMA_STATUS),
                       (int16_t)FIR_DMA_STATUS_IRQ_PENDING);
        wait_for_fir_interrupt();
        bus_write_word((uint16_t)(FIR_BASE + FIR_STATUS),
                       (int16_t)FIR_STATUS_IRQ_PENDING);
    }
}
