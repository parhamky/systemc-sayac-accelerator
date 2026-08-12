#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "address_map.hpp"
#include "platform.h"
#include "internal/processor_hal.hpp"

namespace {

struct DmaStart {
    std::uint16_t base;
    std::uint16_t config;
};

class MemoryHal : public sayac::ProcessorHal {
public:
    MemoryHal() : memory_(final_project::kMemoryWords, 0) {}

    std::int16_t read_word(std::uint16_t address) override {
        if (address < final_project::kMemoryWords) {
            read_addresses.push_back(address);
            return memory_.at(address);
        }
        return 0;
    }

    void write_word(std::uint16_t address, std::int16_t value) override {
        if (address < final_project::kMemoryWords) {
            write_addresses.push_back(address);
            memory_.at(address) = value;
            return;
        }
        if (address == final_project::kFirDmaBase +
                           final_project::fir_dma_register::kBaseAddress) {
            pending_dma_base_ = static_cast<std::uint16_t>(value);
        } else if (address == final_project::kFirDmaBase +
                                  final_project::fir_dma_register::kConfig) {
            dma_starts.push_back(
                {pending_dma_base_, static_cast<std::uint16_t>(value)});
        }
    }

    void wait_for_fir_dma_interrupt() override {}
    void wait_for_fir_interrupt() override {}

    void load(const std::vector<std::int16_t>& values) {
        std::copy(values.begin(), values.end(),
                  memory_.begin() + final_project::kAudioMemoryBase);
    }

    void load_coefficients() {
        for (std::size_t tap = 0; tap < final_project::kFirTapCount; ++tap) {
            memory_.at(final_project::kCoefficientMemoryBase + tap) =
                static_cast<std::int16_t>(tap + 1U);
        }
    }

    std::vector<std::int16_t> read(std::size_t count) const {
        return std::vector<std::int16_t>(
            memory_.begin() + final_project::kAudioMemoryBase,
            memory_.begin() + final_project::kAudioMemoryBase + count);
    }

    void clear_trace() {
        read_addresses.clear();
        write_addresses.clear();
        dma_starts.clear();
    }

    std::vector<std::uint16_t> read_addresses;
    std::vector<std::uint16_t> write_addresses;
    std::vector<DmaStart> dma_starts;

private:
    std::vector<std::int16_t> memory_;
    std::uint16_t pending_dma_base_ = 0;
};

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void require_equal(const std::vector<std::int16_t>& actual,
                   const std::vector<std::int16_t>& expected,
                   const char* label) {
    if (actual != expected) {
        throw std::runtime_error(label);
    }
}

std::size_t dma_transfer_count(std::uint16_t config) {
    const std::size_t burst_size =
        ((config & final_project::fir_dma_register::kBurstSizeMask) >>
         final_project::fir_dma_register::kBurstSizeShift) + 1U;
    const std::size_t burst_count =
        ((config & final_project::fir_dma_register::kBurstCountMask) >>
         final_project::fir_dma_register::kBurstCountShift) + 1U;
    return burst_size * burst_count;
}

std::vector<std::int16_t> make_input(std::size_t count) {
    std::vector<std::int16_t> values;
    values.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        values.push_back(static_cast<std::int16_t>(
            static_cast<int>(index % 2001U) - 1000));
    }
    return values;
}

}  // namespace

int main() {
    static_assert(final_project::kSourceAudioSamples == 22050U);
    static_assert(final_project::kAudioMemoryBase +
                      2U * final_project::kSourceAudioSamples - 1U ==
                  0xAD43U);
    static_assert(0xAD43U < final_project::kMmaBase);

    MemoryHal hal;
    sayac::install_processor_hal(hal);

    hal.load_coefficients();
    filter_program(
        static_cast<std::uint16_t>(final_project::kSourceAudioSamples));
    const std::size_t chunk_count =
        (final_project::kSourceAudioSamples +
         final_project::kChunkSamples - 1U) /
        final_project::kChunkSamples;
    require(chunk_count == 44U, "0.5-second filter must use 44 chunks");
    require(hal.dma_starts.size() == chunk_count * 2U,
            "filter must start two DMA directions per chunk");
    for (std::size_t chunk = 0; chunk < chunk_count; ++chunk) {
        const std::size_t offset = chunk * final_project::kChunkSamples;
        const std::size_t expected_count = std::min(
            final_project::kChunkSamples,
            final_project::kSourceAudioSamples - offset);
        const std::uint16_t expected_base = static_cast<std::uint16_t>(
            final_project::kAudioMemoryBase + offset);
        const DmaStart& input_dma = hal.dma_starts[chunk * 2U];
        const DmaStart& output_dma = hal.dma_starts[chunk * 2U + 1U];
        require(input_dma.base == expected_base &&
                    output_dma.base == expected_base,
                "filter input and output DMA bases must be identical");
        require((input_dma.config &
                 final_project::fir_dma_register::kFirToMemory) == 0U,
                "first filter DMA direction must be RAM to FIR");
        require((output_dma.config &
                 final_project::fir_dma_register::kFirToMemory) != 0U,
                "second filter DMA direction must be FIR to RAM");
        require(dma_transfer_count(input_dma.config) == expected_count &&
                    dma_transfer_count(output_dma.config) == expected_count,
                "filter DMA count does not match the hardware chunk");
    }
    require(dma_transfer_count(hal.dma_starts.back().config) == 34U,
            "final FIR chunk must contain exactly 34 samples");

    const auto clean = make_input(final_project::kSourceAudioSamples);
    hal.load(clean);
    hal.clear_trace();
    double_speed_program(
        static_cast<std::uint16_t>(final_project::kSourceAudioSamples));
    std::vector<std::int16_t> expected_double;
    expected_double.reserve(final_project::kSourceAudioSamples / 2U);
    for (std::size_t index = 0; index < clean.size(); index += 2U) {
        expected_double.push_back(clean[index]);
    }
    require_equal(hal.read(expected_double.size()), expected_double,
                  "2x C workload values are incorrect");
    require(hal.write_addresses.size() == 11025U,
            "2x C workload count is incorrect");
    require(hal.write_addresses.front() == final_project::kAudioMemoryBase &&
                hal.write_addresses.back() ==
                    final_project::kAudioMemoryBase + 11025U - 1U,
            "2x C workload is not in-place at the audio base");

    hal.load(clean);
    hal.clear_trace();
    half_speed_program(
        static_cast<std::uint16_t>(final_project::kSourceAudioSamples));
    std::vector<std::int16_t> expected_half;
    expected_half.reserve(final_project::kSourceAudioSamples * 2U);
    for (std::size_t index = 0; index < clean.size(); ++index) {
        const std::int16_t current = clean[index];
        const std::int16_t next =
            index + 1U < clean.size() ? clean[index + 1U] : current;
        expected_half.push_back(current);
        expected_half.push_back(static_cast<std::int16_t>(
            (static_cast<std::int32_t>(current) + next) / 2));
    }
    require_equal(hal.read(expected_half.size()), expected_half,
                  "0.5x C workload values are incorrect");
    require(hal.write_addresses.size() == 44100U,
            "0.5x C workload count is incorrect");
    require(hal.write_addresses.front() == 0xAD42U &&
                hal.write_addresses[1] == 0xAD43U &&
                hal.write_addresses[hal.write_addresses.size() - 2U] ==
                    final_project::kAudioMemoryBase,
            "0.5x C workload must expand backward in place");
    require(*std::max_element(hal.write_addresses.begin(),
                              hal.write_addresses.end()) <
                final_project::kMmaBase,
            "0.5x output crossed into the peripheral map");

    sayac::uninstall_processor_hal(hal);
    return 0;
}
