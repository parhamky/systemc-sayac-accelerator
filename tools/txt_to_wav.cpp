#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void write_u16(std::ostream& output, std::uint16_t value) {
    const std::array<unsigned char, 2> bytes{
        static_cast<unsigned char>(value & 0xFFU),
        static_cast<unsigned char>((value >> 8U) & 0xFFU)};
    output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

void write_u32(std::ostream& output, std::uint32_t value) {
    const std::array<unsigned char, 4> bytes{
        static_cast<unsigned char>(value & 0xFFU),
        static_cast<unsigned char>((value >> 8U) & 0xFFU),
        static_cast<unsigned char>((value >> 16U) & 0xFFU),
        static_cast<unsigned char>((value >> 24U) & 0xFFU)};
    output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

std::vector<std::int16_t> read_samples(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("cannot open " + path);
    }

    std::vector<std::int16_t> samples;
    std::int64_t value = 0;
    while (input >> value) {
        if (value < std::numeric_limits<std::int16_t>::min() ||
            value > std::numeric_limits<std::int16_t>::max()) {
            throw std::runtime_error("sample is outside the 16-bit PCM range");
        }
        samples.push_back(static_cast<std::int16_t>(value));
    }
    return samples;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "results/clean.txt";
        const std::string output_path =
            argc > 2 ? argv[2] : "results/clean.wav";
        const std::uint32_t sample_rate =
            argc > 3 ? static_cast<std::uint32_t>(std::stoul(argv[3])) : 44100U;
        const auto samples = read_samples(input_path);

        const std::uint16_t channels = 1;
        const std::uint16_t bits_per_sample = 16;
        const std::uint16_t block_align = channels * bits_per_sample / 8U;
        const std::uint32_t byte_rate = sample_rate * block_align;
        const std::uint32_t data_bytes =
            static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));

        std::ofstream output(output_path, std::ios::binary);
        if (!output) {
            throw std::runtime_error("cannot create " + output_path);
        }

        output.write("RIFF", 4);
        write_u32(output, 36U + data_bytes);
        output.write("WAVE", 4);
        output.write("fmt ", 4);
        write_u32(output, 16);
        write_u16(output, 1);
        write_u16(output, channels);
        write_u32(output, sample_rate);
        write_u32(output, byte_rate);
        write_u16(output, block_align);
        write_u16(output, bits_per_sample);
        output.write("data", 4);
        write_u32(output, data_bytes);
        for (const std::int16_t sample : samples) {
            write_u16(output, static_cast<std::uint16_t>(sample));
        }

        std::cout << "Created " << output_path << " from " << samples.size()
                  << " samples at " << sample_rate << " Hz\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "txt_to_wav: " << error.what() << '\n';
        return 1;
    }
}
