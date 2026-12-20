"""Exercise the native reader without a VR runtime or Qt."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "renderer"))
from channel import Publisher

with tempfile.TemporaryDirectory() as tmp, (Path(tmp) / "frame-640x480.shm").open("w+b") as stream:
    publisher = Publisher(stream, 640, 480)
    publisher.publish(bytes.fromhex("10204080") * (640 * 480 - 1) + bytes.fromhex("010203ff"))
    env = dict(os.environ, EDMO_XR_CHANNEL=stream.name)
    display = Path(tmp) / "display.json"
    display.write_text(json.dumps(dict(resolution="640x480", enabled=True, anchor="head", shape="flat",
                                       width=1.5, distance=1.3, arc=70, x=0, y=0)))
    env["EDMO_DISPLAY_FILE"] = str(display)
    env["EDMO_BACKEND_FILE"] = str(Path(tmp) / "backend")
    subprocess.run([sys.argv[1], env["EDMO_BACKEND_FILE"]], env=env, check=True, timeout=5)
