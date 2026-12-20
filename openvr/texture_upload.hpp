#pragma once
#include "frames.hpp"
#include "log.hpp"
#include <openvr.h>
#include <cstdlib>
#include <GLFW/glfw3.h>

namespace edmo {
// Keep the GL context and storage alive until after DestroyOverlay.
class TextureUpload {
    GLFWwindow* window{};
    GLuint texture{};
    uint32_t width_{}, height_{};

  public:
    TextureUpload() = default;
    TextureUpload(const TextureUpload&) = delete;
    TextureUpload& operator=(const TextureUpload&) = delete;
    ~TextureUpload() {
        if (texture) glDeleteTextures(1, &texture);
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
    }

    bool start() {
        glfwSetErrorCallback([](int, const char* message) { log("GLFW: %s", message); });
#ifdef GLFW_PLATFORM_X11
        if (glfwPlatformSupported(GLFW_PLATFORM_X11) && std::getenv("DISPLAY"))
            glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
        if (!glfwInit()) return false;
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        window = glfwCreateWindow(1, 1, "ModernOverlayVR", nullptr, nullptr);
        if (!window) return false;
        glfwMakeContextCurrent(window);
        if (glfwGetCurrentContext() != window) return false;
        log("OpenGL renderer: %s", glGetString(GL_RENDERER));
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return texture && glGetError() == GL_NO_ERROR;
    }

    template<class Overlay>
    vr::EVROverlayError submit(Overlay& api, vr::VROverlayHandle_t handle,
                               LivePixels& pixels, const DisplaySettings& d) {
        if (!width_) {
            // The renderer writes the top row first. OpenGL uses a bottom-left origin.
            const vr::VRTextureBounds_t bounds{0.f, 1.f, 1.f, 0.f};
            auto status = api.SetOverlayTextureBounds(handle, &bounds);
            if (status != vr::VROverlayError_None) return status;
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        if (width_ != d.w || height_ != d.h) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, d.w, d.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            width_ = d.w;
            height_ = d.h;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, d.w, d.h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        }
        if (auto error = glGetError()) {
            log("OpenGL upload failed: %#x", error);
            return vr::VROverlayError_InvalidTexture;
        }
        vr::Texture_t image{reinterpret_cast<void*>(uintptr_t(texture)), vr::TextureType_OpenGL, vr::ColorSpace_Gamma};
        auto result = api.SetOverlayTexture(handle, &image);
        glFlush();
        return result;
    }
};
} // namespace edmo
