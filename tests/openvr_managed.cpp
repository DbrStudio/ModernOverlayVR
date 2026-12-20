#include "../openvr/managed.hpp"
#include <cstdio>
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); std::abort(); } } while (0)

struct Applications {
    uint32_t pid{};
    vr::EVRSceneApplicationState state = vr::EVRSceneApplicationState_Starting;
    auto GetSceneApplicationState() { return state; }
    const char* key = "steam.app.359320";
    uint32_t GetCurrentSceneProcessId() { return pid; }
    vr::EVRApplicationError GetApplicationKeyByProcessId(uint32_t id, char* out, uint32_t size) {
        CHECK(id && id == pid);
        if (!key) return vr::VRApplicationError_UnknownApplication;
        std::snprintf(out, size, "%s", key);
        return vr::VRApplicationError_None;
    }
};

int main() {
    Applications apps;
    char key[vr::k_unMaxApplicationKeyLength]{};
    CHECK(!edmo::eliteScene(apps, key));
    apps.pid = 42;
    CHECK(!edmo::eliteScene(apps, key));
    apps.state = vr::EVRSceneApplicationState_Running;
    CHECK(edmo::eliteScene(apps, key));
    apps.key = nullptr;
    CHECK(!edmo::eliteScene(apps, key) && !key[0]);
    apps.key = "steam.app.3593201";
    CHECK(!edmo::eliteScene(apps, key));
    apps.key = "steam.app.359320";
    CHECK(edmo::eliteScene(apps, key));
    apps.pid = 0;
    CHECK(!edmo::eliteScene(apps, key));

    int fds[2];
    CHECK(pipe(fds) == 0);
    bool recenter = false;
    CHECK(edmo::parentAlive(fds[0], recenter) && !recenter);
    CHECK(write(fds[1], "r", 1) == 1);
    CHECK(edmo::parentAlive(fds[0], recenter) && recenter);
    close(fds[1]);
    CHECK(!edmo::parentAlive(fds[0], recenter));
    close(fds[0]);
}
