"""Install validated host and EDMC files, rolling back failed updates."""
import importlib.metadata
import os
import shutil
import subprocess
import sys
from contextlib import ExitStack
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
LOCK = ROOT / "requirements.txt"
MARKER = ".modernoverlayvr"


def run(*args, **kwargs):
    print("+", *args, flush=True)
    subprocess.run(args, check=True, **kwargs)


def matches_lock():
    if sys.prefix == sys.base_prefix:
        return False
    try:
        for line in LOCK.read_text().splitlines():
            if line and not line.startswith("#"):
                name, version = line.split("==")
                if importlib.metadata.version(name) != version:
                    return False
        from PySide6 import QtCore, QtGui
    except (importlib.metadata.PackageNotFoundError, ImportError) as exc:
        print(exc, file=sys.stderr)
        return False
    return True


def managed_python(prefix, cleanup, rollback):
    env = prefix / "venv"
    python = env / "bin/python"
    marker = env / MARKER
    if env.exists() or env.is_symlink():
        if env.is_symlink() or not marker.is_file() or marker.is_symlink():
            sys.exit(f"Unmanaged {env}. Use --python {python} or another --prefix.")
        # Skip pip entirely on a healthy repeat install, including offline.
        if (marker.read_bytes() == LOCK.read_bytes() and os.access(python, os.X_OK)
                and subprocess.call([python, "-I", __file__, "--check-lock"]) == 0):
            return python
        # Create at the final path so activation scripts and shebangs stay valid.
        backup = Path(cleanup.enter_context(TemporaryDirectory(dir=prefix))) / "old"
        env.rename(backup)
        rollback.callback(backup.rename, env)
    env.mkdir()
    rollback.callback(shutil.rmtree, env)
    run(sys.executable, "-I", "-m", "venv", env)
    run(python, "-I", "-m", "pip", "--require-virtualenv", "install",
        "--only-binary=:all:", "-r", LOCK,
        env={**{k: v for k, v in os.environ.items() if not k.startswith("PIP_")
                 or k in ("PIP_NO_INDEX", "PIP_FIND_LINKS")},
             "PIP_CONFIG_FILE": os.devnull})
    run(python, "-I", __file__, "--check-lock")
    shutil.copyfile(LOCK, marker)
    return python


def install(build, backend, prefix, plugins, override):
    dest = plugins / "ModernOverlayVR"
    prefix.mkdir(parents=True, exist_ok=True)
    with ExitStack() as cleanup, ExitStack() as rollback:
        python = override or managed_python(prefix, cleanup, rollback)
        print(f"Testing EDMCModernOverlay and Qt offscreen with {python}", flush=True)
        result = subprocess.run(
            [python, "-E", "-B", ROOT / "renderer/modern.py", "--smoke-test"],
            env=dict(os.environ, EDMO_PLUGINS=str(plugins)), stdout=subprocess.PIPE,
            text=True, timeout=30)
        print(result.stdout, end="")
        if result.returncode or "Qt offscreen text and vector rendering passed." not in result.stdout:
            sys.exit(f"Renderer test failed ({result.returncode}). Check PySide6, Qt libraries and EDMCModernOverlay.")

        def publish(source, target, mode=0o644):
            target.parent.mkdir(parents=True, exist_ok=True)
            tmp = Path(cleanup.enter_context(TemporaryDirectory(dir=target.parent)))
            new = tmp / "new"
            if isinstance(source, Path):
                shutil.copyfile(source, new)
            else:
                new.write_text(source + "\n")
            new.chmod(mode)
            if target.is_dir():
                raise IsADirectoryError(str(target))
            if target.is_symlink() or target.is_file():
                os.link(target, tmp / "old", follow_symlinks=False)
                rollback.callback((tmp / "old").replace, target)
            else:
                rollback.callback(target.unlink, missing_ok=True)
            new.replace(target)

        if backend != "openvr":
            for name in ("edmo.json", "libedmo_openxr.so"):
                publish(build / "layer" / name, prefix / "layer" / name)
            publish(ROOT / "scripts/elite-layer.sh", prefix / "elite-layer.sh", 0o755)
        if backend != "openxr":
            publish(build / "edmo_openvr", prefix / "edmo_openvr", 0o755)
        publish(ROOT / "scripts/overlay-test", prefix / "overlay-test", 0o755)
        publish(str(plugins.parent / "edmo-vr"), prefix / "data-path")
        publish(str(plugins), prefix / "plugins-path")
        for name in ("modern.py", "channel.py"):
            publish(ROOT / "renderer" / name, dest / "renderer" / name)
        publish(f"{backend}\n{prefix}/edmo_openvr", dest / "backends")
        publish(str(python), dest / "renderer-python")
        for name in ("vr_settings.py", "load.py"):
            publish(ROOT / "edmc" / name, dest / name)
        rollback.pop_all()
    print(f"Installed {backend} in {prefix}, plugin in {dest}, renderer Python {python}")


if __name__ == "__main__":
    if sys.argv[1:] == ["--check-lock"]:
        sys.exit(0 if matches_lock() else 1)
    _, build, backend, prefix, plugins, override = sys.argv
    try:
        install(Path(build), backend, Path(prefix).resolve(), Path(plugins).resolve(), override)
    except (OSError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
