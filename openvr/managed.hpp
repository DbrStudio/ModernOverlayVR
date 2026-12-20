#pragma once
#include <openvr.h>
#include <poll.h>
#include <cerrno>
#include <unistd.h>
#include <string_view>

namespace edmo {
// Steam's application manifest identifies Elite independently of Proton's PID.
template<class Applications>
bool eliteScene(Applications& apps, char (&key)[vr::k_unMaxApplicationKeyLength]) {
    key[0] = 0;
    const auto pid = apps.GetCurrentSceneProcessId();
    if (!pid || apps.GetApplicationKeyByProcessId(pid, key, sizeof(key)) != vr::VRApplicationError_None) {
        key[0] = 0;
        return false;
    }
    key[sizeof(key)-1] = 0;
    return std::string_view(key) == "steam.app.359320" &&
           apps.GetSceneApplicationState() == vr::EVRSceneApplicationState_Running;
}

// EDMC owns the write end even when flatpak-spawn forwards the pipe.
inline bool parentAlive(int fd, bool& recenter) {
    pollfd input{fd, POLLIN, 0};
    const int ready = poll(&input, 1, 0);
    if (ready <= 0) return ready == 0 || errno == EINTR;
    if (input.revents & (POLLERR | POLLHUP | POLLNVAL)) return false;
    char buffer[64];
    const auto count = read(fd, buffer, sizeof(buffer));
    if (count < 0) return errno == EINTR || errno == EAGAIN;
    if (!count) return false;
    recenter = std::string_view(buffer, count).find('r') != std::string_view::npos;
    return true;
}
} // namespace edmo
