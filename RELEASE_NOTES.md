## ModernOverlayVR v0.2.1

Download **ModernOverlayVR-v0.2.1.zip** and its **.sha256** file. Follow the [installation instructions](https://github.com/DbrStudio/ModernOverlayVR/blob/v0.2.1/README.md#requirements) for OpenXR, SteamVR or both.

- The installer now manages a dedicated renderer environment and verifies Qt offscreen rendering with EDMCModernOverlay before updating the plugin. This addresses the missing PySide6 import reported in [issue #1](https://github.com/DbrStudio/ModernOverlayVR/issues/1).
- Backend-specific package suggestions include GLFW for SteamVR. Both SDKs remain bundled.
- Renderer startup logs show the selected interpreter. EDMC settings report launch failures and exit status.

Close EDMC and Elite before updating. Repeat your previous backend and path options. If you created your own venv for v0.2.0, continue passing `--python /absolute/path/to/venv/bin/python`. Display settings are preserved.
