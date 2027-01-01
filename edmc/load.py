"""EDMC entry points for ModernOverlay VR."""
import logging
import os
import subprocess
import tkinter as tk
from pathlib import Path
from tkinter import messagebox, ttk

import myNotebook as nb
import vr_settings as vr

__version__ = "0.2.1"
NAME = "ModernOverlay VR"
LOG = logging.getLogger("EDMarketConnector.ModernOverlayVR")
LABELS = dict(anchor="Anchor", shape="Display shape", resolution="Resolution (pixels)",
              width="Width / arc length (m)", distance="Distance (m)", arc="Arc angle (°)",
              x="Horizontal offset (m)", y="Vertical offset (m)")
NAMES = {"room": "Room-locked", "head": "Head-locked", "curved": "Curved", "flat": "Flat"}
BACKENDS = {"openxr": "OpenXR", "openvr": "SteamVR / OpenVR"}
available = ("openxr",)
backend = "openxr"
executable = None
process = overlay = None
renderer_error = ""
app = monitor = None
fields = {}
cancel_preview = None
folder = data = settings = None


def stop_child(child):
    if child is None:
        return
    try:
        child.stdin.close()
    except BrokenPipeError:
        pass
    try:
        child.wait(timeout=2)
    except subprocess.TimeoutExpired:
        child.terminate()
        try:
            child.wait(timeout=2)
        except subprocess.TimeoutExpired:
            child.kill()
            child.wait()


def launch(cmd, env, filename):
    if Path("/.flatpak-info").exists():
        cmd = ["flatpak-spawn", "--host", "--watch-bus",
               *(f"--env={k}={v}" for k, v in env.items()), *cmd]
    with (data / filename).open("a") as log:
        return subprocess.Popen(cmd, cwd=folder, stdin=subprocess.PIPE, stdout=log, stderr=log,
                                env={**os.environ, **env})


def running(child):
    return child is not None and child.poll() is None


def sync_children():
    global process, overlay, renderer_error
    enabled = settings["enabled"]
    if not enabled or backend != "openvr" or not running(overlay):
        stop_child(overlay)
        overlay = None
    if not enabled or not running(process):
        if enabled and process is not None:
            LOG.error("Renderer exited with status %s. See %s", process.returncode, data / "renderer.log")
        stop_child(process)
        process = None
    if not enabled:
        return
    if process is None:
        env = vr.environment(data, settings)
        env["EDMO_EDMC_MANAGED"] = "1"
        env["EDMO_PLUGINS"] = str(folder.parent)
        try:
            # A host venv can be outside the Flatpak filesystem. Pass its path verbatim.
            record = folder / "renderer-python"
            python = record.read_text().rstrip("\n") if record.exists() else "/usr/bin/python3"
            LOG.info("Starting renderer with %s, log %s", python, data / "renderer.log")
            renderer_error = ""
            process = launch([python, "-E", "-B", "-u", str(folder / "renderer/modern.py")],
                             env, "renderer.log")
        except (OSError, ValueError) as exc:
            renderer_error = f"Renderer launch failed: {exc}"
            LOG.exception("Could not start the renderer")
            return
    if backend == "openvr" and overlay is None:
        try:
            overlay = launch([executable, "--managed", str(data)], {}, "openvr.log")
        except OSError:
            LOG.exception("Could not start SteamVR overlay at %s", executable)


def plugin_start3(plugin_dir):
    global folder, data, settings, backend, available, executable
    folder = Path(plugin_dir).resolve()
    data = folder.parent.parent / "edmo-vr"
    available, executable = vr.installed_backends(folder)
    settings = vr.read(data)
    vr.save(data, settings)
    backend = vr.read_backend(data, available)
    vr.save_backend(data, backend)
    sync_children()
    return NAME


def plugin_app(parent):
    global app, monitor
    app = parent

    def supervise():
        global monitor
        sync_children()
        monitor = parent.after(10000, supervise)

    monitor = parent.after(10000, supervise)


def plugin_stop():
    global process, overlay, monitor
    if monitor is not None:
        app.after_cancel(monitor)
        monitor = None
    stop_child(overlay)
    stop_child(process)
    overlay = process = None


def numeric_controls(frame, row, key, text, changed):
    low, high = vr.LIMITS[key]
    step = 1 if key == "arc" else 0.01
    position = tk.DoubleVar(frame, vr.number(key, text.get()))

    def drag(raw):
        value = round(max(low, min(high, round(float(raw) / step) * step)), 2)
        text.set(f"{value:g}")
        changed(key, value)

    def edit(*_):
        try:
            position.set(vr.number(key, text.get()))
        except ValueError:
            pass  # Allow intermediate input such as a minus sign.

    text.trace_add("write", edit)
    scale = ttk.Scale(frame, from_=low, to=high, variable=position, command=drag)
    scale.grid(row=row, column=1, sticky="ew", padx=8)
    ttk.Entry(frame, textvariable=text, width=10).grid(row=row, column=2, padx=8)


def plugin_prefs(parent, cmdr, is_beta):
    global cancel_preview
    if cancel_preview:
        cancel_preview()
    frame = nb.Frame(parent)
    frame.columnconfigure(1, weight=1)
    preview = tk.BooleanVar(frame, False)
    pending = {}
    timer = None

    def flush():
        nonlocal timer
        global settings
        timer = None
        updated = vr.validate({**settings, **pending})
        pending.clear()
        if updated != settings:
            vr.save(data, updated)
            settings = updated

    def cancel():
        nonlocal timer
        if timer is not None:
            frame.after_cancel(timer)
            timer = None
        pending.clear()

    def moved(key, value):
        nonlocal timer
        if preview.get():
            pending[key] = value
            if timer is None:
                timer = frame.after(200, flush)

    cancel_preview = cancel
    fields.clear()
    fields["enabled"] = tk.BooleanVar(frame, settings["enabled"])
    nb.Checkbutton(frame, text="Start VR overlay with EDMC", variable=fields["enabled"]).grid(
        row=0, columnspan=2, sticky="w", padx=8, pady=6)
    for row, (key, label) in enumerate(LABELS.items(), 1):
        nb.Label(frame, text=label).grid(row=row, column=0, sticky="w", padx=8, pady=3)
        value = settings[key]
        var = fields[key] = tk.StringVar(frame, NAMES.get(value, str(value)))
        if key in vr.CHOICES:
            widget = ttk.Combobox(frame, state="readonly", textvariable=var,
                                  values=[NAMES.get(v,v) for v in vr.CHOICES[key]])
        else:
            numeric_controls(frame, row, key, var, moved)
            continue
        widget.grid(row=row, column=1, sticky="ew", padx=8)
    nb.Checkbutton(frame, text="Live preview while moving sliders", variable=preview,
                   command=cancel).grid(row=9, columnspan=3, sticky="w", padx=8)

    nb.Label(frame, text="VR backend").grid(row=10, column=0, sticky="w", padx=8)
    fields["backend"] = tk.StringVar(frame, BACKENDS[backend])
    ttk.Combobox(frame, state="readonly", textvariable=fields["backend"],
                 values=[BACKENDS[key] for key in available]).grid(row=10, column=1, sticky="ew", padx=8)

    def renderer_status():
        if not running(process):
            if settings["enabled"] and renderer_error:
                return renderer_error
            if process is not None:
                return f"Renderer exited ({process.returncode}). See edmo-vr/renderer.log"
            return "Renderer stopped"
        if backend == "openvr":
            return "SteamVR helper running" if running(overlay) else "Waiting for SteamVR"
        return "Renderer running"

    def recenter():
        if running(overlay) and settings["anchor"] == "room":
            try:
                overlay.stdin.write(b"r")
                overlay.stdin.flush()
                return
            except BrokenPipeError:
                pass
        messagebox.showinfo(NAME, "Start the SteamVR backend and select Room-locked first.")

    if "openvr" in available:
        nb.Button(frame, text="Recenter SteamVR panel", command=recenter).grid(
            row=12, column=1, sticky="e", padx=8, pady=4)

    status = tk.StringVar(frame, renderer_status())

    def refresh_status():
        nonlocal status_timer
        status.set(renderer_status())
        status_timer = frame.after(1000, refresh_status)

    def destroyed(event):
        if event.widget is frame:
            frame.after_cancel(status_timer)
            cancel()

    status_timer = frame.after(1000, refresh_status)
    frame.bind("<Destroy>", destroyed)
    nb.Label(frame, textvariable=status).grid(row=11, column=0, sticky="w", padx=8, pady=8)

    def apply():
        apply_settings()
        status.set(renderer_status())

    nb.Button(frame, text="Apply", command=apply).grid(row=11, column=1, sticky="e", padx=8, pady=8)
    return frame


def apply_settings():
    global settings, backend
    if cancel_preview:
        cancel_preview()
    if not fields:
        return
    reverse = {label: key for key, label in NAMES.items()}
    values = {k: reverse.get(v.get(), v.get()) for k,v in fields.items()}
    selected = {BACKENDS[key]: key for key in available}.get(values.pop("backend"))
    try:
        if selected is None:
            raise ValueError("Select an installed VR backend")
        updated = vr.validate(values)
    except (TypeError, ValueError) as exc:
        messagebox.showerror(NAME, f"Invalid value: {exc}")
        return
    if updated != settings:
        vr.save(data, updated)
    if backend != selected:
        vr.save_backend(data, selected)
        backend = selected
    settings = updated
    sync_children()


def prefs_changed(cmdr, is_beta):
    apply_settings()
