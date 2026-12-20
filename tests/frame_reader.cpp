#include "frames.hpp"
#include "log.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>

void edmo::log(const char*, ...) noexcept {}

int main(int argc, char** argv) {
    using namespace std::chrono_literals;
    edmo::FrameReader reader;
    edmo::DisplaySettings display{640, 480};
    edmo::FrameId id{};
    edmo::LivePixels pixels;
    if (!reader.start(display))
        return 1;
    const char* backend = argc == 2 ? argv[1] : nullptr;
    int phase = 0;
    auto deadline = std::chrono::steady_clock::now() + 3s;
    while (std::chrono::steady_clock::now() < deadline) {
        reader.latest(id, pixels, display);
        if (phase == 1) {
            if (!id.sequence) {
                std::ofstream(backend) << "openxr\n";
                phase = 2;
            }
        } else if (id.sequence) {
            if (id.generation && id.sequence == 1 && pixels.size() == 640 * 480 &&
                pixels.front() == 0x80402010 && pixels.back() == 0xff030201) {
                if (!backend || phase == 2) return 0;
                std::ofstream(backend) << "openvr\n";
                phase = 1;
                continue;
            }
            std::fprintf(stderr, "Unexpected frame metadata or RGBA pixels\n");
            return 1;
        }
        std::this_thread::sleep_for(10ms);
    }
    std::fprintf(stderr, "Timed out waiting for shared frame\n");
    return 1;
}
