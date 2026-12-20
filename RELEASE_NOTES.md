## SteamVR support for Elite Dangerous on Linux

This release adds an experimental native OpenVR overlay for SteamVR and fixes the missing `openxr_loader_negotiation.h` build error reported in [issue #1](https://github.com/DbrStudio/ModernOverlayVR/issues/1). Both VR SDK header sets are bundled.

### Steam Frame test

Download **ModernOverlayVR-v0.2.0.zip** and its **.sha256** file below. Follow the [Ubuntu 24.04 setup and test](https://github.com/DbrStudio/ModernOverlayVR/blob/v0.2.0/README.md#steam-frame-quick-start) in the README. Use `--backend openvr` for SteamVR. This build skips the OpenXR layer and Vulkan development dependency. Keep your working SteamVR launch options.

- EDMC starts and supervises the SteamVR helper. It shows the overlay only while SteamVR reports Elite as the active running scene.
- Choose head or room anchoring, flat or curved geometry, and adjust placement while playing.
- Install with `--backend both` to switch between SteamVR and OpenXR. OpenXR remains the default. The optional `--python` argument selects a host Python environment with PySide6.

The managed overlay, calibration grid and in-game HMD reset were tested on a Quest with SteamVR, Proton and Flatpak EDMC. Steam Frame hardware testing is still pending. Please share results in [issue #1](https://github.com/DbrStudio/ModernOverlayVR/issues/1).
