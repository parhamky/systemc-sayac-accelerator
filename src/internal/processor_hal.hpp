#ifndef SAYAC_PROCESSOR_HAL_HPP
#define SAYAC_PROCESSOR_HAL_HPP

#include <cstdint>

namespace sayac {

/*
 * ProcessorHal (Assignment Part 4)
 * Thin bridge used by the actual C management programs. Implementations are
 * processor brackets, so every operation crosses the architectural bus port
 * and every blocking call originates from the bracket's SC_THREAD.
 */
class ProcessorHal {
public:
    virtual ~ProcessorHal() = default;
    virtual std::int16_t read_word(std::uint16_t address) = 0;
    virtual void write_word(std::uint16_t address, std::int16_t value) = 0;
    virtual void wait_for_fir_dma_interrupt() = 0;
    virtual void wait_for_fir_interrupt() = 0;
};

void install_processor_hal(ProcessorHal& hal);
void uninstall_processor_hal(ProcessorHal& hal);

}  // namespace sayac

#endif
