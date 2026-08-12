#include "internal/processor_hal.hpp"

#include <stdexcept>

#include "platform.h"

namespace {

sayac::ProcessorHal* active_hal = nullptr;

sayac::ProcessorHal& current_hal() {
    if (active_hal == nullptr) {
        throw std::logic_error("processor C HAL is not installed");
    }
    return *active_hal;
}

}  // namespace

namespace sayac {

void install_processor_hal(ProcessorHal& hal) {
    if (active_hal != nullptr) {
        throw std::logic_error("a processor C HAL is already installed");
    }
    active_hal = &hal;
}

void uninstall_processor_hal(ProcessorHal& hal) {
    if (active_hal != &hal) {
        throw std::logic_error("attempted to uninstall the wrong C HAL");
    }
    active_hal = nullptr;
}

}  // namespace sayac

extern "C" std::int16_t bus_read_word(std::uint16_t address) {
    return current_hal().read_word(address);
}

extern "C" void bus_write_word(std::uint16_t address, std::int16_t value) {
    current_hal().write_word(address, value);
}

extern "C" void wait_for_fir_dma_interrupt(void) {
    current_hal().wait_for_fir_dma_interrupt();
}

extern "C" void wait_for_fir_interrupt(void) {
    current_hal().wait_for_fir_interrupt();
}
