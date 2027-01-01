"""EDMC lifecycle with a simulated Tk timer and child processes."""
import json
from pathlib import Path
import sys
import tempfile
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "edmc"))
with patch.dict(sys.modules, {"myNotebook": Mock(), "tkinter": Mock()}):
    import load as plugin


def spawn(*args, **kwargs):
    child = Mock()
    child.poll.return_value = None
    return child


def select(backend, enabled=True):
    values = dict(plugin.settings, backend=plugin.BACKENDS[backend], enabled=enabled)
    plugin.fields = {key: Mock() for key in values}
    for key, value in values.items():
        plugin.fields[key].get.return_value = value
    plugin.apply_settings()


with tempfile.TemporaryDirectory() as tmp, patch.object(plugin, "launch", side_effect=spawn) as launch:
    folder = Path(tmp) / "plugins/ModernOverlayVR"
    folder.mkdir(parents=True)
    data = Path(tmp) / "edmo-vr"
    exe = "/custom path/edmo_openvr"
    (folder / "backends").write_text(f"both\n{exe}\n")
    (folder / "renderer-python").write_text("/host path/venv/bin/python\n")
    plugin.plugin_start3(folder)
    assert launch.call_args.args[0][0] == "/host path/venv/bin/python"
    app = Mock()
    plugin.plugin_app(app)
    renderer = plugin.process
    assert plugin.backend == "openxr" and renderer and plugin.overlay is None
    select("openvr")
    assert plugin.process is renderer
    assert (data / "backend").read_text().strip() == "openvr"
    assert "backend" not in json.loads((data / "display.json").read_text())
    launch.assert_called_with([exe, "--managed", str(data)], {}, "openvr.log")
    old = plugin.overlay
    old.poll.return_value = 1
    delay, tick = app.after.call_args.args
    assert delay >= 1000
    tick()
    assert plugin.overlay is not old and plugin.process is renderer
    helper = plugin.overlay
    select("openxr")
    helper.stdin.close.assert_called_once()
    assert plugin.overlay is None
    select("openvr", False)
    renderer.stdin.close.assert_called_once()
    assert plugin.process is plugin.overlay is None
    select("openvr")
    helper = plugin.overlay
    plugin.plugin_stop()
    helper.stdin.close.assert_called_once()
    app.after_cancel.assert_called_once()
    assert plugin.process is plugin.overlay is None
    assert plugin.vr.read_backend(data, ("openxr", "openvr")) == "openvr"
    assert plugin.vr.read_backend(data, ("openxr",)) == "openxr"

# Host interpreter paths are opaque inside Flatpak.
with tempfile.TemporaryDirectory() as tmp, patch.object(plugin.subprocess, "Popen") as popen:
    plugin.data = plugin.folder = Path(tmp)
    cmd = ["/host path/venv/bin/python", "-E", "-B", "-u", "modern.py"]
    with patch.object(Path, "exists", return_value=True):
        plugin.launch(cmd, {"EDMO_PLUGINS": "/host plugins"}, "renderer.log")
    assert popen.call_args.args[0] == [
        "flatpak-spawn", "--host", "--watch-bus", "--env=EDMO_PLUGINS=/host plugins", *cmd]
