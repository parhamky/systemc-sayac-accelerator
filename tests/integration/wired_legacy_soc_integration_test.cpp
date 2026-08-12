#include <cstdint>
#include <stdexcept>
#include <systemc.h>
#include <vector>

#include "address_map.hpp"
#include "internal/audio_utils.hpp"
#include "reference/phase2/filter_system.hpp"

namespace {

std::vector<final_project::sample_t> multiply(
    const std::vector<final_project::sample_t>& left,
    std::size_t rows,
    std::size_t inner,
    const std::vector<final_project::sample_t>& right,
    std::size_t columns) {
    std::vector<final_project::sample_t> result(rows * columns, 0);
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            std::int32_t sum = 0;
            for (std::size_t index = 0; index < inner; ++index) {
                sum += static_cast<std::int32_t>(
                           left[row * inner + index]) *
                       static_cast<std::int32_t>(
                           right[index * columns + column]);
            }
            result[row * columns + column] =
                static_cast<final_project::sample_t>(sum);
        }
    }
    return result;
}

}  // namespace

int sc_main(int, char**) {
    const std::vector<final_project::sample_t> stage1_left = {1, 2, 3, 4};
    const std::vector<final_project::sample_t> stage1_right = {5, 6, 7, 8};
    const std::vector<final_project::sample_t> stage2_right = {2, 3};
    std::vector<final_project::sample_t> stage1_input = stage1_left;
    stage1_input.insert(stage1_input.end(), stage1_right.begin(),
                        stage1_right.end());
    const auto stage1_expected =
        multiply(stage1_left, 2U, 2U, stage1_right, 2U);
    const auto final_expected =
        multiply(stage1_expected, 2U, 2U, stage2_right, 1U);

    sc_core::sc_clock clk("clk", 10, sc_core::SC_NS);
    sc_core::sc_signal<bool> reset;
    final_project::WiredFilterSystem system(
        "phase2_legacy_integration", 0U, true);
    system.clk(clk);
    system.reset(reset);
    reset.write(false);
    system.memory->load_vector(final_project::kLegacyMmaInputBase,
                               stage1_input);
    system.memory->load_vector(
        final_project::kLegacyMmaIntermediateBase +
            final_project::kLegacyMmaStage1OutputWords,
        stage2_right);

    sc_core::sc_start();
    final_project::require_equal(
        system.memory->read_vector(final_project::kLegacyMmaFinalOutputBase,
                                   final_project::kLegacyMmaFinalOutputWords),
        final_expected, "wired legacy SAYAC DMA/MMA integration output");
    if (!system.processor->legacy_workload_completed() ||
        system.processor->pic_acknowledgements() != 6U) {
        throw std::runtime_error(
            "wired legacy SAYAC DMA/MMA/PIC integration did not complete");
    }
    return 0;
}
