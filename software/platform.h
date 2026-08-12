#ifndef FINAL_SOFTWARE_PLATFORM_H
#define FINAL_SOFTWARE_PLATFORM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int16_t bus_read_word(uint16_t address);
void bus_write_word(uint16_t address, int16_t value);
void wait_for_fir_dma_interrupt(void);
void wait_for_fir_interrupt(void);

void filter_program(uint16_t input_sample_count);
void double_speed_program(uint16_t input_sample_count);
void half_speed_program(uint16_t input_sample_count);

#ifdef __cplusplus
}
#endif

#endif
