# SPDX-License-Identifier: GPL-3.0-or-later
"""Translate local controls into a pilot overlay after the native profile loads."""
from pathlib import Path
import re
import shutil
import tempfile

# Only copy numeric preferences and recognized actions. Never source an external
# script, profile, mod path, campaign setting or save command from a config.
OPTIONS = set("""
g_fov g_gunX g_gunY g_gunZ g_gunScale g_showPlayerShadow g_weaponFocus
g_immersiveHUD g_showHud g_quietCrouch g_slowWalk g_relaxWeapon g_weaponLowerTime
g_weaponShadows g_muzzleFlash g_projectileLights g_showBrass ng_classicFlashlight
ui_autoReload ui_autoSwitch ui_showGun aa_targetAimAssistEnable
in_toggleZoom in_toggleCrouch in_toggleRun in_alwaysRun in_mouseSpeed
in_mouseInvertLook in_invertLook sensitivity m_pitch m_yaw m_smooth
r_forceAmbient r_exposure r_brightness r_gamma r_useSSAO r_useSSR r_motionBlur
r_swapInterval r_antiAliasing r_fullscreen r_vidMode r_windowWidth r_windowHeight
r_customWidth r_customHeight s_volume_dB s_headphoneHRTF
""".split())
ACTIONS = {"hudPeek", "slowWalk", "toggle g_showHud", "toggle g_immersiveHUD",
           "toggle r_fullscreen 1; vid_restart", "savegame quick", "loadgame quick",
           "screenshot", "clientMessageMode", "clientMessageMode 1"}
HD_ACTIONS = {"toggle pm_walkspeed 95 175; vstr $ pm_walkspeed": "slowWalk",
              "toggle g_showHud": "toggle g_immersiveHUD"}
DISPLAY = ("r_fullscreen", "r_vidMode", "r_windowWidth", "r_windowHeight",
           "r_customWidth", "r_customHeight")


def preferences(source, hd, smoke):
    settings, bindings = {}, {}
    for line in source.read_text(errors="replace").splitlines():
        match = re.fullmatch(r'set(?:a)? (\w+) "(-?\d+(?:\.\d+)?)"', line)
        if match and match[1] in OPTIONS:
            settings[match[1]] = match[2]
        match = re.fullmatch(r'bind "([A-Za-z0-9_]+)" "([^"]+)"', line)
        if match:
            key, action = match.groups()
            if hd:
                action = HD_ACTIONS.get(action, action)
            if action in ACTIONS or re.fullmatch(r"_[a-zA-Z0-9_]+", action):
                bindings[key] = action
            elif hd and action in ("vstr hd_tempo_down", "vstr hd_tempo_up"):
                bindings[key] = action.replace("hd_tempo", "pilot_tempo")
    if hd and "g_showHud" in settings:
        # In the fork the master switch also gates peek and aim.
        settings["g_immersiveHUD"] = "1" if settings["g_showHud"] == "0" else "0"
        settings["g_showHud"] = "1"
    if smoke:
        for name in (*DISPLAY, "s_volume_dB"):
            settings.pop(name, None)
    lines = [f'set {name} "{value}"' for name, value in settings.items()]
    if any(action.startswith("vstr pilot_tempo") for action in bindings.values()):
        # Rebuild the bounded presets locally. Read only the initial selection.
        autoexec = source.with_name("autoexec.cfg")
        text = autoexec.read_text(errors="replace") if autoexec.is_file() else ""
        start = re.search(r"(?m)^vstr hd_tempo_([6-9]\d|100)$", text)
        for n in range(60, 101):
            lines.append(f'set pilot_step_{n} "set timescale {n/100:.2f}; '
                         f'set pilot_tempo_down vstr pilot_step_{max(60, n-1)}; '
                         f'set pilot_tempo_up vstr pilot_step_{min(100, n+1)}"')
        # vstr appends to the end of the startup queue, after smoke-test quit.
        initial = int(start[1]) if start else 100
        lines.extend([f"set timescale {initial/100:.2f}",
                      f"set pilot_tempo_down vstr pilot_step_{max(60, initial-1)}",
                      f"set pilot_tempo_up vstr pilot_step_{min(100, initial+1)}"])
    lines.extend(f'bind "{key}" "{action}"' for key, action in bindings.items())
    if smoke and lines:
        lines.extend(["g_fov", "in_mouseSpeed", "g_immersiveHUD", "timescale",
                      "bind X", "bind J", "bind MOUSE2", "bind F10", "bind MINUS", "bind EQUALS",
                      "ui_autoReload", "g_showPlayerShadow", "ng_classicFlashlight", "g_director", "g_directorLog"])
    return settings, lines


def prepare_controls(profile, smoke):
    support = Path.home() / "Library/Application Support"
    sources = [("HD", support / "RBDOOM-3-BFG/mod_D3HDP_Lite"),
               ("Setup", support / "NickBzhk/RBDOOM Launcher/ForkProfiles" / profile.name / "base")]
    base = profile / "base"
    for label, folder in sources:
        source = folder / "D3BFGConfig.cfg"
        if not source.is_file():
            continue
        settings, lines = preferences(source, label == "HD", smoke)
        if not lines:
            continue
        name = "director-controls.cfg"
        # Keep the pilot's own original preferences once, outside the game path.
        backup = profile / "before-controls"
        if not backup.exists():
            with tempfile.TemporaryDirectory(dir=profile) as tmp:
                saved = Path(tmp) / "original"
                saved.mkdir()
                for file in (base / "D3BFGConfig.cfg", base / "savegame/profile.bin"):
                    if file.is_file():
                        shutil.copy2(file, saved / file.name)
                saved.rename(backup)
        with tempfile.TemporaryDirectory(dir=profile) as tmp:
            staged = Path(tmp) / name
            staged.write_text("\n".join(lines) + "\n", encoding="ascii")
            staged.replace(base / name)
        print(f"Director preferences from {label}", flush=True)
        startup = []
        for key in DISPLAY:
            if key in settings:
                startup += ["+set", key, settings[key]]
        return startup, ["+exec", name]
    return [], []
