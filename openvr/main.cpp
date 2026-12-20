#include "panel.hpp"
#include "managed.hpp"
#include "texture_upload.hpp"
#include <type_traits>
#include "log.hpp"
#include <chrono>
#include <cstdarg>
#include <cstdlib>
#include <string>
#include <csignal>
#include <thread>
#include <unistd.h>

void edmo::log(const char* format, ...) noexcept {
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
    std::fputc('\n', stderr);
}

namespace {
volatile std::sig_atomic_t stopped = 0;
volatile std::sig_atomic_t recenterRequested = 0;
void requestRecenter(int) { recenterRequested = 1; }
void stop(int) { stopped = 1; }

template<class Upload>
int run(vr::IVRSystem& system, vr::IVROverlay& overlay, bool live, uint32_t w, uint32_t h,
        vr::IVRApplications* apps = nullptr) {
    edmo::Panel<vr::IVROverlay, Upload> panel(overlay);
    bool graphicsReady = false;
    if (!panel.create()) return 1;
    edmo::FrameReader reader;
    edmo::DisplaySettings display{w,h};
    edmo::FrameId id{};
    edmo::LivePixels pixels;
    if (live) {
        if (!reader.start(display)) return 1;
        edmo::log("Waiting for renderer. Recenter room panel with: kill -USR1 %d. Ctrl+C to exit.", getpid());
    } else {
        edmo::Pattern image(w,h);
        display.size = .54f;
        display.distance = 1;
        display.y = -.16f;
        if (!panel.update({1,1}, image.pixels, display)) return 1;
        edmo::log("OpenVR panel %ux%u. Press Ctrl+C to exit.", w, h);
    }
    bool waitingForImage = true;
    bool allowed = !apps;
    std::string lastScene;
    auto nextCheck = std::chrono::steady_clock::time_point::min();
    while (!stopped) {
        if (apps) {
            bool request = false;
            if (!edmo::parentAlive(STDIN_FILENO, request)) return 0;
            if (request) recenterRequested = 1;
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextCheck) {
                nextCheck = now + std::chrono::milliseconds(100);
                char key[vr::k_unMaxApplicationKeyLength]{};
                const bool wasAllowed = allowed;
                allowed = edmo::eliteScene(*apps, key);
                const char* scene = *key ? key : "(none or unknown)";
                if (scene != lastScene || allowed != wasAllowed) {
                    edmo::log("Scene: %s (%s)", scene, allowed ? "Elite" : "hidden");
                    lastScene = scene;
                }
            }
        }
        if (live) {
            const auto previous = display;
            reader.latest(id, pixels, display);
            if (previous.w != display.w || previous.h != display.h || !id.sequence)
                waitingForImage = true;
            if (!(previous == display))
                edmo::log("Display %ux%u enabled=%d width=%.2f distance=%.2f x=%.2f y=%.2f anchor=%s arc=%.1f",
                          display.w, display.h, display.enabled, display.size, display.distance, display.x, display.y,
                          display.room ? "room" : "head", display.curved ? display.arc : 0.f);
            if (recenterRequested) {
                recenterRequested = 0;
                if (display.room) {
                    vr::TrackedDevicePose_t hmd{};
                    system.GetDeviceToAbsoluteTrackingPose(vr::TrackingUniverseSeated, 0, &hmd, 1);
                    edmo::log("%s", panel.recenter(hmd) ? "Room panel recentered" :
                                                         "Recenter ignored: no valid horizontal HMD pose");
                } else edmo::log("Recenter ignored in head-locked mode");
            }
            // Leave GPU resources available while SteamVR and Elite start.
            if constexpr (std::is_same_v<Upload, edmo::TextureUpload>) {
                if (allowed && id.sequence && !graphicsReady) {
                    if (!panel.uploader().start()) return 1;
                    graphicsReady = true;
                }
            }
            if (!panel.update(allowed ? id : edmo::FrameId{}, pixels, display)) return 1;
        }
        if (graphicsReady) glfwPollEvents();
        vr::VREvent_t event{};
        auto process = [&]() {
            switch (event.eventType) {
            case vr::VREvent_SeatedZeroPoseReset:
            case vr::VREvent_StandingZeroPoseReset:
            case vr::VREvent_ChaperoneUniverseHasChanged:
                panel.resetOrigin();
                edmo::log("Using updated SteamVR seated origin");
                break;
            case vr::VREvent_Quit:
                system.AcknowledgeQuit_Exiting();
                return 0;
            case vr::VREvent_DriverRequestedQuit: return 0;
            case vr::VREvent_ImageFailed:
                std::fprintf(stderr, "SteamVR failed to load the image\n");
                return 1;
            case vr::VREvent_ImageLoaded:
                if (waitingForImage) edmo::log("Image loaded");
                waitingForImage = false;
                break;
            case vr::VREvent_OverlayShown: std::fprintf(stderr, "Overlay shown\n"); break;
            case vr::VREvent_OverlayHidden: std::fprintf(stderr, "Overlay hidden\n"); break;
            }
            return -1;
        };
        while (system.PollNextEvent(&event, sizeof(event)) || panel.poll(event)) {
            int result = process();
            if (result >= 0) return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(live ? 16 : 50));
    }
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    uint32_t w = edmo::width, h = edmo::height;
    const bool managed = argc == 3 && std::string_view(argv[1]) == "--managed";
    const bool live = managed || (argc == 3 && std::string_view(argv[1]) == "--live");
    if (live) {
        std::string dir(argv[2]);
        if (dir.empty() || dir.front() != '/' ||
            setenv("EDMO_XR_CHANNEL", (dir + "/frame-1280x960.shm").c_str(), 1) ||
            setenv("EDMO_DISPLAY_FILE", (dir + "/display.json").c_str(), 1)) {
            edmo::log("Live mode requires an absolute path to the edmo-vr directory");
            return 2;
        }
        w = edmo::liveWidth;
        h = edmo::liveHeight;
    } else if (argc > 1) {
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
            std::fprintf(stderr, "Usage: edmo_openvr [--live DIR | --managed DIR | --resolution 640x480|960x720|1280x960|1920x1440]\n");
            return argc == 2 && arg == "--help" ? 0 : 2;
        }
    }
    if (live) std::signal(SIGUSR1, requestRecenter);
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    vr::EVRInitError error{};
    auto* system = vr::VR_Init(&error, managed ? vr::VRApplication_Background : vr::VRApplication_Overlay);
    if (!system) {
        std::fprintf(stderr, "Start SteamVR first. VR_Init: %s\n",
                     vr::VR_GetVRInitErrorAsEnglishDescription(error));
        return 1;
    }
    auto* overlay = vr::VROverlay();
    int result = 1;
    auto* apps = managed ? vr::VRApplications() : nullptr;
    if (managed && !apps) edmo::log("SteamVR IVRApplications unavailable, refusing unfiltered overlay");
    else if (overlay && live) result = run<edmo::TextureUpload>(*system, *overlay, true, w, h, apps);
    else if (overlay) result = run<edmo::RawUpload>(*system, *overlay, false, w, h);
    else std::fprintf(stderr, "SteamVR IVROverlay unavailable\n");
    vr::VR_Shutdown();
    return result;
}
