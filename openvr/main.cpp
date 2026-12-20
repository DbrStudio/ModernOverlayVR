#include "panel.hpp"
#include <chrono>
#include <csignal>
#include <thread>

namespace {
volatile std::sig_atomic_t stopped = 0;
void stop(int) { stopped = 1; }

int run(vr::IVRSystem& system, vr::IVROverlay& overlay, edmo::Pattern& image) {
    edmo::TestPanel panel(overlay);
    std::fprintf(stderr, "OpenVR panel %ux%u (%zu bytes)\n", image.w, image.h, image.pixels.size()*4);
    if (!panel.show(image)) return 1;
    std::fprintf(stderr, "ShowOverlay accepted. Press Ctrl+C to exit.\n");
    while (!stopped) {
        vr::VREvent_t event{};
        auto process = [&]() {
            switch (event.eventType) {
            case vr::VREvent_Quit:
                system.AcknowledgeQuit_Exiting();
                return 0;
            case vr::VREvent_DriverRequestedQuit: return 0;
            case vr::VREvent_ImageFailed:
                std::fprintf(stderr, "SteamVR failed to load the image\n");
                return 1;
            case vr::VREvent_ImageLoaded: std::fprintf(stderr, "Image loaded\n"); break;
            case vr::VREvent_OverlayShown: std::fprintf(stderr, "Overlay shown\n"); break;
            case vr::VREvent_OverlayHidden: std::fprintf(stderr, "Overlay hidden\n"); break;
            }
            return -1;
        };
        while (system.PollNextEvent(&event, sizeof(event)) || panel.poll(event)) {
            int result = process();
            if (result >= 0) return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    uint32_t w = edmo::width, h = edmo::height;
    if (argc > 1) {
        std::string_view arg(argv[1]);
        if (argc == 3 && arg == "--resolution") {
            std::string_view size(argv[2]);
            if (size == "640x480") w = 640;
            else if (size == "960x720") w = 960;
            else if (size == "1280x960") w = 1280;
            else if (size == "1920x1440") w = 1920;
            else w = 0;
            h = w*3/4;
        } else w = 0;
        if (!w) {
            std::fprintf(stderr, "Usage: edmo_openvr [--resolution 640x480|960x720|1280x960|1920x1440]\n");
            return argc == 2 && arg == "--help" ? 0 : 2;
        }
    }
    edmo::Pattern image(w,h);
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    vr::EVRInitError error{};
    auto* system = vr::VR_Init(&error, vr::VRApplication_Overlay);
    if (!system) {
        std::fprintf(stderr, "Start SteamVR first. VR_Init: %s\n",
                     vr::VR_GetVRInitErrorAsEnglishDescription(error));
        return 1;
    }
    auto* overlay = vr::VROverlay();
    int result = 1;
    if (overlay) result = run(*system, *overlay, image);
    else std::fprintf(stderr, "SteamVR IVROverlay unavailable\n");
    vr::VR_Shutdown();
    return result;
}
