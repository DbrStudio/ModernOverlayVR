"""Exercise the native reader without a VR runtime or Qt."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "renderer"))
from channel import Publisher

with tempfile.NamedTemporaryFile() as stream:
    publisher = Publisher(stream, 640, 480)
    publisher.publish(bytes.fromhex("10204080") * (640 * 480 - 1) + bytes.fromhex("010203ff"))
    env = dict(os.environ, EDMO_XR_CHANNEL=stream.name)
    env.pop("EDMO_DISPLAY_FILE", None)
    subprocess.run([sys.argv[1]], env=env, check=True, timeout=5)
