#include "../openvr/texture_upload.hpp"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); std::abort(); } } while (0)

void edmo::log(const char*, ...) noexcept {}

struct Overlay {
    GLuint texture{};
    bool flipped{};
    vr::EVROverlayError SetOverlayTextureBounds(vr::VROverlayHandle_t, const vr::VRTextureBounds_t* b) {
        flipped = b->uMin == 0 && b->uMax == 1 && b->vMin == 1 && b->vMax == 0;
        return vr::VROverlayError_None;
    }
    vr::EVROverlayError SetOverlayTexture(vr::VROverlayHandle_t, const vr::Texture_t* t) {
        CHECK(flipped && t->eType == vr::TextureType_OpenGL && t->eColorSpace == vr::ColorSpace_Gamma);
        auto name = GLuint(reinterpret_cast<uintptr_t>(t->handle));
        CHECK(glIsTexture(name) && (!texture || texture == name));
        texture = name;
        return vr::VROverlayError_None;
    }
};

int main() {
    if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY")) return 77;
    edmo::TextureUpload upload;
    CHECK(upload.start());
    Overlay overlay;
    for (unsigned w : {640, 960, 1280, 1920, 640}) {
        edmo::DisplaySettings d{w, w*3/4};
        edmo::LivePixels pixels(d.w*d.h), result(pixels.size());
        for (auto color : {0xff010203u, 0x80334455u}) {
            pixels.front() = color;
            pixels.back() = ~color;
            CHECK(upload.submit(overlay, 42, pixels, d) == vr::VROverlayError_None);
            glBindTexture(GL_TEXTURE_2D, overlay.texture);
            GLint width{}, height{};
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
            CHECK(width == int(d.w) && height == int(d.h));
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, result.data());
            CHECK(glGetError() == GL_NO_ERROR && result == pixels);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
}
