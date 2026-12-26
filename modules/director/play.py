# SPDX-License-Identifier: GPL-3.0-or-later
"""Start the isolated Apple Silicon playtest using Setup's packaged fork."""
import argparse
from dataclasses import dataclass
import filecmp
import fcntl
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "modules/launcher"))
from preferences import prepare_controls
from game_data import SUPPORT, prepare_profile
import hd_pack
from fork_engine import compatible, runtime

TRANSFER = "game/commoutside"
COMMUNICATIONS = "game/comm1"
CAMPAIGN_MAPS = {TRANSFER, COMMUNICATIONS, "game/recycling1", "game/recycling2"}
IMPORT_VERSIONS = (4, 5)
ORIGINAL_CAMPAIGN_VERSIONS = (6, 7, 8)
OPENING = "game/mars_city1"
ENPRO = "game/enpro"
MONORAIL = "game/monorail"
DELTA = "game/delta3"
ORIGINAL_CAMPAIGN_MAPS = {f"game/{name}" for name in """
mars_city1 mc_underground mars_city2 admin alphalabs1 alphalabs2 alphalabs3 alphalabs4
enpro commoutside comm1 recycling1 recycling2 monorail delta1 delta2a delta2b delta3
delta4 hell1 delta5 cpu cpuboss site3 caverns1 caverns2 hellhole
""".split()}
SAVE_FILES = ("game.details", "gamedata.save", "gamedata.strings")
IMPORT_SLOT = "directorstart"
MONORAIL_EXPORT_SLOT = "monorailexport"
MONORAIL_START_SLOT = "monorailstart"
DELTA_EXPORT_SLOT = "deltaexport"
DELTA_START_SLOT = "deltastart"


@dataclass(frozen=True)
class CampaignImport:
    source_version: int
    source_profile: str
    source_title: str
    label: str
    map_name: str
    chapter: int
    export_slot: str
    start_slot: str
    command: str


MONORAIL_IMPORT = CampaignImport(6, "enpro-hd", "Director 6 EnPro HD", "Monorail", MONORAIL, 14,
                                 MONORAIL_EXPORT_SLOT, MONORAIL_START_SLOT, "+g_directorImportMonorail")
DELTA_IMPORT = CampaignImport(7, "monorail-hd", "Director 7 Monorail HD", "Delta", DELTA, 18,
                              DELTA_EXPORT_SLOT, DELTA_START_SLOT, "+g_directorImportDelta")


def engine_version(data):
    if b"dir_v8_campaign" in data:
        return 8
    if b"dir_v7_campaign" in data:
        return 7
    if b"dir_v6_campaign" in data:
        return 6
    if b"dir_v5_campaign" in data:
        return 5
    if b"dir_v4_campaign" in data:
        return 4
    if b"dir_v3_intent" in data:
        return 3
    return 2 if b"directorVersion" in data else 1


def save_metadata(folder):
    if folder.is_symlink() or not all(
        not (folder / name).is_symlink() and (folder / name).is_file() and (folder / name).stat().st_size
        for name in SAVE_FILES
    ):
        return {}
    fields = {}
    for line in (folder / "game.details").read_text(encoding="utf8", errors="replace").splitlines():
        match = re.fullmatch(r'([A-Za-z0-9_]+)="(.*)"', line)
        if match:
            key, value = match.groups()
            if key in fields:
                return {}
            fields[key] = value
    return fields


def checkpoint_map(folder, version):
    fields = save_metadata(folder)
    if (fields.get("difficulty") != "2" or fields.get("directorMode") != "2"
            or fields.get("directorVersion", "1") != str(version)):
        return None
    if version in ORIGINAL_CAMPAIGN_VERSIONS:
        name = fields.get("directorMap")
        if fields.get("expansion") == "0" and fields.get("language") == "english":
            return name if name in ORIGINAL_CAMPAIGN_MAPS else None
        return None
    if version in IMPORT_VERSIONS:
        name = fields.get("directorMap")
        return name if name in CAMPAIGN_MAPS else None
    return TRANSFER if fields.get("mapName") == "Communications Transfer" else None


def latest(base, version=1):
    slots = []
    for details in (base / "savegame").glob("GAME-*/game.details"):
        slot = details.parent.name[5:]
        if re.fullmatch(r"[A-Za-z0-9_]+", slot) and checkpoint_map(details.parent, version):
            slots.append((details.stat().st_mtime_ns, slot))
    return max(slots)[1] if slots else None


def campaign_memory(log, version=4):
    events = []
    previous = []
    for line in log.splitlines():
        parts = line.split()
        if len(parts) < 2 or not parts[0].isdigit():
            continue
        stamp, event = int(parts[0]), parts[1]
        fields = dict(token.split("=", 1) for token in parts[2:] if "=" in token)
        if event == "start":
            previous, events = events, []
        elif event == "restore":
            events = [entry for entry in previous if entry[0] <= stamp]
        elif event in ("sample", "combat", "kill"):
            events.append((stamp, event, fields))

    samples = []
    finishers = {}
    roster = set()
    tally = {}
    authored = clean = 0
    for stamp, event, fields in events:
        actor = (stamp, fields.get("actor"))
        if event == "sample":
            try:
                mastery, load = float(fields["mastery"]), float(fields["load"])
            except (KeyError, ValueError):
                continue
            if 0 <= mastery <= 1 and 0 <= load <= 1:
                samples.append((stamp, mastery, load))
        elif event == "combat":
            enemy, weapon = fields.get("enemy", ""), fields.get("weapon", "")
            if not re.fullmatch(r"monster_[a-z0-9_]+", enemy):
                continue
            roster.add(enemy)
            if fields.get("finished") == "1" and fields.get("berserk") != "1" and actor[1] is not None:
                if not re.fullmatch(r"weapon_[a-z0-9_]+", weapon):
                    weapon = "unknown"
                finishers[actor] = (enemy, weapon, int(weapon != "unknown" and fields.get("clean") == "1"))
        elif actor[1] is not None:
            finisher = finishers.pop(actor, None)
            if fields.get("boost") != "0":
                continue
            is_clean = finisher[2] if finisher else 0
            if fields.get("owned") == "0":
                authored += 1
                clean += is_clean
            if finisher:
                row = tally.setdefault(finisher[:2], [0, 0])
                row[0] += 1
                row[1] += is_clean

    if not samples or not authored or not roster:
        raise SystemExit("Director 3 has no recorded playthrough to import.")
    _, mastery, _ = samples[-1]
    end = events[-1][0]
    start = max(samples[0][0], end - 60000)
    fatigue = 0.0
    for (stamp, _, load), (next_stamp, _, _) in zip(samples, samples[1:] + [(end, 0, 0)]):
        fatigue += max(0, next_stamp - max(start, stamp)) * load
    fatigue = fatigue / (end - start) if end > start else samples[-1][2]
    for enemy in roster.difference(enemy for enemy, _ in tally):
        tally[enemy, "unknown"] = [0, 0]
    rows = [f"{version} {mastery:.6f} {authored} {clean} {fatigue:.6f}"]
    rows.extend(f"{enemy} {weapon} {kills} {wins}" for (enemy, weapon), (kills, wins) in sorted(tally.items()))
    return "\n".join(rows) + "\n"


def stock_start(folder):
    fields = save_metadata(folder)
    expected = {"mapName": "Communications", "difficulty": "2", "expansion": "0"}
    return (all(fields.get(key) == value for key, value in expected.items())
            and "directorMode" not in fields and "directorVersion" not in fields)


def same_checkpoint(original, target):
    return stock_start(original) and stock_start(target) and all(
        filecmp.cmp(original / name, target / name, shallow=False) for name in SAVE_FILES
    )


def import_checkpoint(source, base, version=4):
    original = source / "base/savegame/GAME-autosave"
    if not stock_start(original):
        raise SystemExit(f"Director 3 needs a stock Communications autosave on Veteran to start Director {version}.")
    timeline = source / "base/director.log"
    if not timeline.is_file():
        raise SystemExit("Director 3 gameplay log is missing.")
    memory = campaign_memory(timeline.read_text(encoding="utf8", errors="replace"), version)
    saves = base / "savegame"
    if saves.is_symlink():
        raise SystemExit(f"Unexpected save directory link in Director {version} profile.")
    saves.mkdir(exist_ok=True)
    target = saves / f"GAME-{IMPORT_SLOT}"
    exists = target.exists() or target.is_symlink()
    if exists and not same_checkpoint(original, target):
        raise SystemExit(f"Director {version}'s import slot is already occupied. Use --run second for a separate run.")
    with tempfile.TemporaryDirectory(prefix=".director-import-", dir=base) as scratch:
        stage = Path(scratch)
        staged_memory = stage / "director-import.txt"
        staged_memory.write_text(memory, encoding="ascii")
        if not exists:
            slot = stage / target.name
            slot.mkdir()
            for name in SAVE_FILES:
                shutil.copy2(original / name, slot / name)
            slot.rename(target)
        staged_memory.replace(base / staged_memory.name)
    return IMPORT_SLOT


def import_campaign_checkpoint(previous, base, campaign_import, version):
    label = campaign_import.label
    target = base / "savegame" / f"GAME-{campaign_import.export_slot}"
    if target.exists() or target.is_symlink():
        if checkpoint_map(target, campaign_import.source_version) != campaign_import.map_name:
            raise SystemExit(f"The {label} import slot is already occupied. Checkpoint preserved.")
        return campaign_import.export_slot

    try:
        previous_lock = (previous.parent / "pilot.lock").open("rb")
    except FileNotFoundError:
        raise SystemExit(f"Start the {campaign_import.source_title} pilot before importing its {label} quicksave.") from None
    with previous_lock:
        try:
            fcntl.flock(previous_lock, fcntl.LOCK_SH | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit(f"Close {campaign_import.source_title} before importing its {label} quicksave.") from None
        source = previous / "base/savegame/GAME-quick"
        if (any(path.is_symlink() for path in (previous, previous / "base", source.parent))
                or checkpoint_map(source, campaign_import.source_version) != campaign_import.map_name):
            raise SystemExit(f"Director {version} needs a Director {campaign_import.source_version} "
                             f"{label} quicksave on Veteran.")
        target.parent.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=f".{label.lower()}-import-", dir=base) as scratch:
            stage = Path(scratch) / target.name
            shutil.copytree(source, stage, symlinks=True)
            stage.rename(target)
    return campaign_import.export_slot


def checkpoint_args(map_name, slot, version, allow_import, *, import_command=None):
    original_campaign = version in ORIGINAL_CAMPAIGN_VERSIONS
    map_command = "+map" if original_campaign else "+devmap"
    if not slot:
        return [map_command, map_name]
    warmup = [map_command, map_name, "+wait", "150"]
    if version not in IMPORT_VERSIONS and not original_campaign:
        return ["+set", "com_disableAutoSaves", "1", *warmup,
                "+set", "com_disableAutoSaves", "0", "+loadgame", slot]
    # Direct cvar commands run in queue order. +set also runs at startup and
    # when profile configuration is read, which could re-arm the import.
    command = import_command or ("+g_directorImport" if allow_import else None)
    import_args = [command, "1"] if command else []
    return ["+com_disableAllSaves", "1", *warmup, *import_args,
            "+loadgame", slot, "+wait", "1", "+com_disableAllSaves", "0"]


def verify_retry(lines):
    # The warm-up also has a chapter line, but never inherits campaign memory.
    for marker in (" chapter map=maps/game/comm1 carried=1 ",
                   " import source=3 result=adopted slot=directorstart",
                   " restore mode=2 skill=2 "):
        matches = [line for line in lines if marker in line]
        if len(matches) != 2 or matches[0] != matches[1]:
            raise SystemExit(f"Director start retry mismatch ({marker.strip()}). See director.log.")


def verify_campaign_import(lines, checkpoint, campaign_import, version):
    prefix = rf"\d+ import source={campaign_import.source_version} chapter={campaign_import.chapter}"
    suffix = r"(?:\s.*)?"
    if version == 8:
        suffix = r" run=[1-9]\d* wins=\d+ clean=\d+ mastery=\d+\.\d{2} credit=\d+"
    label = campaign_import.label
    if not any(re.fullmatch(prefix + suffix, line) for line in lines):
        raise SystemExit(f"Director {version} did not adopt the {label} checkpoint. See director.log.")
    if checkpoint_map(checkpoint, version) != campaign_import.map_name:
        raise SystemExit(f"Director {version} did not write a native {label} checkpoint. See engine.log.")


def hd_runtime(profile, resources, pack):
    """Keep the original campaign active and isolate the renderer's writable cache."""
    root = profile / "HD Runtime"
    engine = root / "base"
    for directory in (root, engine, engine / "generated"):
        if directory.is_symlink():
            raise SystemExit(f"Unexpected HD runtime link: {directory}")
        directory.mkdir(exist_ok=True)

    def link(source, target):
        if target.is_symlink() and target.readlink() == source:
            return
        if target.is_symlink() or target.exists():
            raise SystemExit(f"Unexpected HD overlay entry: {target}")
        target.symlink_to(source, target_is_directory=source.is_dir())

    # The renderer writes generated images under fs_basepath. Linking the
    # entire base directory here would write them into the source port.
    required = {"def", "guis", "maps", "materials", "script", "textures", "default.cfg"}
    for source in (resources / "base").iterdir():
        if source.name in required or source.suffix == ".pk4":
            link(source, engine / source.name)
    # fs_savepath/base has priority over the engine's loose assets. Never
    # mount a mod directory, campaign definitions or saves from the HD pack.
    for name in hd_pack.LAYERS:
        if (pack / name).is_dir():
            link(pack / name, profile / "base" / name)
    return root


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", type=int, choices=(1, 2, 3, *IMPORT_VERSIONS, *ORIGINAL_CAMPAIGN_VERSIONS),
                        default=3)
    parser.add_argument("--setup", type=Path)
    parser.add_argument("--data", type=Path, default=SUPPORT / "base")
    pilot = parser.add_mutually_exclusive_group()
    pilot.add_argument("--enpro-hd", action="store_true", help="start a separate campaign at EnPro with local HD visuals")
    pilot.add_argument("--monorail-hd", action="store_true",
                       help="continue a Director 6 Monorail quicksave with Director 7 and local HD visuals")
    pilot.add_argument("--delta-hd", action="store_true",
                       help="continue a Director 7 Delta Labs Sector 3 quicksave with Director 8 and local HD visuals")
    parser.add_argument("--run", help="name a separate playthrough, e.g. second")
    parser.add_argument("--smoke", type=Path, help="use a separate verification directory and exit automatically")
    args = parser.parse_args()
    provider = Path("/Applications/RBDoom3BFG.app")
    data = args.data.resolve()
    if args.enpro_hd and args.version not in (6, 7):
        parser.error("--enpro-hd requires Director 6 or 7")
    if args.monorail_hd and args.version != 7:
        parser.error("--monorail-hd requires Director 7")
    if args.delta_hd and args.version != 8:
        parser.error("--delta-hd requires Director 8")
    args.campaign_import = DELTA_IMPORT if args.delta_hd else MONORAIL_IMPORT if args.monorail_hd else None
    hd_pilot = args.enpro_hd or args.campaign_import is not None
    args.opening = ENPRO if args.enpro_hd else OPENING
    if args.campaign_import:
        args.opening = args.campaign_import.map_name
    args.pack = hd_pack.locate(SUPPORT) if hd_pilot else None
    if hd_pilot and not args.pack:
        raise SystemExit(f"Missing HD visuals. Check {SUPPORT / hd_pack.MOD}.")
    maps = {args.opening} if args.version in ORIGINAL_CAMPAIGN_VERSIONS else {TRANSFER}
    if args.version in IMPORT_VERSIONS:
        maps = CAMPAIGN_MAPS
    if not compatible(provider) or not all(
        (data / "maps" / (Path(map_name).name + ".resources")).is_file() for map_name in maps
    ):
        raise SystemExit("Install the original Mac port and link the retail BFG game files first.")
    if not args.setup:
        folder = "director" if args.version == 1 else f"director-v{args.version}"
        args.setup = ROOT / "build" / folder / "RBDOOM Setup.app"
    bundled = runtime(args.setup.resolve())
    data_bytes = bundled[0].read_bytes() if bundled else b""
    if b"g_directorLog" not in data_bytes:
        raise SystemExit("Build Setup with Director enabled. See modules/director/README.md.")
    binary, shaders = bundled
    if engine_version(data_bytes) != args.version:
        raise SystemExit("Setup and pilot versions differ. Select the matching Setup bundle.")
    support = Path.home() / "Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot"
    profile_root = args.smoke.resolve() / "verification" if args.smoke else support
    if args.campaign_import:
        args.import_source = profile_root / f"v{args.campaign_import.source_version}" / args.campaign_import.source_profile
    profiles = profile_root
    if args.version > 1:
        profiles = profiles / f"v{args.version}"
    if args.enpro_hd:
        profiles = profiles / "enpro-hd"
    elif args.monorail_hd:
        profiles = profiles / "monorail-hd"
    elif args.delta_hd:
        profiles = profiles / "delta-hd"
    if args.run:
        if not re.fullmatch(r"[A-Za-z0-9_]{1,32}", args.run):
            parser.error("Use up to 32 letters, digits or underscores for the run name.")
        profiles = profiles / "runs" / args.run
    profiles.mkdir(parents=True, exist_ok=True)
    with (profiles / "pilot.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit("Director is already running in this profile.")
        repeatable = args.version == 5 and b"result=adopted slot=directorstart" in data_bytes
        launch(args, profiles, data, provider, binary, shaders, lock, support / "v3", repeatable)


def launch(args, profiles, data, provider, binary, shaders, lock, previous, repeatable):
    import_pilot = args.version in IMPORT_VERSIONS
    original_campaign = args.version in ORIGINAL_CAMPAIGN_VERSIONS
    campaign = import_pilot or original_campaign
    profile = prepare_profile(data, profiles, isolated=True)
    base = profile / "base"
    link = base / "renderprogs2"
    if link.is_symlink() and link.readlink() != shaders:
        link.unlink()
    if not link.exists():
        link.symlink_to(shaders, target_is_directory=True)
    if link.resolve() != shaders:
        raise SystemExit("Unexpected shader directory in pilot profile.")
    if campaign and (base / "savegame").is_symlink():
        raise SystemExit(f"Unexpected save directory link in Director {args.version} profile.")
    slot = latest(base, args.version)
    autosave = base / "savegame/GAME-autosave"
    if (autosave.exists() or autosave.is_symlink()) and (
        (campaign and not checkpoint_map(autosave, args.version)) or not slot
    ):
        raise SystemExit("No compatible pilot save. Checkpoint preserved. Use --run second for a separate run.")
    importing = import_pilot and not slot
    campaign_import = args.campaign_import if not slot else None
    if campaign_import:
        slot = import_campaign_checkpoint(args.import_source / profile.name, base, campaign_import, args.version)
        map_name = campaign_import.map_name
    elif importing:
        try:
            previous_lock = (previous / "pilot.lock").open("rb")
        except FileNotFoundError:
            raise SystemExit(f"Complete the Director 3 pilot before starting Director {args.version}.") from None
        with previous_lock:
            try:
                fcntl.flock(previous_lock, fcntl.LOCK_SH | fcntl.LOCK_NB)
            except BlockingIOError:
                raise SystemExit("Close Director 3 before importing its checkpoint.") from None
            slot = import_checkpoint(previous / profile.name, base, args.version)
        map_name = COMMUNICATIONS
    elif slot:
        map_name = checkpoint_map(base / "savegame" / f"GAME-{slot}", args.version)
        if original_campaign and not (data / "maps" / (Path(map_name).name + ".resources")).is_file():
            raise SystemExit(f"Missing retail map data for {map_name}. Checkpoint preserved.")
    else:
        map_name = args.opening if original_campaign else TRANSFER
    env = os.environ.copy()
    env.pop("RBDOOM_GAMEPLAY_EVENTS", None)
    env["DYLD_LIBRARY_PATH"] = str(provider / "Contents/MacOS")
    resources = provider / "Contents/Resources"
    if args.pack:
        resources = hd_runtime(profile, resources, args.pack)
    cmd = [str(binary), "+set", "fs_basepath", str(resources),
           "+set", "fs_savepath", str(profile), "+set", "sys_lang", "english",
           "+set", "g_skill", "2", "+set", "g_director", "2", "+set", "g_directorLog", "1",
           "+set", "com_skipIntroVideos", "1"]
    if args.pack:
        cmd += ["+set", "com_productionMode", "0"]
        if args.smoke:
            cmd += ["+set", "fs_debug", "1"]
    controls = []
    if args.version == 5 or original_campaign:
        startup, controls = prepare_controls(profile, bool(args.smoke))
        cmd += startup
    if args.smoke:
        cmd += "+set r_fullscreen 0 +set r_windowWidth 960 +set r_windowHeight 540 +set s_volume_dB -60".split()
    # Only the patched engine restricts this flag to the reserved slot. Older
    # helpers must keep their one-shot behavior on the initial load.
    allow_import = importing
    if repeatable and not importing:
        summary = base / "director-import.txt"
        original = previous / profile.name / "base/savegame/GAME-autosave"
        target = base / "savegame" / f"GAME-{IMPORT_SLOT}"
        allow_import = (summary.is_file() and not summary.is_symlink()
                        and same_checkpoint(original, target))
    if args.version == 7:
        if args.enpro_hd and not slot:
            # A direct command arms the one-shot kit without replaying it on profile reads.
            cmd += ["+g_directorEnproKit", "1"]
        else:
            cmd += ["+set", "g_directorEnproKit", "0"]
    import_command = campaign_import.command if campaign_import else None
    cmd += checkpoint_args(map_name, slot, args.version, allow_import, import_command=import_command)
    if args.smoke and importing and repeatable:
        # Simulate retrying from the only slot before any native pilot save.
        cmd += ["+wait", "150", "+loadgame", IMPORT_SLOT, "+wait", "1"]
    cmd += controls
    # The v6 engine has no starting kit hook, so keep its separate armed slot.
    if args.version == 6 and args.enpro_hd and map_name == ENPRO and slot in (None, "autosave"):
        equipped = base / "savegame/GAME-enprostart"
        if not equipped.exists() and not equipped.is_symlink():
            cmd += ["+wait", "3", "+give", "weapon_shotgun", "+give", "weapon_machinegun",
                    "+give", "weapon_chaingun", "+wait", "5", "+savegame", "enprostart"]
    conversion_check = args.smoke and campaign_import
    if args.smoke:
        # Capture the converted checkpoint before the pilot advances in real time.
        cmd += ["+wait", "2" if conversion_check else "420"]
        smoke_slot = base / "savegame/GAME-directorsmoke"
        if importing and not (smoke_slot.exists() or smoke_slot.is_symlink()):
            cmd += ["+savegame", "directorsmoke", "+wait", "120"]
        if conversion_check:
            native_checkpoint = base / "savegame" / f"GAME-{campaign_import.start_slot}"
            if not native_checkpoint.exists() and not native_checkpoint.is_symlink():
                cmd += ["+savegame", campaign_import.start_slot, "+wait", "120"]
        cmd += ["+quit"]
    chapter = "Campaign" if campaign else "Communications Transfer"
    if args.delta_hd:
        chapter = "Delta Labs Sector 3 HD campaign"
    elif args.monorail_hd:
        chapter = "Monorail HD campaign"
    elif args.enpro_hd:
        chapter = "EnPro HD campaign"
    print(f"{chapter}  /  Veteran  /  Director {args.version}", flush=True)
    action = "import" if importing or campaign_import else "resume" if slot else "new"
    source = f"Director {campaign_import.source_version}" if campaign_import else "Director 3"
    print({"import": f"Continuing from {source}…", "resume": "Resuming the pilot…",
           "new": "Starting a new pilot…"}[action], flush=True)
    with (base / "director.log").open("a", encoding="utf8") as timeline:
        print(time.strftime("%Y-%m-%d %H:%M:%S"), action, file=timeline)
    retry_check = args.smoke and importing and repeatable
    if retry_check or conversion_check:
        offset = (base / "director.log").stat().st_size
    with (profile / "engine.log").open("wb") as log:
        code = subprocess.call(cmd, env=env, cwd=profile, stdout=log, stderr=subprocess.STDOUT,
                               pass_fds=(lock.fileno(),))
    if code:
        raise SystemExit(f"Engine exited with status {code}. See {profile / 'engine.log'}")

    if retry_check or conversion_check:
        with (base / "director.log").open("rb") as timeline:
            timeline.seek(offset)
            lines = timeline.read().decode("utf8", errors="replace").splitlines()
        if conversion_check:
            verify_campaign_import(lines, native_checkpoint, campaign_import, args.version)
        else:
            verify_retry(lines)


if __name__ == "__main__":
    main()
