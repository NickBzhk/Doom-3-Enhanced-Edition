# SPDX-License-Identifier: GPL-3.0-or-later
from contextlib import ExitStack, redirect_stdout
import fcntl
import io
import os
import re
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import play
from play import campaign_memory, checkpoint_args, checkpoint_map, engine_version, import_checkpoint, latest


class PreferencesTest(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        home = Path(root.name)
        patcher = patch.object(Path, "home", return_value=home)
        patcher.start()
        self.addCleanup(patcher.stop)
        support = home / "Library/Application Support"
        self.hd = support / "RBDOOM-3-BFG/mod_D3HDP_Lite"
        self.setup = support / "NickBzhk/RBDOOM Launcher/ForkProfiles/key/base"
        self.profile = home / "pilot/key"
        self.base = self.profile / "base"
        for path in [self.hd, self.setup, self.base / "savegame"]:
            path.mkdir(parents=True)
        self.cfg = self.base / "director-controls.cfg"

    def overlay(self, smoke=False):
        with redirect_stdout(io.StringIO()):
            return play.prepare_controls(self.profile, smoke)

    def test_hd_translation_and_isolation(self):
        self.setup.joinpath("D3BFGConfig.cfg").write_text('set g_fov "80"')
        source = self.hd / "D3BFGConfig.cfg"
        source.write_text('set g_fov "95"\nset g_showHud "0"\nset r_fullscreen "-2"\n'
                          'set ui_autoReload "0"\nbind "J" "toggle g_showHud"\n'
                          'bind "X" "toggle pm_walkspeed 95 175; vstr $ pm_walkspeed"\n'
                          'bind "MINUS" "vstr hd_tempo_down"\nset g_director "0"\n'
                          'set g_skill "3"\nset fs_game "hd"\nexec extras.cfg\n'
                          'bind "Q" "_attack; quit"\nset g_fov "80; quit"')
        (self.hd / "autoexec.cfg").write_text('vstr hd_tempo_96\nquit\n')
        native = self.base / "savegame/profile.bin"
        native.write_bytes(b"original")
        startup, late = self.overlay()
        self.assertEqual(startup, ["+set", "r_fullscreen", "-2"])
        self.assertEqual(late, ["+exec", self.cfg.name])
        text = self.cfg.read_text()
        for expected in ['g_fov "95"', 'g_showHud "1"', 'g_immersiveHUD "1"',
                         'ui_autoReload "0"', '"X" "slowWalk"', '"J" "toggle g_immersiveHUD"',
                         'set timescale 0.96', 'set pilot_tempo_down vstr pilot_step_95']:
            self.assertIn(expected, text)
        for forbidden in ["fs_game", "g_director", "g_skill", "quit", "extras.cfg", "hd_tempo"]:
            self.assertNotIn(forbidden, text)
        self.assertEqual(native.read_bytes(), b"original")
        native.write_bytes(b"later")
        source.write_text('set g_fov "93"')
        self.overlay()
        self.assertIn('g_fov "93"', self.cfg.read_text())
        self.assertEqual((self.profile / "before-controls/profile.bin").read_bytes(), b"original")
        self.assertEqual(native.read_bytes(), b"later")

    def test_setup_fallback_and_smoke_overrides(self):
        self.assertEqual(self.overlay(), ([], []))
        (self.setup / "D3BFGConfig.cfg").write_text(
            'set g_fov "90"\nset g_showHud "0"\nset r_fullscreen "1"\nset s_volume_dB "0"')
        self.assertEqual(self.overlay(True)[0], [])
        text = self.cfg.read_text()
        self.assertIn('g_fov "90"', text)
        self.assertIn('g_showHud "0"', text)
        self.assertNotIn("r_fullscreen", text)
        self.assertNotIn("s_volume_dB", text)


class EngineVersionTest(unittest.TestCase):
    def test_setup_binary_markers(self):
        legacy = b"g_directorLog\x00"
        second = legacy + b"directorVersion\x00"
        third = second + b"dir_v3_intent\x00"
        fourth = third + b"dir_v4_campaign\x00"
        fifth = fourth + b"dir_v5_campaign\x00"
        sixth = fifth + b"dir_v6_campaign\x00"
        self.assertEqual(engine_version(legacy), 1)
        self.assertEqual(engine_version(second), 2)
        self.assertEqual(engine_version(third), 3)
        self.assertEqual(engine_version(fourth), 4)
        self.assertEqual(engine_version(fifth), 5)
        self.assertEqual(engine_version(sixth), 6)
        seventh = b"dir_v7_campaign\x00"
        self.assertEqual(engine_version(legacy + seventh), 7)
        self.assertEqual(engine_version(sixth + seventh), 7)
        eighth = b"dir_v8_campaign\x00"
        self.assertEqual(engine_version(legacy + eighth), 8)
        self.assertEqual(engine_version(sixth + seventh + eighth), 8)


class ResumeTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = Path(folder.name)

    def write(self, name, timestamp, mode="2", difficulty="2", level="Communications Transfer",
              version=None, map_path=None, expansion="0", language="english"):
        folder = self.base / "savegame" / ("GAME-" + name)
        folder.mkdir(parents=True)
        meta = folder / "game.details"
        text = (f'mapName="{level}"\ndifficulty="{difficulty}"\ndirectorMode="{mode}"\n'
                f'expansion="{expansion}"\nlanguage="{language}"\n')
        if version is not None:
            text += f'directorVersion="{version}"\n'
        if map_path is not None:
            text += f'directorMap="{map_path}"\n'
        meta.write_text(text)
        os.utime(meta, (timestamp, timestamp))
        for file in ("gamedata.save", "gamedata.strings"):
            (folder / file).write_bytes(b"fixture")
        return folder

    def test_versions(self):
        self.write("legacy", 5)
        self.assertIsNone(latest(self.base, 2))
        self.write("second", 6, version=2)
        self.assertIsNone(latest(self.base, 3))
        self.write("third", 7, version=3)
        self.assertEqual(latest(self.base, 3), "third")
        self.assertEqual(latest(self.base, 2), "second")
        self.assertEqual(latest(self.base, 1), "legacy")

    def test_resume(self):
        self.assertIsNone(latest(self.base))
        self.write("autosave", 1)
        self.write("quick", 2)
        self.write("doom3_1", 3, mode="1")
        self.write("doom3_2", 4, difficulty="1")
        self.write("doom3_3", 5, level="Communications")
        self.write("invalid-slot", 6)
        (self.write("incomplete", 7) / "gamedata.save").write_bytes(b"")
        (self.write("classic", 8) / "game.details").write_text(
            'mapName="Communications Transfer"\ndifficulty="2"\n')
        self.assertEqual(latest(self.base), "quick")


    def test_v4_resumes_newest_supported_map(self):
        self.write("autosave", 1, version=4, map_path="game/comm1")
        self.write("quick", 2, version=4, map_path="game/recycling1")
        later = self.write("doom3_1", 3, version=4, map_path="game/recycling2")
        self.write("outside_pilot", 4, version=4, map_path="game/monorail")
        self.write("missing_map", 5, version=4)
        self.write("wrong_difficulty", 6, difficulty="1", version=4, map_path="game/comm1")
        self.assertEqual(latest(self.base, 4), "doom3_1")
        self.assertEqual(checkpoint_map(later, 4), "game/recycling2")
        self.assertIsNone(latest(self.base, 3))

    def test_v5_resumes_newest_complete_supported_slot(self):
        self.write("autosave", 1, version=5, map_path="game/comm1")
        self.write("quick", 2, version=5, map_path="game/recycling1")
        self.write("manual", 3, version=5, map_path="game/recycling2")
        fourth = self.write("previous_pilot", 4, version=4, map_path="game/recycling2")
        self.write("outside_pilot", 5, version=5, map_path="game/monorail")
        incomplete = self.write("incomplete", 6, version=5, map_path="game/recycling2")
        (incomplete / "gamedata.strings").unlink()
        self.assertIsNone(checkpoint_map(fourth, 5))
        self.assertEqual(latest(self.base, 5), "manual")

    def test_v6_chapter_order_and_launcher_match_original_campaign(self):
        definitions = (play.ROOT / "base/def/maps.def").read_text()
        campaign = re.findall(r"^mapDef game/(\w+) ", definitions, re.MULTILINE)[:27]
        header = Path(__file__).with_name("campaign.h").read_text()
        table = header.split("Chapters[] = {")[1].split("};")[0]
        self.assertEqual(re.findall(r'"(\w+)"', table), campaign)
        self.assertEqual(play.ORIGINAL_CAMPAIGN_MAPS, {"game/" + name for name in campaign})
        self.assertEqual(play.OPENING, "game/" + campaign[0])

    def test_v6_resumes_latest_original_campaign_slot(self):
        start = self.write("quick", 1, version=6, map_path=play.OPENING)
        self.write("autosave", 2, version=6, map_path="game/monorail")
        self.write("previous_pilot", 3, version=5, map_path="game/comm1")
        self.write("expansion", 4, version=6, map_path="game/erebus1")
        self.write("foreign_expansion", 5, version=6, map_path="game/monorail", expansion="1")
        self.write("foreign_language", 6, version=6, map_path="game/monorail", language="french")
        self.write("multiplayer", 7, version=6, map_path="game/mp/d3dm1")
        self.write("observer", 8, version=6, map_path="game/monorail", mode="1")
        self.write("wrong_difficulty", 9, version=6, map_path="game/monorail", difficulty="1")
        self.write("invalid_map", 10, version=6, map_path="game/../monorail")
        incomplete = self.write("incomplete", 11, version=6, map_path="game/monorail")
        (incomplete / "gamedata.strings").unlink()
        self.assertEqual(checkpoint_map(start, 6), play.OPENING)
        self.assertEqual(latest(self.base, 6), "autosave")
        finish = self.write("final", 12, version=6, map_path="game/hellhole")
        self.assertEqual(checkpoint_map(finish, 6), "game/hellhole")
        self.assertEqual(latest(self.base, 6), "final")

    def test_warmup_and_import_have_distinct_commands(self):
        importing = checkpoint_args("game/comm1", "directorstart", 4, True)
        self.assertEqual(importing, [
            "+com_disableAllSaves", "1", "+devmap", "game/comm1", "+wait", "150",
            "+g_directorImport", "1", "+loadgame", "directorstart", "+wait", "1", "+com_disableAllSaves", "0",
        ])
        resuming = checkpoint_args("game/recycling1", "quick", 4, False)
        self.assertIn("game/recycling1", resuming)
        self.assertNotIn("+g_directorImport", resuming)
        self.assertEqual(checkpoint_args("game/comm1", "directorstart", 5, True), importing)
        self.assertEqual(checkpoint_args("game/recycling1", "quick", 5, False), resuming)
        self.assertEqual(checkpoint_args("game/commoutside", None, 3, False), ["+devmap", "game/commoutside"])

    def test_v6_uses_normal_map_start_and_disables_saves_during_resume(self):
        self.assertEqual(checkpoint_args(play.OPENING, None, 6, False), ["+map", play.OPENING])
        self.assertEqual(checkpoint_args("game/monorail", "autosave", 6, False), [
            "+com_disableAllSaves", "1", "+map", "game/monorail", "+wait", "150",
            "+loadgame", "autosave", "+wait", "1", "+com_disableAllSaves", "0",
        ])


V3_LOG = """2026-12-20 13:00:59 new
0 start mode=2 skill=2 version=3
0 sample mastery=0.10 load=0.00
30000 sample mastery=0.20 load=0.20
40000 combat enemy=monster_demon_imp weapon=weapon_pistol berserk=0 finished=0 clean=0 actor=1
40000 combat enemy=monster_demon_imp weapon=weapon_shotgun berserk=0 finished=1 clean=1 actor=1
40000 kill owned=0 boost=0 actor=1
45000 combat enemy=monster_demon_imp weapon=unknown finished=1 clean=1 actor=2
45000 kill owned=1 boost=0 actor=2
46000 combat enemy=monster_zombie_fat weapon=weapon_fists berserk=1 finished=1 clean=1 actor=3
46000 kill owned=0 boost=3000 actor=3
60000 sample mastery=0.50 load=0.60
90000 sample mastery=0.55 load=0.10
"""


class ImportTest(unittest.TestCase):
    def test_retry_requires_two_identical_adoptions(self):
        one = ["1683 chapter map=maps/game/comm1 carried=1 mastery=0.57",
               "1683 import source=3 result=adopted slot=directorstart",
               "1683 restore mode=2 skill=2 random=123 spent=0 version=5"]
        play.verify_retry(["0 chapter map=maps/game/comm1 carried=0 mastery=0"] + one + one)
        for trace in (one, one + one[:2], one + one[:2] + [one[-1].replace("123", "321")]):
            with self.assertRaises(SystemExit):
                play.verify_retry(trace)

    def test_import_memory(self):
        self.assertEqual(campaign_memory(V3_LOG).splitlines(), [
            "4 0.550000 1 1 0.400000",
            "monster_demon_imp unknown 1 0",
            "monster_demon_imp weapon_shotgun 1 1",
            "monster_zombie_fat unknown 0 0",
        ])

    def test_restore_drops_warmup_and_abandoned_future(self):
        log = V3_LOG + """2026-12-20 13:35:01 resume
0 start mode=2 skill=2 version=3
20 sample mastery=0.99 load=1.00
65000 restore version=3
95000 sample mastery=0.25 load=0.50
"""
        self.assertEqual(campaign_memory(log).splitlines()[0], "4 0.250000 1 1 0.433333")

    def test_import_clones_source_and_preserves_occupied_slot(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            source = root / "v3"
            original = source / "base/savegame/GAME-autosave"
            original.mkdir(parents=True)
            (original / "game.details").write_text('mapName="Communications"\ndifficulty="2"\nexpansion="0"\n')
            (original / "gamedata.save").write_bytes(b"source checkpoint")
            (original / "gamedata.strings").write_bytes(b"source strings")
            (source / "base/director.log").write_text(V3_LOG)
            snapshot = {file: (file.read_bytes(), file.stat().st_mtime_ns) for file in source.rglob("*") if file.is_file()}
            base = root / "v4/base"
            base.mkdir(parents=True)
            slot = import_checkpoint(source, base)
            self.assertEqual(slot, "directorstart")
            self.assertFalse((base / "savegame/GAME-autosave").exists())
            imported = base / "savegame" / f"GAME-{slot}"
            self.assertEqual({file.name: file.read_bytes() for file in imported.iterdir()},
                             {file.name: file.read_bytes() for file in original.iterdir()})
            self.assertEqual((base / "director-import.txt").read_text(), campaign_memory(V3_LOG))
            self.assertEqual(import_checkpoint(source, base), slot)
            (imported / "gamedata.save").write_bytes(b"unrelated")
            with self.assertRaisesRegex(SystemExit, "already occupied"):
                import_checkpoint(source, base)
            self.assertEqual((imported / "gamedata.save").read_bytes(), b"unrelated")
            self.assertEqual({file: (file.read_bytes(), file.stat().st_mtime_ns)
                              for file in source.rglob("*") if file.is_file()}, snapshot)
            self.assertFalse(list(base.glob(".director-import-*")))


class LaunchTest(unittest.TestCase):
    def test_enpro_hd_uses_visuals_only_and_a_private_cache(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            retail = root / "retail"
            (retail / "maps").mkdir(parents=True)
            (retail / "maps/enpro.resources").touch()
            resources = root / "provider/Contents/Resources"
            (resources / "base/generated").mkdir(parents=True)
            (resources / "base/script").mkdir()
            pack = root / "support" / play.hd_pack.MOD
            for name in (*play.hd_pack.LAYERS, "def", "maps", "savegame", "script", "generated"):
                (pack / name).mkdir(parents=True)
            (pack / "materials/test.mtr").write_bytes(b"test")
            (pack / "textures/sub").mkdir()
            (pack / "textures/sub/test.tga").write_bytes(b"image")
            (pack / "models/test").touch()
            binary, shaders = root / "binary", root / "shaders"
            binary.write_bytes(b"g_directorLog\x00dir_v6_campaign\x00")
            shaders.mkdir()
            argv = ["play.py", "--version", "6", "--data", str(retail), "--smoke", str(root), "--enpro-hd"]
            mount = play.hd_runtime
            with (patch.object(Path, "home", return_value=root), patch.object(sys, "argv", argv),
                  patch("play.SUPPORT", pack.parent), patch("play.compatible", return_value=True),
                  patch("play.runtime", return_value=(binary, shaders)),
                  patch("play.subprocess.call", return_value=0) as engine,
                  patch("play.hd_runtime", side_effect=lambda profile, _, pack: mount(profile, resources, pack)),
                  redirect_stdout(io.StringIO())):
                play.main()
                profile = engine.call_args.kwargs["cwd"]
                self.assertEqual(profile.parent, root / "verification/v6/enpro-hd")
                args = engine.call_args.args[0]
                self.assertEqual(args[args.index("+map") + 1], "game/enpro")
                self.assertNotIn("fs_game", args)
                self.assertNotIn("+loadgame", args)
                self.assertEqual(args.count("+give"), 3)
                self.assertIn("enprostart", args)
                self.assertNotIn("+g_directorEnproKit", args)
                base = profile / "base"
                for name in play.hd_pack.LAYERS:
                    self.assertEqual((base / name).resolve(), pack / name)
                self.assertEqual((base / "maps").resolve(), retail / "maps")
                for name in ("def", "script", "savegame", "generated"):
                    self.assertFalse((base / name).exists())
                cache = Path(args[args.index("fs_basepath") + 1]) / "base"
                self.assertEqual((cache / "script").resolve(), resources / "base/script")
                self.assertEqual((cache / "generated").resolve(), profile / "HD Runtime/base/generated")
                play.main()
                (pack / "materials/test.mtr").unlink()
                with self.assertRaisesRegex(SystemExit, "Missing HD visuals"):
                    play.main()
                self.assertEqual(engine.call_count, 2)

    def test_v6_smoke_starts_clean_and_resumes_own_autosave(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            data = root / "retail"
            (data / "maps").mkdir(parents=True)
            for name in ("mars_city1", "monorail"):
                (data / "maps" / f"{name}.resources").touch()
            live = root / "Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot"
            v5 = play.prepare_profile(data, live / "v5", isolated=True)
            prior_save = v5 / "base/savegame/GAME-autosave"
            prior_save.mkdir(parents=True)
            v5_details = prior_save / "game.details"
            v5_details.write_bytes(b"previous pilot checkpoint")
            hd = root / "Library/Application Support/RBDOOM-3-BFG/mod_D3HDP_Lite"
            hd.mkdir(parents=True)
            (hd / "D3BFGConfig.cfg").write_text('set g_fov "95"\nbind "MOUSE2" "_zoom"\n')
            binary, shaders = root / "binary", root / "shaders"
            binary.write_bytes(b"g_directorLog\x00dir_v6_campaign\x00")
            shaders.mkdir()
            smoke = root / "smoke"
            argv = ["play.py", "--version", "6", "--data", str(data), "--smoke", str(smoke)]
            profile = smoke / "verification/v6" / v5.name
            base = profile / "base"
            autosave = base / "savegame/GAME-autosave"

            with (patch.object(Path, "home", return_value=root), patch.object(sys, "argv", argv),
                  patch("play.compatible", return_value=True),
                  patch("play.runtime", return_value=(binary, shaders)) as runtime,
                  patch("play.subprocess.call", return_value=0) as engine, redirect_stdout(io.StringIO())):
                play.main()
                runtime.assert_called_once_with(play.ROOT / "build/director-v6/RBDOOM Setup.app")
                self.assertEqual(engine.call_args.kwargs["cwd"], profile)
                first = engine.call_args.args[0]
                flags = {first[i + 1]: first[i + 2] for i, arg in enumerate(first) if arg == "+set"}
                self.assertEqual({key: flags[key] for key in ("g_skill", "g_director", "g_directorLog")},
                                 {"g_skill": "2", "g_director": "2", "g_directorLog": "1"})
                self.assertEqual(flags["fs_savepath"], str(profile))
                self.assertEqual(flags["r_fullscreen"], "0")
                self.assertEqual(flags["s_volume_dB"], "-60")
                self.assertEqual(first[first.index("+map") + 1], play.OPENING)
                self.assertEqual(first[-1], "+quit")
                for command in ("+devmap", "+loadgame", "+savegame", "+g_directorImport"):
                    self.assertNotIn(command, first)
                self.assertFalse((base / "savegame").exists())
                self.assertFalse((base / "director-import.txt").exists())
                self.assertIn('set g_fov "95"', (base / "director-controls.cfg").read_text())

                autosave.mkdir(parents=True)
                details = autosave / "game.details"
                details.write_text('difficulty="2"\ndirectorMode="2"\ndirectorVersion="6"\n'
                                   'directorMap="game/monorail"\nexpansion="0"\nlanguage="english"\n')
                for file in ("gamedata.save", "gamedata.strings"):
                    (autosave / file).write_bytes(b"native checkpoint")
                original = {file: (file.read_bytes(), file.stat().st_mtime_ns) for file in autosave.iterdir()}
                play.main()
                second = engine.call_args.args[0]
                self.assertEqual(second[second.index("+map") + 1], "game/monorail")
                self.assertEqual(second[second.index("+loadgame") + 1], "autosave")
                self.assertLess(second.index("+com_disableAllSaves"), second.index("+map"))
                self.assertNotIn("+savegame", second)
                self.assertEqual({file: (file.read_bytes(), file.stat().st_mtime_ns)
                                  for file in autosave.iterdir()}, original)

                details.write_bytes(b"foreign autosave")
                engine.reset_mock()
                with self.assertRaisesRegex(SystemExit, "Checkpoint preserved"):
                    play.main()
                engine.assert_not_called()
                self.assertEqual(details.read_bytes(), b"foreign autosave")
                self.assertEqual(v5_details.read_bytes(), b"previous pilot checkpoint")
                self.assertFalse((live / "v6").exists())

    def test_v5_smoke_imports_default_v3_and_resumes_own_checkpoint(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            support = root / "Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot"
            data = root / "retail"
            (data / "maps").mkdir(parents=True)
            for map_name in play.CAMPAIGN_MAPS:
                (data / "maps" / (Path(map_name).name + ".resources")).touch()
            source = play.prepare_profile(data, support / "v3", isolated=True)
            (source.parent / "pilot.lock").touch()
            original = source / "base/savegame/GAME-autosave"
            original.mkdir(parents=True)
            (original / "game.details").write_text('mapName="Communications"\ndifficulty="2"\nexpansion="0"\n')
            for file in ("gamedata.save", "gamedata.strings"):
                (original / file).write_bytes(b"source checkpoint")
            (source / "base/director.log").write_text(V3_LOG)
            binary, shaders = root / "binary", root / "shaders"
            legacy = b"g_directorLog\x00dir_v5_campaign\x00"
            binary.write_bytes(legacy + b"import source=3 result=adopted slot=directorstart\x00")
            shaders.mkdir()
            smoke = root / "smoke"
            argv = ["play.py", "--version", "5", "--data", str(data), "--smoke", str(smoke), "--run", "second"]
            profile = smoke / "verification/v5/runs/second" / source.name
            base = profile / "base"

            with (patch.object(Path, "home", return_value=root), patch.object(sys, "argv", argv),
                  patch("play.compatible", return_value=True),
                  patch("play.runtime", return_value=(binary, shaders)) as runtime,
                  patch("play.subprocess.call", return_value=0) as engine, redirect_stdout(io.StringIO())):
                with patch("play.verify_retry") as check:
                    play.main()
                    check.assert_called_once()
                runtime.assert_called_once_with(play.ROOT / "build/director-v5/RBDOOM Setup.app")
                self.assertEqual(engine.call_args.kwargs["cwd"], profile)
                first = engine.call_args.args[0]
                self.assertEqual(first.count("+g_directorImport"), 1)
                self.assertEqual(first.count("+loadgame"), 2)
                self.assertEqual(first.count("directorstart"), 2)
                self.assertLess(max(i for i, arg in enumerate(first) if arg == "+loadgame"),
                                first.index("+savegame"))
                self.assertEqual(first[-5:], ["+savegame", "directorsmoke", "+wait", "120", "+quit"])
                self.assertEqual((base / "director-import.txt").read_text(),
                                 "5" + campaign_memory(V3_LOG)[1:])
                imported = base / "savegame/GAME-directorstart"
                for name in play.SAVE_FILES:
                    self.assertEqual((imported / name).read_bytes(), (original / name).read_bytes())

                saved = imported.with_name("GAME-directorsmoke")
                saved.mkdir()
                for name in ("gamedata.save", "gamedata.strings"):
                    (saved / name).write_bytes(b"smoke checkpoint")
                details = saved / "game.details"
                details.write_text('difficulty="2"\ndirectorMode="2"\ndirectorVersion="5"\n'
                                   'directorMap="game/recycling2"\n')
                checkpoint = details.read_bytes()
                play.main()
                second = engine.call_args.args[0]
                self.assertEqual(second[second.index("+devmap") + 1], "game/recycling2")
                self.assertEqual(second[second.index("+loadgame") + 1], "directorsmoke")
                self.assertIn("+g_directorImport", second)
                self.assertEqual(second.count("+loadgame"), 1)
                self.assertNotIn("directorstart", second)
                self.assertNotIn("+savegame", second)
                self.assertEqual(details.read_bytes(), checkpoint)

                # A legacy helper could apply the flag to a different slot.
                patched = binary.read_bytes()
                binary.write_bytes(legacy)
                play.main()
                self.assertNotIn("+g_directorImport", engine.call_args.args[0])
                binary.write_bytes(patched)

                # A modified start copy cannot opt in, but normal resume still works.
                (imported / "gamedata.save").write_bytes(b"unrelated")
                play.main()
                command = engine.call_args.args[0]
                self.assertNotIn("+g_directorImport", command)
                self.assertEqual(command[command.index("+loadgame") + 1], "directorsmoke")


class HDLaunchTestCase(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.live = self.root / "Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot"
        self.smoke = self.root / "smoke"
        self.verification = self.smoke / "verification"
        self.data = self.root / "retail"
        (self.data / "maps").mkdir(parents=True)
        for name in ("mars_city1", "enpro", "monorail", "delta1", "delta3", "delta4"):
            (self.data / "maps" / f"{name}.resources").touch()
        pack = self.root / "Library/Application Support/RBDOOM-3-BFG" / play.hd_pack.MOD
        pack.mkdir(parents=True)
        (pack / "D3BFGConfig.cfg").write_text('set g_fov "95"\nbind "MOUSE2" "_zoom"\n')
        resources = self.root / "provider/Contents/Resources"
        (resources / "base").mkdir(parents=True)
        self.binary, shaders = self.root / "binary", self.root / "shaders"
        self.binary.write_bytes(f"g_directorLog\x00dir_v{self.version}_campaign\x00".encode())
        shaders.mkdir()
        mount = play.hd_runtime
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(patch.object(Path, "home", return_value=self.root))
        stack.enter_context(patch("play.compatible", return_value=True))
        stack.enter_context(patch("play.hd_pack.locate", return_value=pack))
        stack.enter_context(patch("play.hd_runtime", side_effect=lambda profile, _, pack: mount(profile, resources, pack)))
        self.runtime = stack.enter_context(patch("play.runtime", return_value=(self.binary, shaders)))
        self.engine = stack.enter_context(patch("play.subprocess.call", return_value=0))
        stack.enter_context(redirect_stdout(io.StringIO()))

    def start(self, pilot=None, *, smoke=True, run=None):
        argv = ["play.py", "--version", str(self.version), "--data", str(self.data)]
        if pilot:
            argv += [f"--{pilot}-hd"]
        if smoke:
            argv += ["--smoke", str(self.smoke)]
        if run:
            argv += ["--run", run]
        with patch.object(sys, "argv", argv):
            play.main()
        return self.engine.call_args.args[0], self.engine.call_args.kwargs["cwd"]

    def checkpoint(self, parent, slot, chapter, version):
        profile = play.prepare_profile(self.data, parent, isolated=True)
        folder = profile / "base/savegame" / f"GAME-{slot}"
        folder.mkdir(parents=True)
        (folder / "game.details").write_text(
            f'difficulty="2"\ndirectorMode="2"\ndirectorVersion="{version}"\n'
            f'directorMap="{chapter}"\nexpansion="0"\nlanguage="english"\n'
        )
        for name in ("gamedata.save", "gamedata.strings"):
            (folder / name).write_bytes(f"{slot} {name}".encode())
        return folder


class V7LaunchTest(HDLaunchTestCase):
    version = 7

    def test_enpro_arms_kit_only_on_fresh_start_and_restores_native_checkpoint(self):
        command, profile = self.start("enpro")
        self.runtime.assert_called_once_with(play.ROOT / "build/director-v7/RBDOOM Setup.app")
        self.assertEqual(profile.parent, self.verification / "v7/enpro-hd")
        self.assertEqual(command[command.index("+map") - 2:command.index("+map") + 2],
                         ["+g_directorEnproKit", "1", "+map", play.ENPRO])
        for name, value in (("g_skill", "2"), ("g_director", "2"), ("g_directorLog", "1"),
                            ("com_productionMode", "0"), ("fs_debug", "1"), ("r_fullscreen", "0"),
                            ("s_volume_dB", "-60")):
            self.assertEqual(command[command.index(name) + 1], value)
        self.assertIn('set g_fov "95"', (profile / "base/director-controls.cfg").read_text())
        for name in ("+give", "+savegame", "+loadgame", "+devmap"):
            self.assertNotIn(name, command)
        self.assertEqual(command[-1], "+quit")
        self.assertFalse((self.live / "v7").exists())

        autosave = self.checkpoint(profile.parent, "autosave", play.ENPRO, 7)
        command, _ = self.start("enpro")
        self.assertEqual(command[command.index("g_directorEnproKit") + 1], "0")
        self.assertLess(command.index("g_directorEnproKit"), command.index("+map"))
        self.assertEqual(command[command.index("+com_disableAllSaves"):command.index("+exec")], [
            "+com_disableAllSaves", "1", "+map", play.ENPRO, "+wait", "150",
            "+loadgame", "autosave", "+wait", "1", "+com_disableAllSaves", "0",
        ])
        for name in ("+give", "+savegame", "+g_directorEnproKit"):
            self.assertNotIn(name, command)

        detail = autosave / "game.details"
        detail.write_text(detail.read_text().replace('directorVersion="7"', 'directorVersion="6"'))
        self.engine.reset_mock()
        with self.assertRaisesRegex(SystemExit, "Checkpoint preserved"):
            self.start("enpro")
        self.engine.assert_not_called()
        self.assertIn('directorVersion="6"', detail.read_text())

    def test_monorail_smoke_imports_locked_copy_and_then_uses_native_save(self):
        live_parent = self.live / "v6/enpro-hd"
        live = self.checkpoint(live_parent, "quick", play.MONORAIL, 6)
        (live_parent / "pilot.lock").touch()
        with self.assertRaisesRegex(SystemExit, "Director 6 EnPro HD"):
            self.start("monorail")
        self.engine.assert_not_called()

        parent = self.verification / "v6/enpro-hd"
        quick = self.checkpoint(parent, "quick", play.MONORAIL, 6)
        with (parent / "pilot.lock").open("w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            with self.assertRaisesRegex(SystemExit, "Close Director 6 EnPro HD"):
                self.start("monorail")
        self.engine.assert_not_called()
        original = {name: ((quick / name).read_bytes(), (quick / name).stat().st_mtime_ns)
                    for name in play.SAVE_FILES}

        with self.assertRaisesRegex(SystemExit, "did not adopt"):
            self.start("monorail")
        command = self.engine.call_args.args[0]
        profile = self.engine.call_args.kwargs["cwd"]
        self.assertEqual(profile.parent, self.verification / "v7/monorail-hd")
        self.assertEqual(command[command.index("g_directorEnproKit") + 1], "0")
        self.assertEqual(command[command.index("+com_disableAllSaves"):command.index("+exec")], [
            "+com_disableAllSaves", "1", "+map", play.MONORAIL, "+wait", "150", "+g_directorImportMonorail", "1",
            "+loadgame", play.MONORAIL_EXPORT_SLOT, "+wait", "1", "+com_disableAllSaves", "0",
        ])
        self.assertEqual(command[-7:], ["+wait", "2", "+savegame", "monorailstart", "+wait", "120", "+quit"])
        exported = profile / "base/savegame" / f"GAME-{play.MONORAIL_EXPORT_SLOT}"
        for name, (data, modified) in original.items():
            for folder in (quick, exported):
                self.assertEqual((folder / name).read_bytes(), data)
                self.assertEqual((folder / name).stat().st_mtime_ns, modified)
            self.assertEqual((live / name).read_bytes(), data)
        self.assertFalse(list((profile / "base").glob(".monorail-import-*")))

        (quick / "gamedata.save").write_bytes(b"Later v6 progress")

        def adopt_checkpoint(_, *, cwd, **kwargs):
            with (cwd / "base/director.log").open("a") as log:
                print("30 import source=6 chapter=14", file=log)
            self.checkpoint(cwd.parent, play.MONORAIL_START_SLOT, play.MONORAIL, 7)
            return 0

        self.engine.side_effect = adopt_checkpoint
        command, _ = self.start("monorail")
        self.assertIn("+g_directorImportMonorail", command)
        self.assertEqual((exported / "gamedata.save").read_bytes(), original["gamedata.save"][0])

        self.engine.side_effect = None
        later = self.checkpoint(profile.parent, "quick", "game/delta1", 7)
        os.utime(later / "game.details", (2000000000, 2000000000))
        command, _ = self.start("monorail")
        self.assertEqual(command[command.index("+map") + 1], "game/delta1")
        self.assertEqual(command[command.index("+loadgame") + 1], "quick")
        for name in ("+g_directorImportMonorail", "+give", "+savegame"):
            self.assertNotIn(name, command)
        self.assertFalse((self.live / "v7").exists())


class V8LaunchTest(HDLaunchTestCase):
    version = 8
    adoption = "30 import source=7 chapter=18 run=124 wins=355 clean=280 mastery=0.83 credit=9"

    def test_fresh_campaign_starts_at_original_opening_and_resumes_v8(self):
        command, profile = self.start()
        self.runtime.assert_called_once_with(play.ROOT / "build/director-v8/RBDOOM Setup.app")
        self.assertEqual(profile.parent, self.verification / "v8")
        self.assertEqual(command[command.index("+map") + 1], play.OPENING)
        for option in ("+g_directorImportDelta", "+loadgame", "+devmap", "+savegame"):
            self.assertNotIn(option, command)
        self.assertFalse((profile / "HD Runtime").exists())

        self.checkpoint(profile.parent, "autosave", play.OPENING, 8)
        command, _ = self.start()
        self.assertEqual(command[command.index("+loadgame") + 1], "autosave")

    def test_delta_smoke_imports_locked_copy_and_resumes_native_save(self):
        live_parent = self.live / "v7/monorail-hd"
        self.checkpoint(live_parent, "quick", play.DELTA, 7)
        (live_parent / "pilot.lock").touch()
        with self.assertRaisesRegex(SystemExit, "Start the Director 7 Monorail HD"):
            self.start("delta")
        self.engine.assert_not_called()

        parent = self.verification / "v7/monorail-hd"
        quick = self.checkpoint(parent, "quick", play.DELTA, 7)
        original = {name: ((quick / name).read_bytes(), (quick / name).stat().st_mtime_ns)
                    for name in play.SAVE_FILES}
        with (parent / "pilot.lock").open("w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            with self.assertRaisesRegex(SystemExit, "Close Director 7 Monorail HD"):
                self.start("delta")
        self.engine.assert_not_called()

        def adopt_checkpoint(_, *, cwd, **kwargs):
            with (cwd / "base/director.log").open("a") as log:
                print(self.adoption, file=log)
            self.checkpoint(cwd.parent, play.DELTA_START_SLOT, play.DELTA, 8)
            return 0

        self.engine.side_effect = adopt_checkpoint
        command, profile = self.start("delta", run="second")
        self.assertEqual(profile.parent, self.verification / "v8/delta-hd/runs/second")
        self.assertEqual(command[command.index("+com_disableAllSaves"):command.index("+exec")], [
            "+com_disableAllSaves", "1", "+map", play.DELTA, "+wait", "150", "+g_directorImportDelta", "1",
            "+loadgame", play.DELTA_EXPORT_SLOT, "+wait", "1", "+com_disableAllSaves", "0",
        ])
        self.assertEqual(command[-7:], ["+wait", "2", "+savegame", play.DELTA_START_SLOT, "+wait", "120", "+quit"])
        for option, value in (("g_skill", "2"), ("g_director", "2"), ("g_directorLog", "1"),
                              ("com_productionMode", "0"), ("fs_debug", "1")):
            self.assertEqual(command[command.index(option) + 1], value)
        self.assertEqual(command[command.index("fs_basepath") + 1], str(profile / "HD Runtime"))
        self.assertIn('set g_fov "95"', (profile / "base/director-controls.cfg").read_text())
        self.assertFalse((self.live / "v8").exists())
        exported = profile / "base/savegame" / f"GAME-{play.DELTA_EXPORT_SLOT}"
        for name, (data, modified) in original.items():
            for folder in (quick, exported):
                self.assertEqual((folder / name).read_bytes(), data)
                self.assertEqual((folder / name).stat().st_mtime_ns, modified)
        self.assertFalse(list((profile / "base").glob(".delta-import-*")))

        self.engine.side_effect = None
        command, _ = self.start("delta", run="second")
        self.assertEqual(command[command.index("+loadgame") + 1], play.DELTA_START_SLOT)
        self.assertNotIn("+g_directorImportDelta", command)
        later = self.checkpoint(profile.parent, "quick", "game/delta4", 8)
        os.utime(later / "game.details", (2000000000, 2000000000))
        command, _ = self.start("delta", run="second")
        self.assertEqual(command[command.index("+map") + 1], "game/delta4")
        self.assertEqual(command[command.index("+loadgame") + 1], "quick")
        for option in ("+g_directorImportDelta", "+give", "+savegame"):
            self.assertNotIn(option, command)

    def test_delta_rejects_invalid_source_and_occupied_export(self):
        parent = self.verification / "v7/monorail-hd"
        quick = self.checkpoint(parent, "quick", play.DELTA, 7)
        (parent / "pilot.lock").touch()
        details = quick / "game.details"
        original = details.read_text()
        for old, new in (('difficulty="2"', 'difficulty="1"'),
                         ('directorMode="2"', 'directorMode="1"'),
                         ('directorVersion="7"', 'directorVersion="6"'),
                         (play.DELTA, play.MONORAIL), ('expansion="0"', 'expansion="1"'),
                         ('language="english"', 'language="french"')):
            with self.subTest(invalid=new):
                details.write_text(original.replace(old, new))
                with self.assertRaisesRegex(SystemExit, "needs a Director 7 Delta quicksave on Veteran"):
                    self.start("delta")
        details.write_text(original)
        exported = self.checkpoint(self.verification / "v8/delta-hd", play.DELTA_EXPORT_SLOT, play.MONORAIL, 7)
        saved = (exported / "game.details").read_bytes()
        with self.assertRaisesRegex(SystemExit, "Delta import slot is already occupied. Checkpoint preserved"):
            self.start("delta")
        self.assertEqual((exported / "game.details").read_bytes(), saved)
        self.engine.assert_not_called()

    def test_delta_live_uses_default_source_and_blocks_foreign_autosave(self):
        parent = self.live / "v7/monorail-hd"
        quick = self.checkpoint(parent, "quick", play.DELTA, 7)
        (parent / "pilot.lock").touch()
        destination = self.live / "v8/delta-hd"
        autosave = self.checkpoint(destination, "autosave", play.DELTA, 7)
        details = (autosave / "game.details").read_bytes()
        with self.assertRaisesRegex(SystemExit, "No compatible pilot save. Checkpoint preserved"):
            self.start("delta", smoke=False)
        self.assertEqual((autosave / "game.details").read_bytes(), details)
        self.engine.assert_not_called()

        command, profile = self.start("delta", smoke=False, run="second")
        self.assertEqual(profile.parent, destination / "runs/second")
        flag = command.index("+g_directorImportDelta")
        self.assertEqual(command[flag:flag + 4], ["+g_directorImportDelta", "1", "+loadgame", play.DELTA_EXPORT_SLOT])
        for option in ("+savegame", "+quit"):
            self.assertNotIn(option, command)
        exported = profile / "base/savegame" / f"GAME-{play.DELTA_EXPORT_SLOT}"
        for name in play.SAVE_FILES:
            self.assertEqual((exported / name).read_bytes(), (quick / name).read_bytes())
        self.assertFalse(self.verification.exists())

    def test_delta_smoke_requires_current_full_import_and_native_checkpoint(self):
        parent = self.verification / "v7/monorail-hd"
        quick = self.checkpoint(parent, "quick", play.DELTA, 7)
        (parent / "pilot.lock").touch()
        profile = play.prepare_profile(self.data, self.verification / "v8/delta-hd", isolated=True)
        timeline = profile / "base/director.log"
        timeline.write_text(self.adoption + "\n")

        with self.assertRaisesRegex(SystemExit, "did not adopt the Delta checkpoint"):
            self.start("delta")
        exported = profile / "base/savegame" / f"GAME-{play.DELTA_EXPORT_SLOT}"
        original = (exported / "gamedata.save").read_bytes()
        (quick / "gamedata.save").write_bytes(b"Later v7 progress")

        def write_import(line):
            def engine(*args, **kwargs):
                with timeline.open("a") as log:
                    print(line, file=log)
                return 0
            return engine

        self.engine.side_effect = write_import("30 import source=7 chapter=18")
        with self.assertRaisesRegex(SystemExit, "did not adopt the Delta checkpoint"):
            self.start("delta")
        self.engine.side_effect = write_import(self.adoption)
        with self.assertRaisesRegex(SystemExit, "did not write a native Delta checkpoint"):
            self.start("delta")
        self.assertEqual((exported / "gamedata.save").read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
