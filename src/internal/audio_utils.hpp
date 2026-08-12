#ifndef FINAL_AUDIO_UTILS_HPP
#define FINAL_AUDIO_UTILS_HPP

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "bus_types.hpp"

namespace final_project {

inline std::vector<sample_t> read_text_samples(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("cannot open " + path);
    }

    std::vector<sample_t> values;
    std::int64_t value = 0;
    while (input >> value) {
        if (value < std::numeric_limits<sample_t>::min() ||
            value > std::numeric_limits<sample_t>::max()) {
            throw std::runtime_error("16-bit sample out of range in " + path);
        }
        values.push_back(static_cast<sample_t>(value));
    }
    return values;
}

inline void write_text_samples(const std::string& path,
                               const std::vector<sample_t>& values) {
    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("cannot create " + path);
    }
    for (const sample_t value : values) {
        output << value << '\n';
    }
}

inline sample_t scale_and_saturate(std::int64_t accumulator) {
    accumulator >>= 15;
    accumulator = std::clamp<std::int64_t>(accumulator, -32768, 32767);
    return static_cast<sample_t>(accumulator);
}

inline std::vector<sample_t> golden_filter(
    const std::vector<sample_t>& input,
    const std::vector<sample_t>& coefficients) {
    std::vector<sample_t> output(input.size(), 0);
    for (std::size_t sample = 0; sample < input.size(); ++sample) {
        std::int64_t accumulator = 0;
        for (std::size_t tap = 0; tap < coefficients.size(); ++tap) {
            if (sample >= tap) {
                accumulator += static_cast<std::int32_t>(input[sample - tap]) *
                               static_cast<std::int32_t>(coefficients[tap]);
            }
        }
        output[sample] = scale_and_saturate(accumulator);
    }
    return output;
}

inline std::vector<sample_t> expected_double_speed(
    const std::vector<sample_t>& clean) {
    std::vector<sample_t> output;
    output.reserve(clean.size() / 2U);
    for (std::size_t output_index = 0;
         output_index < clean.size() / 2U; ++output_index) {
        output.push_back(clean[output_index * 2U]);
    }
    return output;
}

inline std::vector<sample_t> expected_half_speed(
    const std::vector<sample_t>& clean) {
    std::vector<sample_t> output;
    output.reserve(clean.size() * 2U);
    for (std::size_t index = 0; index < clean.size(); ++index) {
        const sample_t next =
            (index + 1U < clean.size()) ? clean[index + 1U] : clean[index];
        output.push_back(clean[index]);
        output.push_back(static_cast<sample_t>(
            (static_cast<std::int32_t>(clean[index]) + next) / 2));
    }
    return output;
}

inline void require_equal(const std::vector<sample_t>& actual,
                          const std::vector<sample_t>& expected,
                          const std::string& label) {
    if (actual.size() != expected.size()) {
        throw std::runtime_error(label + " has an incorrect sample count");
    }
    for (std::size_t index = 0; index < actual.size(); ++index) {
        if (actual[index] != expected[index]) {
            throw std::runtime_error(
                label + " differs at sample " + std::to_string(index) +
                ": actual=" + std::to_string(actual[index]) +
                ", expected=" + std::to_string(expected[index]));
        }
    }
}

}  // namespace final_project

#endif
