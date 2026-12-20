#include "../openvr/panel.hpp"
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); std::abort(); } } while (0)

struct MockOverlay {
    using Error = vr::EVROverlayError;
    using Handle = vr::VROverlayHandle_t;
    int fail, calls = 0, destroyed = 0;
    edmo::Pattern& image;
    int uploads = 0, shows = 0, hides = 0;
    float expectedX = 0;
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
        CHECK(h == 42 && device == vr::k_unTrackedDeviceIndex_Hmd && pose->m[2][3] == -1 && pose->m[0][3] == expectedX);
        return step();
    }
    Error SetOverlayRaw(Handle h, void* data, unsigned w, unsigned height, unsigned bpp) {
        ++uploads;
        CHECK(h == 42 && data == image.pixels.data() && w == image.w && height == image.h && bpp == 4);
        return step();
    }
    Error HideOverlay(Handle h) { ++hides; CHECK(h == 42); return step(); }
    Error ShowOverlay(Handle h) { ++shows; CHECK(h == 42); return step(); }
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
                edmo::Panel panel(mock);
                edmo::DisplaySettings d{w, image.h};
                d.size = .54f;
                d.distance = 1;
                CHECK((panel.create() && panel.update({1,1}, image.pixels, d)) == (fail == 0));
                CHECK(mock.calls == (fail ? fail : 5));
                if (!fail) {
                    auto update = [&](edmo::FrameId id) { CHECK(panel.update(id, image.pixels, d)); };
                    update({1,1});
                    CHECK(mock.calls == 5);
                    mock.expectedX = d.x = .25f;
                    update({1,1});
                    CHECK(mock.calls == 7 && mock.uploads == 1);
                    update({1,2});
                    update({2,2});
                    CHECK(mock.uploads == 3 && mock.shows == 1);
                    d.enabled = false;
                    update({2,2});
                    update({});
                    CHECK(mock.hides == 1);
                    d.enabled = true;
                    update({2,2});
                    update({});
                    update({3,1});
                    CHECK(mock.hides == 2 && mock.shows == 3 && mock.uploads == 5);
                }
            }
            CHECK(mock.destroyed == (fail == 1 ? 0 : 1));
        }
    }
}
