#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::uint16_t read_u16(std::istream& input) {
    std::array<unsigned char, 2> bytes{};
    input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    return static_cast<std::uint16_t>(bytes[0]) |
           (static_cast<std::uint16_t>(bytes[1]) << 8U);
}

std::uint32_t read_u32(std::istream& input) {
    std::array<unsigned char, 4> bytes{};
    input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    return static_cast<std::uint32_t>(bytes[0]) |
           (static_cast<std::uint32_t>(bytes[1]) << 8U) |
           (static_cast<std::uint32_t>(bytes[2]) << 16U) |
           (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

bool tag_is(const std::array<char, 4>& tag, const char* expected) {
    return std::memcmp(tag.data(), expected, tag.size()) == 0;
}

struct WavInfo {
    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    std::uint32_t sample_rate = 0;
    std::uint16_t bits_per_sample = 0;
    std::streampos data_position = 0;
    std::uint32_t data_bytes = 0;
};

WavInfo parse_header(std::ifstream& input) {
    std::array<char, 4> riff{};
    std::array<char, 4> wave{};
    input.read(riff.data(), riff.size());
    static_cast<void>(read_u32(input));
    input.read(wave.data(), wave.size());
    if (!tag_is(riff, "RIFF") || !tag_is(wave, "WAVE")) {
        throw std::runtime_error("input is not a RIFF/WAVE file");
    }

    WavInfo info;
    bool have_format = false;
    bool have_data = false;
    while (input && (!have_format || !have_data)) {
        std::array<char, 4> chunk_id{};
        input.read(chunk_id.data(), chunk_id.size());
        if (!input) {
            break;
        }
        const std::uint32_t chunk_size = read_u32(input);
        const std::streampos payload = input.tellg();

        if (tag_is(chunk_id, "fmt ")) {
            if (chunk_size < 16U) {
                throw std::runtime_error("invalid WAV format chunk");
            }
            info.format = read_u16(input);
            info.channels = read_u16(input);
            info.sample_rate = read_u32(input);
            static_cast<void>(read_u32(input));  // byte rate
            static_cast<void>(read_u16(input));  // block alignment
            info.bits_per_sample = read_u16(input);
            have_format = true;
        } else if (tag_is(chunk_id, "data")) {
            info.data_position = payload;
            info.data_bytes = chunk_size;
            have_data = true;
        }

        input.seekg(payload + static_cast<std::streamoff>(chunk_size + (chunk_size & 1U)));
    }

    if (!have_format || !have_data) {
        throw std::runtime_error("WAV file is missing a format or data chunk");
    }
    if (info.format != 1U || info.bits_per_sample != 16U || info.channels == 0U) {
        throw std::runtime_error("only 16-bit PCM WAV input is supported");
    }
    return info;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        const std::string input_path =
            argc > 1 ? argv[1] : "data/noisy.wav";
        const std::string output_path =
            argc > 2 ? argv[2] : "build/work/noisy.txt";

        std::ifstream input(input_path, std::ios::binary);
        if (!input) {
            throw std::runtime_error("cannot open " + input_path);
        }
        std::ofstream output(output_path);
        if (!output) {
            throw std::runtime_error("cannot create " + output_path);
        }

        const WavInfo info = parse_header(input);
        const std::uint32_t frame_bytes =
            info.channels * static_cast<std::uint32_t>(sizeof(std::int16_t));
        const std::uint32_t available_frames = info.data_bytes / frame_bytes;
        const std::uint32_t half_second_frames = info.sample_rate / 2U;
        std::uint32_t frame_count =
            std::min(available_frames, half_second_frames);
        if (argc > 3) {
            const double duration_seconds = std::stod(argv[3]);
            if (duration_seconds <= 0.0) {
                throw std::runtime_error("duration must be positive");
            }
            const std::uint32_t requested_frames =
                static_cast<std::uint32_t>(
                    duration_seconds * static_cast<double>(info.sample_rate));
            frame_count = std::min(available_frames, requested_frames);
        }
        input.seekg(info.data_position);

        for (std::uint32_t frame = 0; frame < frame_count; ++frame) {
            const std::int16_t left = static_cast<std::int16_t>(read_u16(input));
            output << left << '\n';
            for (std::uint16_t channel = 1; channel < info.channels; ++channel) {
                static_cast<void>(read_u16(input));
            }
        }

        std::cout << "Saved " << frame_count << " samples from " << input_path
                  << " to " << output_path << " (" << info.sample_rate
                  << " Hz, left channel)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "wav_to_txt: " << error.what() << '\n';
        return 1;
    }
}
