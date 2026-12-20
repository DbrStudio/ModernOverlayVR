#include "../openvr/panel.hpp"
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); std::abort(); } } while (0)

struct MockOverlay {
    using Error = vr::EVROverlayError;
    using Handle = vr::VROverlayHandle_t;
    int fail, calls = 0, destroyed = 0;
    edmo::Pattern& image;
    Error step() { return ++calls == fail ? vr::VROverlayError_RequestFailed : vr::VROverlayError_None; }
    const char* GetOverlayErrorNameFromEnum(Error) { return "mock error"; }
    Error CreateOverlay(const char*, const char*, Handle* out) {
        *out = 42;
        return step();
    }
    Error SetOverlayWidthInMeters(Handle h, float width) {
        CHECK(h == 42 && width == 0.54f);
        return step();
    }
    Error SetOverlayTransformTrackedDeviceRelative(Handle h, unsigned device, const vr::HmdMatrix34_t* pose) {
        CHECK(h == 42 && device == vr::k_unTrackedDeviceIndex_Hmd && pose->m[2][3] == -1);
        return step();
    }
    Error SetOverlayRaw(Handle h, void* data, unsigned w, unsigned height, unsigned bpp) {
        CHECK(h == 42 && data == image.pixels.data() && w == image.w && height == image.h && bpp == 4);
        return step();
    }
    Error ShowOverlay(Handle h) { CHECK(h == 42); return step(); }
    Error DestroyOverlay(Handle h) { CHECK(h == 42); ++destroyed; return vr::VROverlayError_None; }
};

int main() {
    for (unsigned w : {192, 640, 960, 1280, 1920}) {
        edmo::Pattern image(w, w == 192 ? 32 : w*3/4);
        CHECK(image.pixels.front() == 0xff0000ff && image.pixels[w-1] == 0xff00ff00);
        CHECK(image.pixels[w*(image.h-1)] == 0xffff0000 && image.pixels.back() == 0xffffffff);
        for (int fail = 0; fail <= 5; ++fail) {
            MockOverlay mock{fail, 0, 0, image};
            {
                edmo::TestPanel panel(mock);
                CHECK(panel.show(image) == (fail == 0));
            }
            CHECK(mock.calls == (fail ? fail : 5));
            CHECK(mock.destroyed == (fail == 1 ? 0 : 1));
        }
    }
}
