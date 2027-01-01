# ModernOverlayVR

ModernOverlayVR displays EDMCModernOverlay broadcasts inside Elite Dangerous in VR. It runs on **Linux only**.

The EDMC plugin starts a host renderer that receives ModernOverlay broadcasts and writes frames to shared memory. Choose the backend that matches how Elite launches.

| Game runtime | Install option | EDMC backend |
| --- | --- | --- |
| Native OpenXR, including WiVRn with OpenComposite | `--backend openxr` (default) | OpenXR |
| SteamVR with Elite using OpenVR | `--backend openvr` | SteamVR / OpenVR |
| Switch between both setups | `--backend both` | Select one before starting Elite |

See [Install](#install) for the EDMC integration. Selecting a backend controls the overlay only. It does not change Proton, the game runtime or headset configuration.

## Steam Frame quick start

For **Ubuntu 24.04 LTS** with Elite already working through SteamVR, use the OpenVR-only build. It needs no OpenXR SDK, OpenComposite, WiVRn, Monado or Vulkan development package. Steam Frame hardware testing is still pending. Please report results in [issue #1](https://github.com/DbrStudio/ModernOverlayVR/issues/1).

### 1. Prepare the host

Install and enable [EDMCModernOverlay 0.9.2](https://github.com/SweetJonnySauce/EDMCModernOverlay/releases/tag/0.9.2) in EDMC. Note the plugins directory shown in EDMC settings, then close EDMC and Elite. Run the following in a host terminal.

```sh
sudo apt update
sudo apt install build-essential cmake nlohmann-json3-dev python3-venv libgl1 libegl1 libxkbcommon0 libglib2.0-0 libdbus-1-3 libfontconfig1 fonts-dejavu-core libglfw3-dev libgl-dev unzip
```

### 2. Verify and install

Download `ModernOverlayVR-v0.2.1.zip` and `ModernOverlayVR-v0.2.1.zip.sha256` from the [v0.2.1 release](https://github.com/DbrStudio/ModernOverlayVR/releases/tag/v0.2.1) into the same directory. The checksum covers the named release asset. Run these commands there and proceed only if verification succeeds.

```sh
sha256sum -c ModernOverlayVR-v0.2.1.zip.sha256 &&
unzip ModernOverlayVR-v0.2.1.zip &&
cd ModernOverlayVR-v0.2.1
```

Replace the example path with the absolute **plugins directory**, keeping the quotes.

```sh
./install.sh --backend openvr --plugins "/absolute/path/to/plugins"
```

Run as your normal user. The installer builds the helper, sets up Python and renders a test image offscreen. Flatpak EDMC also needs [host access](#requirements).

### 3. Check both eyes in Elite

1. Start EDMC and check **ModernOverlay VR → Start VR overlay with EDMC** and **SteamVR / OpenVR**. Click **Apply**.
2. Start SteamVR and launch Elite in VR with your working Steam launch options. Leave out `elite-layer.sh`.
3. With Elite active in the headset, run `~/.local/share/ModernOverlayVR/overlay-test --ttl 120`. Expect one stable grid numbered 1–9 in both eyes. Try a head turn and Elite's HMD reset in **Room-locked** mode. The grid disappears after two minutes.

If the grid is missing, check `openvr.log` and `renderer.log` in the `edmo-vr` folder next to `plugins`. Look for `Scene: steam.app.359320 (Elite)`, `event=renderer_connected` and `Overlay shown`. When reporting an issue, include the GPU, driver, Proton version, EDMC installation type, any build errors and relevant log lines. Redact personal paths and identifiers.

## SteamVR with EDMC (experimental)

Start EDMC, enable **Start VR overlay with EDMC**, select **SteamVR / OpenVR** and click **Apply**.
Start SteamVR and launch Elite in VR without the OpenXR layer wrapper. EDMC checks its helper processes every ten seconds. The helper connects as a background application so it can wait for SteamVR without launching it. When SteamVR exits, EDMC retries while the backend is enabled.

Managed mode displays frames only when SteamVR reports the active scene as `steam.app.359320`. Unknown applications and other games hide the panel. Check `edmo-vr/openvr.log` for the detected scene, runtime and texture errors, and `edmo-vr/renderer.log` for the ModernOverlay connection. If the panel is transparent, try the calibration grid with `~/.local/share/ModernOverlayVR/overlay-test`. In room mode use **Recenter SteamVR panel** to align with the headset.

### Tested SteamVR setup

On a Quest with SteamVR and GE-Proton10-34, the managed helper detected Elite as `steam.app.359320`. The 1920×1440 calibration grid was stable in both eyes with room anchoring and a 70° arc. Elite's HMD reset moved the game and grid together.

For a switch from WiVRn, save your existing Steam launch options first. Omit the OpenXR wrapper, `PROTON_USE_EXTERNAL_VR` and the explicit OpenXR runtime import for this SteamVR setup. Keep any graphics or launcher options your system needs. These were the working options on the tested RTX 5070 system. The GPU and DLL overrides are specific to that machine.

```sh
DXVK_CONFIG="dxgi.maxDeviceMemory = 8192" __NV_PRIME_RENDER_OFFLOAD=1 __VK_LAYER_NV_optimus=NVIDIA_only STEAM_COMPAT_LAUNCHER_SERVICE=container-runtime WINEDLLOVERRIDES="d3d11=n,b" %command%
```

### Standalone SteamVR diagnostics

Stop the managed SteamVR helper before running a manual test. For a live manual test with both backends installed, select OpenXR in EDMC to keep the renderer running.

Start SteamVR and confirm that the headset tracks normally. Run the standalone test on the host.
It needs no EDMC, game, OpenComposite, launcher wrapper or change of default OpenXR runtime.
In standalone mode the panel is visible across SteamVR applications until you stop it with Ctrl+C.
The default mode displays a static test image. Use `--live` for renderer frames.

Build with CMake 3.18+, a C++17 compiler and development headers for nlohmann-json, OpenGL and GLFW 3.3+.
The [OpenVR loader](third_party/openvr/README.md) is built from bundled source.

```sh
cmake -S . -B build-vr -DEDMO_BUILD_OPENXR=OFF -DEDMO_BUILD_OPENVR=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-vr --parallel
./build-vr/edmo_openvr
```

Look for a translucent band reading **EDMO VR ONLINE** slightly below center in both eyes.
It should follow your head. The top corners are red and green, the bottom corners blue and white.
To test larger raw uploads, stop the panel and run `./build-vr/edmo_openvr --resolution 1280x960`.
Other sizes are 640x480, 960x720 and 1920x1440. Each run submits a single image.
Record the requested size, any terminal errors and what is visible in the headset.
An accepted ShowOverlay call alone does not confirm that the image was displayed.

### Live frames in SteamVR

Start EDMC with ModernOverlayVR and EDMCModernOverlay enabled. Run the overlay on the host
with the absolute path to the `edmo-vr` directory alongside `plugins`. For Flatpak EDMC use

```sh
./build-vr/edmo_openvr --live "$HOME/.var/app/io.edcd.EDMarketConnector/data/EDMarketConnector/edmo-vr"
```

Live mode uses a hidden GLFW window and updates a reusable OpenGL texture on the SteamVR GPU.
The overlay waits for the renderer. It can be transparent until a broadcast arrives.
It reads `display.json` and `frame-<resolution>.shm`, defaulting to 1280x960 without settings.
Changes to width, distance and X/Y take effect even with a still image.
Disabling the display or stopping the renderer hides the panel until enabled and online again.

**Head-locked** follows the headset. **Room-locked** starts at SteamVR's seated origin.
Both support flat and curved panels. Width is the arc length on a curved panel.
The distance setting places the center of the panel. Positive X moves it right and positive Y moves it up.

To recenter only the room panel, face the desired direction and run the `kill -USR1 PID`
command printed by the live process in another terminal. Use the current process ID.
This places the panel relative to your current eye position and horizontal heading,
preserving the configured offsets. Looking vertically or losing tracking prevents recentering.
The adjustment lasts until the overlay exits or SteamVR reports a tracking origin reset.
It leaves SteamVR calibration unchanged. When Elite's HMD reset updates SteamVR's seated origin, the room panel follows the game. If your runtime keeps the reset internal, use the panel recenter control instead.

The standalone `--live` mode bypasses the Elite filter. Stop it with Ctrl+C before starting another game.

To test without EDMC, use the Qt demo in a separate directory. Run the last command
in another terminal with the directory printed by the first terminal.

```sh
dir=$(mktemp -d)
echo "$dir"
EDMO_RESOLUTION=1280x960 EDMO_XR_CHANNEL="$dir/frame-1280x960.shm" python3 renderer/demo.py
# Second terminal, replacing the example path
./build-vr/edmo_openvr --live /tmp/example
```

## Requirements

- **SteamVR** requires Elite using OpenVR and development files for GLFW 3.3+ and OpenGL.
- **OpenXR** requires Elite Dangerous running in VR through a native Linux OpenXR loader, for example via OpenComposite, with a working OpenXR runtime such as WiVRn.
- EDMC and [EDMCModernOverlay 0.9.2](https://github.com/SweetJonnySauce/EDMCModernOverlay/releases/tag/0.9.2). Enable EDMCModernOverlay in the same EDMC plugins directory as ModernOverlayVR. The renderer imports Python modules from that installation.
- CMake 3.18 or newer, a C++17 compiler and nlohmann-json development headers. The OpenXR layer also needs Vulkan development files.
- Host Python 3 with venv and ensurepip. The first managed install needs access to PyPI or a local wheel directory via `PIP_FIND_LINKS`.
- For Flatpak EDMC, permission to launch the renderer on the host via `flatpak-spawn --host` (access to the `org.freedesktop.Flatpak` session-bus service). The host interpreter must be able to read the plugin directory and write to the adjacent `edmo-vr` directory.

The required OpenXR headers, including `openxr_loader_negotiation.h`, are bundled from [Khronos OpenXR-SDK 1.1.43](third_party/openxr/README.md). Neither backend needs a system VR SDK. The OpenVR loader is built from bundled source. The OpenXR backend still needs a working OpenXR loader and runtime.

### Host packages

Run the common command for your distribution and the command for each selected backend. Only the package manager needs elevated privileges. The installer prints suggestions if checks fail.

```sh
# Ubuntu 24.04 / Debian
sudo apt install build-essential cmake nlohmann-json3-dev python3-venv libgl1 libegl1 libxkbcommon0 libglib2.0-0 libdbus-1-3 libfontconfig1 fonts-dejavu-core unzip
sudo apt install libvulkan-dev           # OpenXR
sudo apt install libglfw3-dev libgl-dev  # OpenVR

# Arch Linux
sudo pacman -S --needed base-devel cmake nlohmann-json python libglvnd libxkbcommon glib2 dbus fontconfig ttf-dejavu unzip
sudo pacman -S --needed vulkan-headers vulkan-icd-loader  # OpenXR
sudo pacman -S --needed glfw                              # OpenVR

# Fedora
sudo dnf install gcc-c++ make cmake json-devel python3 python3-pip libglvnd-glx libglvnd-egl libxkbcommon glib2 dbus-libs fontconfig dejavu-sans-fonts unzip
sudo dnf install vulkan-headers vulkan-loader-devel  # OpenXR
sudo dnf install glfw-devel libglvnd-devel           # OpenVR
```

## Install

Install and enable EDMCModernOverlay first. Close EDMC and Elite, then run one command from the extracted ZIP or checkout.

```sh
./install.sh --edmc native
./install.sh --edmc flatpak --backend both
./install.sh --edmc native --backend openvr
./install.sh --prefix "/absolute/install directory" --plugins "/absolute/EDMC/plugins"
```

The default prefix is $XDG_DATA_HOME/ModernOverlayVR (normally ~/.local/share/ModernOverlayVR). With no arguments the installer selects the existing Flatpak plugins directory if present, otherwise the native XDG data directory. If both exist, choose explicitly. For a custom EDMC setup, use the plugins directory shown in EDMC settings. Repeat the backend and any custom Python options when updating. A dual installation defaults to OpenXR and remembers the selection in `edmo-vr/backend` separately from display settings. Display settings and frame files live in edmo-vr alongside the plugins directory.

### Renderer Python and upgrades

The installer creates `<prefix>/venv` and installs the pinned PySide6 Essentials and Shiboken wheels from `requirements.txt`. It reuses matching environments offline. EDMCModernOverlay 0.9.2 supplies the legacy processor, store, vector renderer and viewport helpers. Those imports need only the Python standard library. The installer checks shared libraries and renders text and vectors with the selected interpreter before replacing files. No running EDMC session or headset is needed.

For a self-managed environment, append `--python /absolute/path/to/venv/bin/python` on every install. This skips all Python package installation. If you manually created `<prefix>/venv` for v0.2.0, keep using that option. The installer leaves unmarked environments alone.

If the renderer exits, check `edmo-vr/renderer.log` next to `plugins` for the interpreter, import traceback or Qt startup error. To repeat the test from the extracted directory, substitute your EDMC plugins path and selected Python below.

```sh
EDMO_PLUGINS="/absolute/path/to/plugins" ~/.local/share/ModernOverlayVR/venv/bin/python -E -B renderer/modern.py --smoke-test
```

A successful `overlay-test` response confirms that the broadcaster accepted the payload. Check the renderer log for a connection and verify the image in the headset separately.

## Launch with OpenXR

Start EDMC and enable **Start VR overlay with EDMC** in **ModernOverlay VR** preferences. For OpenXR, choose **Room-locked** to use Elite’s HMD recenter binding. Adjust position, distance, width and arc angle with the sliders or enter precise values directly. Click **Apply** to update the display while Elite is running. Enable **Live preview while moving sliders** to apply slider movements automatically, up to five updates per second. Typed edits still use **Apply**.

**Steam:** Keep the environment assignments from your working VR launch configuration. Insert the installed wrapper immediately before %command%. For example, replacing the path with your actual absolute path:

```sh
PROTON_USE_EXTERNAL_VR=1 PRESSURE_VESSEL_IMPORT_OPENXR_1_RUNTIMES=1 "/absolute/install directory/elite-layer.sh" live %command%
```

**Heroic:** In the game's advanced settings, set the wrapper executable to the installed elite-layer.sh using its absolute path. Leave wrapper arguments empty for live mode. Keep the Wine/Proton and external VR settings that already launch Elite in VR. For sandboxed launchers, grant read access to the install directory and EDMC's edmo-vr directory at their original host paths.

The wrapper accepts an optional live, panel (static test panel), or trace mode followed by the original command and arguments. It activates the layer for that invocation without inspecting any app ID or Wine prefix. Layer diagnostics go to stderr by default. Set EDMO_XR_LOG to an absolute writable file to capture them.

## Check the overlay in VR

With EDMC running and Elite open in VR, run the installed calibration tool. Only OpenXR uses the wrapper in live mode. For the default install location, run

```sh
~/.local/share/ModernOverlayVR/overlay-test --ttl 120
```

If you used a custom prefix or XDG data directory, run `overlay-test` from that installation. It reads the ModernOverlay port from the EDMC plugins directory selected at install time.

Look for nine numbered blocks in a 3×3 grid. While they are visible, open EDMC’s **ModernOverlay VR** preferences, increase **Horizontal offset (m)** by 0.2 and click **Apply**. The grid should move sideways in the headset while Elite keeps running. Restore the previous value and click **Apply** again. The blocks expire after 120 seconds in this example; running the command again refreshes them.

To send a single custom JSON primitive:

```sh
~/.local/share/ModernOverlayVR/overlay-test --ttl 30 '{"id":"vr-check","type":"message","text":"VR check","x":592,"y":452,"color":"#39c5bb"}'
```

The default TTL is 60 seconds. A primitive’s own `ttl` takes precedence over `--ttl`.

Live tests used Steam, Proton and Flatpak EDMC with SteamVR (OpenVR) and with OpenComposite and WiVRn (OpenXR). Native EDMC path selection has been tested with a temporary installation. Heroic still needs an in-game check.

## Uninstall

Close Elite and EDMC. Remove the ModernOverlayVR wrapper from your Steam launch options or Heroic wrapper settings before launching Elite again. From the checkout, run:

```sh
./uninstall.sh
# If you installed to a custom prefix
./uninstall.sh --prefix "/absolute/install directory"
```

The script uses the plugin path recorded in the selected installation prefix, including native EDMC, Flatpak, and custom paths. It removes the installed layer, SteamVR helper, launcher wrapper, calibration tool, plugin files and installer-managed venv. User-managed Python environments are preserved. EDMCModernOverlay, other plugins, and the `edmo-vr` directory (including display settings and renderer logs) are preserved. Installations made before `plugins-path` was recorded need to be updated with the original installer options before using this script.

## Build and test

For both backends, add `-DEDMO_BUILD_OPENVR=ON` to the configure command. The OpenGL texture test needs a display. Run `EDMO_SOURCE=/absolute/path/to/EDMCModernOverlay sh tests/install.sh` to check all three installer modes, wrapper selection and removal in temporary directories.

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

To build and test just the shared frame reader without Vulkan, OpenXR or Qt, configure with `cmake -S . -B build-common -DEDMO_BUILD_OPENXR=OFF` and use `build-common` in the build and test commands above. Python 3 is required for tests.

OpenXR integration tests are registered when CMake finds the loader library or you supply `-DEDMO_TEST_LOADER=/absolute/path/to/loader.so`. The live tests also need PySide6 in the test interpreter. Vulkan-dependent loader tests skip when no compatible device is available. To exercise the optional PlanetPOI broadcast replay with both plugins installed, set EDMO_PLUGINS to the absolute EDMC plugins directory and run python3 tests/modern_replay.py.
