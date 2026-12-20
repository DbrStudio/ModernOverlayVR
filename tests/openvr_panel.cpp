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
    float curvature{};
    vr::HmdMatrix34_t absolute{};
    int roomUpdates{}, headUpdates{};
    Error SetOverlayCurvature(Handle h, float value) {
        CHECK(h == 42);
        curvature = value;
        return step();
    }
    Error SetOverlayTransformAbsolute(Handle h, vr::ETrackingUniverseOrigin origin, const vr::HmdMatrix34_t* pose) {
        CHECK(h == 42 && origin == vr::TrackingUniverseSeated);
        absolute = *pose;
        ++roomUpdates;
        return step();
    }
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
        ++headUpdates;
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

void placement() {
    edmo::Pattern image(192, 32);
    MockOverlay mock{0, 0, 0, image};
    edmo::Panel panel(mock);
    CHECK(panel.create());
    edmo::DisplaySettings d{image.w, image.h};
    d.room = true;
    d.distance = 1;
    d.size = .54f;
    d.y = -.25f;
    auto update = [&] { CHECK(panel.update({1,1}, image.pixels, d)); };
    update();
    auto& m = mock.absolute.m;
    CHECK(mock.roomUpdates == 1 && mock.curvature == 0 && m[2][3] == -1);
    d.curved = true;
    d.x = .2f;
    update();
    CHECK(mock.curvature == 70.f/360 && m[0][3] == .2f && m[2][3] == -1);
    d.arc = 180;
    update();
    CHECK(mock.curvature == .5f && m[2][3] == -1);

    // Left turn with pitch. Recenter uses horizontal yaw and eye position.
    vr::TrackedDevicePose_t hmd{};
    hmd.bDeviceIsConnected = hmd.bPoseIsValid = true;
    hmd.mDeviceToAbsoluteTracking = {{{0,.6f,.8f,1}, {0,.8f,-.6f,2}, {-1,0,0,3}}};
    CHECK(panel.recenter(hmd));
    update();
    CHECK(m[0][2] == 1 && m[1][1] == 1 && m[2][0] == -1);
    CHECK(m[0][3] == 0 && m[1][3] == 1.75f && m[2][3] == 2.8f);
    hmd.bPoseIsValid = false;
    CHECK(!panel.recenter(hmd));
    hmd.bPoseIsValid = true;
    hmd.mDeviceToAbsoluteTracking.m[0][2] = 0;
    CHECK(!panel.recenter(hmd));
    update();
    CHECK(mock.roomUpdates == 4);
    d.room = d.curved = false;
    mock.expectedX = d.x;
    update();
    CHECK(mock.headUpdates == 1 && mock.curvature == 0);
    d.room = true;
    update();
    CHECK(m[0][2] == 1);
    panel.resetOrigin();
    update();
    CHECK(m[0][2] == 0 && m[0][3] == .2f && m[2][3] == -1);
    CHECK(mock.uploads == 1 && mock.shows == 1 && mock.hides == 0);
}

int main() {
    placement();
    for (unsigned w : {192, 640, 960, 1280, 1920}) {
        edmo::Pattern image(w, w == 192 ? 32 : w*3/4);
        CHECK(image.pixels.front() == 0xff0000ff && image.pixels[w-1] == 0xff00ff00);
        CHECK(image.pixels[w*(image.h-1)] == 0xffff0000 && image.pixels.back() == 0xffffffff);
        for (int fail = 0; fail <= 6; ++fail) {
            MockOverlay mock{fail, 0, 0, image};
            {
                edmo::Panel panel(mock);
                edmo::DisplaySettings d{w, image.h};
                d.size = .54f;
                d.distance = 1;
                CHECK((panel.create() && panel.update({1,1}, image.pixels, d)) == (fail == 0));
                CHECK(mock.calls == (fail ? fail : 6));
                if (!fail) {
                    auto update = [&](edmo::FrameId id) { CHECK(panel.update(id, image.pixels, d)); };
                    update({1,1});
                    CHECK(mock.calls == 6);
                    mock.expectedX = d.x = .25f;
                    update({1,1});
                    CHECK(mock.calls == 9 && mock.uploads == 1);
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
