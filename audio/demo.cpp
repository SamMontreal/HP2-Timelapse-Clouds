// Render the 1.4.20 rain bus with a scripted drive. No audio device required.
#include "rain.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using rain::s16;

static std::vector<s16> bank(const std::string &name, unsigned frames) {
    std::vector<s16> data;
    data.reserve(frames * 2);
    for (unsigned part = 1; data.size() < frames * 2; ++part) {
        const auto path = "banks/" + name + ".pcm.0" + std::to_string(part);
        std::ifstream in(path, std::ios::binary);
        const auto remaining = frames * 2 - unsigned(data.size());
        const auto count = std::min(remaining, 262144u);
        std::vector<unsigned char> bytes(2 * count);
        if (!in.read(reinterpret_cast<char*>(bytes.data()), bytes.size()) ||
            in.peek() != std::char_traits<char>::eof())
            throw std::runtime_error("Missing or malformed chunk: " + path);
        for (unsigned i = 0; i < 2 * count; i += 2) {
            int value = bytes[i] + 256 * bytes[i+1];
            data.push_back(s16(value < 32768 ? value : value - 65536));
        }
    }
    return data;
}

static void put(std::ostream &f, std::uint32_t x, unsigned n = 4) {
    for (unsigned i = 0; i < n; ++i, x >>= 8) f.put(char(x & 255));
}

int main() try {
    const auto taps = bank("rain_taps", 2 * rain::RainSound::count * rain::RainSound::samples);
    const auto water = bank("rain_runoff", rain::RainSound::runoffFrames);
    rain::RainSound mixer(taps.data(), water.data());
    rain::RainSound impacts(taps.data(), nullptr);
    constexpr unsigned block = 480, bytes = 17 * rain::AUDIO_RATE * 4;
    std::ofstream f("rain-demo.wav", std::ios::binary);
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << "RIFF"; put(f, 36 + bytes); f << "WAVEfmt "; put(f, 16);
    put(f, 1, 2); put(f, 2, 2); put(f, rain::AUDIO_RATE); put(f, rain::AUDIO_RATE * 4);
    put(f, 4, 2); put(f, 16, 2); f << "data"; put(f, bytes);
    bool heardWater = false;
    for (unsigned tick = 0; tick < 1700; ++tick) {
        // 10 ms per tick. Start parked, accelerate, enter a tunnel and stop outside.
        const bool open = tick < 1050 || tick >= 1150;
        const float speed = tick < 400 || tick >= 1300 ? 0.f :
            std::min(50.f, float(tick-399)*50.f/350.f);
        mixer.update(tick, open, open, speed, speed);
        impacts.update(tick, open, open, speed, speed);
        std::array<s16, block * 2> a{}, b{};
        mixer.mix(a.data(), block);
        impacts.mix(b.data(), block);
        if (tick >= 100 && tick < 400 && a != b) heardWater = true;
        if (tick >= 404 && tick < 1300 && a != b)
            throw std::runtime_error("Unexpected runoff in motion");
        if (tick >= 1054 && !open && std::any_of(a.begin(),a.end(),[](s16 v){return v != 0;}))
            throw std::runtime_error("Rain inside tunnel");
        for (s16 sample : a) put(f, std::uint16_t(sample), 2);
    }
    if (!heardWater) throw std::runtime_error("No parked runoff");
    f.close();
    std::cout << "PASS: parked, moving and tunnel. Wrote rain-demo.wav\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
