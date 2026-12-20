#include "frames.hpp"
#include "log.hpp"
#include <chrono>
#include <cstdio>

void edmo::log(const char*, ...) noexcept {}

int main() {
    using namespace std::chrono_literals;
    edmo::FrameReader reader;
    edmo::DisplaySettings display{640, 480};
    edmo::FrameId id{};
    edmo::LivePixels pixels;
    if (!reader.start(display))
        return 1;
    auto deadline = std::chrono::steady_clock::now() + 3s;
    while (std::chrono::steady_clock::now() < deadline) {
        reader.latest(id, pixels, display);
        if (id.sequence) {
            if (id.generation && id.sequence == 1 && pixels.size() == 640 * 480 &&
                pixels.front() == 0x80402010 && pixels.back() == 0xff030201)
                return 0;
            std::fprintf(stderr, "Unexpected frame metadata or RGBA pixels\n");
            return 1;
        }
        std::this_thread::sleep_for(10ms);
    }
    std::fprintf(stderr, "Timed out waiting for shared frame\n");
    return 1;
}
