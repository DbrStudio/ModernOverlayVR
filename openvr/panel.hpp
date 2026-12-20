#pragma once
#include "frames.hpp"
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

struct RawUpload {
    template<class Overlay>
    vr::EVROverlayError submit(Overlay& api, vr::VROverlayHandle_t handle,
                               LivePixels& pixels, const DisplaySettings& d) {
        return api.SetOverlayRaw(handle, pixels.data(), d.w, d.h, 4);
    }
};

template<class Overlay, class Upload = RawUpload>
class Panel {
    Overlay& api;
    Upload upload;
    vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;

    FrameId uploaded{};
    DisplaySettings applied{};
    bool visible{};

    bool check(const char* operation, vr::EVROverlayError error) {
        if (error == vr::VROverlayError_None) return true;
        std::fprintf(stderr, "%s: %s (%d)\n", operation,
                     api.GetOverlayErrorNameFromEnum(error), int(error));
        return false;
    }

  public:
    explicit Panel(Overlay& overlay) : api(overlay) {}
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;
    ~Panel() {
        if (handle != vr::k_ulOverlayHandleInvalid)
            check("DestroyOverlay", api.DestroyOverlay(handle));
    }

    Upload& uploader() { return upload; }

    bool create() {
        vr::VROverlayHandle_t created{};
        if (!check("CreateOverlay", api.CreateOverlay("org.edmo.modernoverlayvr.panel",
                                                     "ModernOverlayVR", &created)))
            return false;
        handle = created;
        return true;
    }

    bool update(FrameId id, LivePixels& pixels, const DisplaySettings& d) {
        if (!d.enabled || !id.sequence) {
            if (visible && !check("HideOverlay", api.HideOverlay(handle))) return false;
            visible = false;
            return true;
        }
        if (!d.w || !d.h || pixels.size() != size_t(d.w)*d.h) return false;
        if (!visible || !(applied == d)) {
            const vr::HmdMatrix34_t pose{{{1,0,0,d.x}, {0,1,0,d.y}, {0,0,1,-d.distance}}};
            if (!check("SetOverlayWidthInMeters", api.SetOverlayWidthInMeters(handle, d.size)) ||
                !check("SetOverlayTransformTrackedDeviceRelative",
                       api.SetOverlayTransformTrackedDeviceRelative(handle, vr::k_unTrackedDeviceIndex_Hmd, &pose)))
                return false;
        }
        if (!visible || !(uploaded == id) || applied.w != d.w || applied.h != d.h) {
            if (!check("Overlay upload", upload.submit(api, handle, pixels, d)))
                return false;
            uploaded = id;
        }
        applied = d;
        if (!visible && !check("ShowOverlay", api.ShowOverlay(handle))) return false;
        visible = true;
        return true;
    }

    bool poll(vr::VREvent_t& event) {
        return api.PollNextOverlayEvent(handle, &event, sizeof(event));
    }
};
} // namespace edmo
