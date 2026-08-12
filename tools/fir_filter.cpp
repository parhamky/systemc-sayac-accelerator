#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::vector<std::int16_t> read_values(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("cannot open " + path);
    }
    std::vector<std::int16_t> values;
    int value = 0;
    while (input >> value) {
        values.push_back(static_cast<std::int16_t>(value));
    }
    return values;
}

std::int16_t scale_and_saturate(std::int64_t accumulator) {
    accumulator >>= 15;
    accumulator = std::clamp<std::int64_t>(accumulator, -32768, 32767);
    return static_cast<std::int16_t>(accumulator);
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "build/work/noisy.txt";
        const std::string coefficient_path =
            argc > 2 ? argv[2] : "data/coefficients.txt";
        const std::string output_path =
            argc > 3 ? argv[3] : "build/work/filtered_reference.txt";

        const auto input = read_values(input_path);
        const auto coefficients = read_values(coefficient_path);
        if (coefficients.empty()) {
            throw std::runtime_error("coefficient file is empty");
        }

        std::ofstream output(output_path);
        if (!output) {
            throw std::runtime_error("cannot create " + output_path);
        }

        for (std::size_t sample = 0; sample < input.size(); ++sample) {
            std::int64_t accumulator = 0;
            for (std::size_t tap = 0; tap < coefficients.size(); ++tap) {
                if (sample >= tap) {
                    accumulator += static_cast<std::int32_t>(input[sample - tap]) *
                                   static_cast<std::int32_t>(coefficients[tap]);
                }
            }
            output << scale_and_saturate(accumulator) << '\n';
        }

        std::cout << "Filtered " << input.size() << " samples with "
                  << coefficients.size() << " taps into " << output_path << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "fir_filter_reference: " << error.what() << '\n';
        return 1;
    }
}
