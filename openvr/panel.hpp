#pragma once
#include "texture.hpp"
#include <openvr.h>
#include <cstdio>

namespace edmo {
struct Pattern {
    uint32_t w, h;
    LivePixels pixels;

    Pattern(uint32_t w, uint32_t h) : w(w), h(h), pixels(w*h) {
        const auto label = testTexture(false);
        // Keep the 6:1 label centered in the 4:3 upload probes.
        const auto top = (h - w * height / width) / 2;
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                auto& p = pixels[y*w+x];
                if (y >= top && (y-top)*width/w < height)
                    p = label[((y-top)*width/w)*width + x*width/w];
                if (x < w/20 && y < h/12) p = 0xff0000ff; // red
                if (x >= w-w/20 && y < h/12) p = 0xff00ff00; // green
                if (x < w/20 && y >= h-h/12) p = 0xffff0000; // blue
                if (x >= w-w/20 && y >= h-h/12) p = 0xffffffff;
            }
        }
    }
};

template<class Overlay>
class TestPanel {
    Overlay& api;
    vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;

    bool check(const char* operation, vr::EVROverlayError error) {
        if (error == vr::VROverlayError_None) return true;
        std::fprintf(stderr, "%s: %s (%d)\n", operation,
                     api.GetOverlayErrorNameFromEnum(error), int(error));
        return false;
    }

  public:
    explicit TestPanel(Overlay& overlay) : api(overlay) {}
    TestPanel(const TestPanel&) = delete;
    TestPanel& operator=(const TestPanel&) = delete;
    ~TestPanel() {
        if (handle != vr::k_ulOverlayHandleInvalid)
            check("DestroyOverlay", api.DestroyOverlay(handle));
    }

    bool show(Pattern& image) {
        vr::VROverlayHandle_t created{};
        if (!check("CreateOverlay", api.CreateOverlay("org.edmo.modernoverlayvr.panel",
                                                     "ModernOverlayVR test", &created)))
            return false;
        handle = created;
        const vr::HmdMatrix34_t pose{{{1,0,0,0}, {0,1,0,-0.16f}, {0,0,1,-1}}};
        return check("SetOverlayWidthInMeters", api.SetOverlayWidthInMeters(handle, 0.54f)) &&
               check("SetOverlayTransformTrackedDeviceRelative",
                     api.SetOverlayTransformTrackedDeviceRelative(handle, vr::k_unTrackedDeviceIndex_Hmd, &pose)) &&
               check("SetOverlayRaw", api.SetOverlayRaw(handle, image.pixels.data(), image.w, image.h, 4)) &&
               check("ShowOverlay", api.ShowOverlay(handle));
    }

    bool poll(vr::VREvent_t& event) {
        return api.PollNextOverlayEvent(handle, &event, sizeof(event));
    }
};
} // namespace edmo
