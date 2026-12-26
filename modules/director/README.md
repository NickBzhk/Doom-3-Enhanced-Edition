# Director pilot

Read the [specification](../../docs/director-spec.md) for current rules and the [development journal](../../docs/director-journal.md) for each pilot’s goals and results. This module is independent of HD and New Game+.

## Start from the Setup game

Choose **RBDOOM Fork** in Setup. In the installed game open **DOOM 3 → Campaign → New Game** and select **Classic** or **Director**. The next screen selects difficulty separately. Nightmare uses the original unlock. Open **Expansions** to start an add-on. Director runs have their own quicksave and autosave and appear with a Director prefix in Load Game. Diagnostics can be enabled with `g_directorLog 1`.

## Resume the isolated Director 8 pilot on Apple Silicon

Open [Play Director 8 Delta HD.command](Play%20Director%208%20Delta%20HD.command) to continue the Veteran campaign with HD visuals, personal controls and diagnostics. Keep `build/director-v8/RBDOOM Setup.app` available. A new profile without a prepared v8 checkpoint needs the v7 Monorail HD quicksave at Delta Labs Sector 3. Close the earlier pilot first. The shortcut copies that slot under a lock and requests adoption only on the reserved copy. It never writes back to v7.

The default profile lives under `~/Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot/v8/delta-hd/<installation key>/`. Until a native save exists, the shortcut reuses the staged copy. After that it resumes the newest complete v8 save, including a prepared `deltastart`. Keep using this shortcut to continue. For an independent fresh original campaign use `python3 -B modules/director/play.py --version 8` without the HD shortcut. The two profiles are separate.

### Reading the v8 log

Follow `scout use` and `scout fresh` through `approach delivered`, then compare the same actor's contact, visibility and kill records. A candidate is not a delivery. Check `lockdown skip` for the screening stage. Count actual blocked touches separately from holds. After a death look for `retry death` with `persisted=1`. An isolated death does not grant relief. On reload check the run, chapter, location and `relief` as the player returns to the same area.

## Director 7 comparison on Apple Silicon

Choose a shortcut in this directory. Both start on Veteran with local diagnostics, your compatible controls and HD visuals. The original campaign and its retail scripts remain active. Keep `build/director-v7/RBDOOM Setup.app` in place.

* [Continue Monorail HD](Play%20Director%207%20Monorail%20HD.command) resumes the newest complete v7 checkpoint in the continuation profile. On an unprepared profile it takes a locked copy of the default v6 EnPro HD Monorail quicksave. Close the previous pilot first. The importer accepts only the reserved `monorailexport` slot. Keep using the shortcut until you have made a native save. If the prepared profile already contains `monorailstart`, it needs no import.
* [Start EnPro HD](Play%20Director%207%20EnPro%20HD.command) starts a separate run. The engine adds the shotgun, machine gun and chaingun once before the native autosave. Reopening the shortcut resumes the latest compatible save without replenishing the kit.

Profiles live under `~/Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot/v7/`, in `monorail-hd` and `enpro-hd`. Each installation key has its own `base/savegame`, `base/director.log`, restart history and writable HD cache. Use `--run NAME` for another profile. The two shortcuts share neither saves nor results. They require the installed Mac port, retail BFG data and local D3HDP Lite pack. They leave HD and New Game+ saves alone.

### Previous campaign comparison

Open **Play Director 6.command** in this directory. It starts the original campaign on Veteran from Mars City with diagnostics enabled. For a first impression, play through the first three chapters. Continue in the same profile at any time. Allow the opening scenes and any loading screens to finish.

The shortcut runs the helper in `build/director-v6/RBDOOM Setup.app` with the matching shaders, compatible Mac Source Ports libraries, local English retail data and Python 3. Use `--setup PATH` for another matching build and `--data PATH` for another retail base directory. It runs locally without Steam and keeps the installed apps and other pilots intact.

A fresh launch uses the normal map command and native autosave. The next launch warms up the saved map with saving disabled before restoring the newest complete v6 checkpoint in the profile. A conflicting autosave blocks launch. The v6 shortcut never imports an older save or log. Use `--run second` for a separate campaign. Existing v1–v5 shortcuts require their matching retained helpers.

The default v6 profile is under `~/Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot/v6/<installation key>`. The game stores checkpoints in `base/savegame`. A separate `base/director-retry.bin` holds only bounded recent failure records. It is optional on resume. No log or retry data is uploaded.

### EnPro with HD visuals

Open **Play Director 6 EnPro HD.command** for a separate Veteran run starting at EnPro Plant. This shortcut requires the local D3HDP BFG Lite folder under the game's Application Support directory. It uses the same packaged v6 engine and diagnostic settings. Continue with this shortcut to resume the newest compatible save, including later chapters. The original v6 shortcut still opens the Mars City run.

On a fresh EnPro HD start or a first resume from the original EnPro autosave, the shortcut grants a shotgun, machine gun and chaingun with their normal pickup ammunition. It requests a separate enprostart save and leaves the original autosave intact. Later saves receive no extra weapons. The Director starts with no inherited experience, fatigue, observed opponents or supply credit. Saves and the image cache stay under `v6/enpro-hd/<installation key>`. The launcher mounts only the [Setup visual layers](../launcher/README.md#optional-hd-textures) over the isolated base profile. The source port supplies the engine definitions. The retail installation supplies the campaign. Leave the HD pack and the source port in place. The first uncached launch can take longer.

### Previous three-chapter comparison

Open **Play Director 5.command** in this directory. It runs the helper and matching shaders from the pilot Setup bundle. Keep that bundle in place. Play Communications, Monorail Skybridge and Recycling Sector in order on Veteran. Stop for feedback after Recycling Sector. The Director becomes inactive on the next map.

The first launch requires a completed default v3 run with its local timeline and a stock Veteran autosave entering Communications. Close the old game first. The shortcut copies that checkpoint into the isolated v5 profile and imports a summary of earlier combat when restoring the copy. Keep the v3 profile intact. The v4 profile is independent and never migrated. Allow both loading screens to finish. F5 and F9 remain optional. If you die before saving, loading the reserved directorstart slot again restarts the pilot from the original inventory and imported experience. Replaying that slot discards progress after the start. Load your most recent v5 save to keep that progress. Keep the original v3 autosave, its copied slot and director-import.txt intact. The fix cannot reconstruct earlier unrecorded combat.

The shortcut accepts `--setup PATH` for another v5 Setup bundle and `--data PATH` for the retail base folder. Defaults are `build/director-v5/RBDOOM Setup.app` and the standard RBDOOM-3-BFG application support folder. It requires the compatible Mac Source Ports app, Python 3 and local English game resources. It leaves installed apps untouched and runs without Steam.

Saves live under `~/Library/Application Support/NickBzhk/RBDOOM Fork/Director Pilot/v5/<installation key>/base/savegame`. On reopening, the shortcut selects the newest complete matching pilot slot. A map warm-up with saving disabled precedes restoration. With no v5 save, the shortcut repeats the import. A foreign or incomplete autosave blocks startup to protect that slot. Use `--run second` for an independent playthrough from the same v3 checkpoint.

The four previous shortcuts select their own retained profiles and Setup bundles under `build/director`, `build/director-v2`, `build/director-v3` and `build/director-v4`. The shortcuts reject mismatched helpers and save versions. Unversioned Director slots belong to prototype 1.

The local timeline is `base/director.log` next to the save directory. It appends across launches. The parent profile's `engine.log` captures the most recent engine launch. Both can reveal surprises. Review them after playing. The first column in the timeline is gameplay milliseconds except for wall-clock launch separators. A restore can move the game clock backward. The temporary warm-up starts a new sequence, then the restore line identifies the actual saved sequence.

### Personal settings

The v5 through v8 shortcuts refresh compatible settings on every launch. The launcher reads `~/Library/Application Support/RBDOOM-3-BFG/mod_D3HDP_Lite/D3BFGConfig.cfg` first. If unavailable it looks in `~/Library/Application Support/NickBzhk/RBDOOM Launcher/ForkProfiles/<installation key>/base`. Without either source it keeps the pilot settings. Change imported preferences in the source profile to retain them across launches.

The launcher writes a filtered `base/director-controls.cfg` in the pilot. It backs up the previous pilot configuration and profile once under `before-controls` beside `base`. It imports supported numeric settings and recognized bindings only. It leaves HD files, scripts, campaign progress and difficulty unlocks alone. The HD HUD toggle controls Immersive HUD so peek and aim remain available. The walking toggle uses slowWalk. The tempo keys use locally generated presets and read only the initial preset number from HD autoexec. Smoke tests keep a quiet window and print the active settings to engine.log.

### Reading the v7 log

Read the restore marker after the warm-up. A converted checkpoint reports the imported run, wins, mastery and remaining credit. Compare `inventory` for ownership, reserve and clip separately. A negative clip means the weapon has not yet initialized its magazine.

Use `candidate`, `retry`, `spawn`, `contact`, `in-view` and combat events to distinguish decisions from outcomes. Check `local` against `live`, and compare ordinary spending, reserved weight and `surgeSpent` separately. The oxygen and return estimates are in milliseconds. For doors, follow staging, opening, release, first attack and observed attack status. A scouting success or a hold without a player touch does not establish what the player experienced.

### Reading the v6 log

The chapter record includes the run ID and original seed. The start record contains the derived chapter seed. A restore identifies the slot category, chapter, run ID and local retry relief. Check that the warm-up and restored run are separated before counting. Use `retry death`, `persisted`, `relief` and `retry progress` to distinguish a recorded failure from a manual reload. The `phase` value follows the Phase enumeration in campaign.h.

The physical population is `live`. Only a subset can be `remote`. Follow `pursuit` changes and the engagement count before diagnosing a stall. A `scout scan` summarizes checks and rejection counts. A single point can be tested repeatedly. The `ok` count is neither unique opportunities nor encounters. Look for `scout use` with age and revalidation outcome, then `ambush armed` and `ambush release` or `approach delivered`. The sampling and scouting costs are separate. Sampling peaks include diagnostic work and can include asset or entity creation.

### Supply and pickups since v5

Each sample includes `pool`, `ammo`, `firepower`, `need`, `heavy`, `melee`, `stress`, `crisis` and `credit`. Compare `supply encounter` with the subsequent `supply pickup` lines. `base_reserve` includes the normal grant. Add `extra` for the final reserve. Compare the balance on both sides of a save or chapter transition. A `sequence` line records eligibility. Only `sequence_rest` in active mode means that an activation was withheld.

A `pickup-response armed` line records a candidate only. Follow it to `cancel`, `skip` or `delivered`. Match the actor number on delivery to the ordinary `spawn presence` record. Count that actor once. Check that rejected candidates leave the random state, spending and credit intact. For a reload check, save during the wait, restore and compare the resulting actor type and accounting on each branch. The timing replay has no item events and cannot validate this path.

## Build and configuration

Enable `-DRBDOOM_DIRECTOR=ON` in the [fork engine build](../engine/README.md). The default CMake setting is off. The portable C++17 implementation uses existing game events, dictionaries, AAS, rendering and sound. The optional macOS shortcut is separate. Build the matching Setup archive with `python3 modules/engine/pack.py`. To use a separate executable built against the same staged shaders, pass `--executable build/director-v6/RBDoom3BFG`. Package the launcher using the [Setup guide](../launcher/README.md) and use its resulting bundle with the shortcut.

| Setting | Meaning |
| --- | --- |
| `g_director 0` | Default. Ordinary new maps. |
| `g_director 1` | Observe new pilot maps and record candidate decisions without executing them. |
| `g_director 2` | Active on original campaign maps. Select Veteran with `g_skill 2`. Protected chapters retain only tracking and continuity. |
| `g_directorLog 1` | Append local diagnostics. Disabled by default. |
| `g_directorEnproKit 1` | One fresh direct EnPro start on Veteran, active mode only. |
| `g_directorImportDelta 1` | Adopt the reserved v7 Delta copy on the next qualified restore. |
| `g_directorImportMonorail 1` | Retained v7 helper only. Adopt the reserved v6 copy. |
| `g_directorSeed N` | Nonzero seed for reproducible policy tests. Zero chooses a seed for each new run. |

Select settings before loading a fresh map. In a separate test profile use `+set g_skill 2 +set g_director 2 +set g_directorLog 1 +devmap game/commoutside`. Leave gameplay event forwarding unset. The saved world determines mode on reload. For ordinary play launch the regular fork profile. To remove support entirely, rebuild with the option off and repackage. Retain pilot saves with a compatible build.

## Test

From the repository root run the following on macOS. The policy test also runs without the game on Linux or Windows with a C++17 compiler.

```sh
mkdir -p build/director-v8
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic modules/director/test.cpp -o build/director-v8/test
build/director-v8/test
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic modules/director/test_retry.cpp -o build/director-v8/test_retry
build/director-v8/test_retry
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsyntax-only modules/director/test_doors.cpp
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsyntax-only modules/director/test_approach.cpp
python3 -B modules/director/test_play.py
```

For v8 use an isolated scratch directory. Stage a complete v7 Delta Labs Sector 3 quicksave at `verification/v7/monorail-hd/<installation key>/base/savegame/GAME-quick` with an empty `pilot.lock` beside the key directory. Run the Delta shortcut twice with `--smoke <scratch-directory>`. Check the one-time import, native save and subsequent restore. Verify identical inventory, run ID, spending and random state. Compare the three source files before and after the run.

To exercise retry recording, use only the disposable v8 smoke profile and packaged helper. Leave `g_director 2` and `g_directorLog 1` enabled, set `com_disableAllSaves 1` and use the following sequence after the ordinary map warm-up.

```sh
+loadgame deltastart +wait 120 +damage player1 1000 +wait 75 \
+loadgame deltastart +wait 120 +damage player1 1000 +wait 75 \
+loadgame deltastart +wait 120 +quit
```

Look for two `retry death` records with `persisted=1`. The first reload must report `relief=0`, the second `relief=1`. Restart the helper and reload the same slot without further damage. Relief must still be active. Keep the smoke profile and its retry file separate from player saves.

Run each v7 shortcut twice with `--smoke <scratch-directory>`. For Monorail, first stage a verified copy of the v6 quicksave under `verification/v6/enpro-hd/<installation key>/base/savegame/GAME-quick` and an empty `pilot.lock` alongside the key directory. The smoke path never imports a live save. Check the import marker, the native v7 checkpoint, and an unchanged run, seed, equipment and spending on resume. For EnPro verify weapon ownership in the first autosave and on reload. Compare the three checkpoint files before and after resume. Test competing launches, incorrect metadata, missing helpers and incomplete slots.

### Forward placement check

The `approach depth` record reports zero for radial fallback and one or two for a candidate beyond open portals. Only `approach delivered` confirms successful placement. Match the actor to its ordinary spawn and supply entries. Count the delivery once. These records describe staging. Use contact and visibility records separately when assessing gameplay.

On an isolated copy, sample grounded positions and headings near map items, screen the current view and verify that blocked portals cannot be selected. Let the player settle before scheduling a known ordinary actor. Check for one delivery, ordinary weight and one credit entry. Recheck with a moving player and with the door reserved. An instrumented Apple Silicon check found candidates at both depths and delivered a two-area approach on a controlled plan. Actual frequency and the time until contact need player feedback. Windows and Linux remain untested.

### Timing regression check

Compile the trace reader and pass one uninterrupted local session from the initial start through the end of the chapter. Use a separate file if the timeline includes warm-up sessions or restores.

```sh
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic modules/director/replay.cpp -o build/director-v8/replay
build/director-v8/replay "/path/to/director.log"
```

For the four-chapter v7 comparison use `build/director-v8/replay --v7-monorail "/path/to/v7/monorail-hd/<installation key>/base/director.log"`. This fixture starts with an unspent Monorail checkpoint, drops warm-ups and discarded observations past each restore, and stops at the carried Delta Labs Sector 3 entry. It estimates the first opening from the earliest ready sample or decision. The recorded random state seeds the first comparison.

For the five-chapter v6 comparison run `build/director-v8/replay --v6-enpro-campaign "/path/to/v6/enpro-hd/<installation key>/base/director.log"`. This reader recognizes the equipped launch, warm-up and rollback of the specific comparison route. Keep raw logs private. Run its negative controls and review the separately labelled oxygen and arrival assumptions. The general single-map reader remains available for other traces.

Use an uninterrupted single-map v2 through v8 log. Include the chapter line immediately preceding a v4 or later start to recover the incoming mastery and opening delay. A v2 or v3 replay starts with the minimum opening delay. Supply an optional seed after the log path. For a v2 run with a suspected power-up, append the estimated start and end times in gameplay milliseconds after the seed. Run once without this assumption for comparison. The reader rejects combined sessions and restores.

For v3 and later use the recorded pooled supply. For v5 and later use the observed ranged need, heavy threat and firepower. Earlier versions lack that information. V6 also uses chapter, dialogue and retry state. The timing replay models fresh actors with finite lifetimes. It cannot infer whether a historical survivor lost contact. Ignore the old global saw flag. The simulation does not reconstruct missing pickups, movement through geometry or new combat outcomes.

The reader feeds the same scheduler every 250 ms. It holds the last reading for movement, resources and combat between samples and uses area transitions as additional progress evidence. V2 only supplies pooled ammo and a combat flag. Assume one attacker while that flag is set. Treat a brief unsafe sample as transient while continuing to block placement there. Exclude recorded Director kills from the input and model new lifetimes of 5.5 and 9.5 seconds. Simulate immediate placement, two misses per stage and total rejection. A further run tests depletion without inferred v2 power. V3 uses the remaining boost time recorded with each kill and counts down between samples. Count groups only once a second stage succeeds. Challenge and flow count first deliveries. Boosted counts individual arrivals.

This test measures scheduling opportunities. It cannot recreate positions, exact controls, damage caused by a new opponent, optional triggers, door logic or the player's future choices. Exercise real navigation separately. Keep traces and local fixtures outside version control.

### Verification on Apple Silicon

The [v8 results](../../docs/director-journal.md#director-8--reliable-encounters) distinguish the packaged runtime from instrumented trials. To reproduce the group check in a separate development build, choose a clear position with a verified retreat, release the test hold and seed a pending indoor three-stage challenge. Keep inventory full and the tester invulnerable. First check an empty introduction history. Then mark six eligible campaign roles familiar. Allow the regular frame loop to choose and place actors. Expect the hold only after two live local group members and check its release separately. Never ship the fixture.

* Run the policy suite under address and undefined behavior sanitizers. Check both version markers and isolated saves. Verify that the eight engine translation units with hooks also compile with the feature disabled.
* Compare the packaged executable and each shader against the runtime archive. Perform the two shortcut checks above, then exercise the packaged helper in classic, observation and active modes in independent profiles.
* In a controlled local session, grant a timed power-up and save while a group is active. Verify the remaining budget, current plan, player targeting and lack of a duplicate on reload. Confirm that observation logs valid placements without creating actors. Classic should leave the timeline and save metadata untouched.
* In a separate instrumented build, simulate recent clean wins. Check temporary door interception, release on invalidation and release on restore during a fight. Exercise the normal damage hook under a power-up. Look for a combat line with the right weapon, hit count, damage and boost marker. Never package the instrumented build.
* For a real run, compare choice, placement, contact, camera exposure, combat and kill lines with the player's account. Review the technical specification and timeline after the chapter to avoid spoilers.

The first two human runs completed the chapter. V2's occasional additions were noticeable but easy. The v3 scheduling sweep over the v2 run produced groups at the observed pace across 32 seeds, two modeled lifetimes and both successful placement models. All total-rejection and low-ammo controls without power stayed empty. Adding a plausible boost interval exercised both combat intents. In the packaged helper the active session retained group spending on restore, the observer reported viable candidates, and classic created no Director timeline or save markers. The launch and resume checks preserved the Veteran checkpoint byte for byte.

A separate map probe supplied velocities near the upper decile and at the maximum smoothed speed of the v2 trace. Valid approaches existed at both speeds. Many headings near doors failed navigation or visibility checks. These probes sample local geometry and do not reconstruct the route.

The v3 human run completed Communications Transfer. A 32-seed sweep of its timing trace exercised both combat intents in the v4 scheduler. Total rejection delivered nothing. Two isolated door probes demonstrated hidden waiting and native activation on player touch. A separate instrumented test spawned Pinky and a cacodemon in ordinary play. No large door placement was confirmed. The packaged v4 pilot preserved the source checkpoint and restored a new v4 checkpoint. Triggering both native map exits in a controlled run retained combat history across all three chapters. These checks bypass normal objective progression.

The v4 player cleared the first two chapters and exhausted ranged supplies in the third. The v5 comparison started at the same checkpoint. See the completed playtest in the journal. Verify normal objective progression. Complete coverage of optional activations and door combinations and runtime checks on Windows and Linux remain open.

### Prototype 5 verification

On Apple Silicon both the enabled and disabled configurations linked. The enabled Setup passed signature checks and matched the packaged executable and all 137 staged shaders. The shortcut imported the copied Veteran checkpoint and resumed an isolated v5 save. All six files across the two verification slots were unchanged on resume. Separate classic and observation runs confirmed that neither delivered a supplement. Classic created no Director metadata. The disabled engine loaded a campaign map and saved an ordinary slot.

For an end-to-end supply check, start an isolated copy, allow a group to deliver, save before collecting a stock box and save again after collecting it. Restore each checkpoint. Confirm the same balance after collecting on the earlier branch and no second grant on the later branch. In the controlled test, native exit triggers transferred the unspent credit through both transitions. These checks bypassed normal traversal. A separate instrumented engine verified shortening of a dormant sequence and the standard shell grant after credit ran out. The instrumented engine is excluded from Setup. See the [journal](../../docs/director-journal.md) for results and the remaining human test.

The v5 reload fix was tested with a death before the first manual save, a repeat load of directorstart and a controlled map exit. A separate control used identical stock data under another slot name and remained classic. The native pilot save and a copy of the existing next-chapter autosave both resumed without importing the start. To repeat the death check in an isolated profile, use the developer testDeath command, reload directorstart before saving, then compare the two adoption records. Verify that the subsequent native exit logs carried=1. Leave the live pilot and its saves untouched.

For the v5 pickup response, the Apple Silicon Setup helper resumed an earlier v5 autosave. In an isolated instrumented run, stage a real eligible item near the player, establish a familiar summon type and select a valid walk route. Collect through the native pickup method. Save during the wait and restore in the regular executable. Compare the simulation time, type, weight and credit across branches. Actor numbers may change after restore. Repeat with outstanding credit, renewed combat, an empty roster and a blocked route. The controlled checks passed on macOS. Normal encounter frequency, Windows and Linux remain unverified.


### Prototype 6 verification

Use the [journal](../../docs/director-journal.md) for measured results. To reproduce the campaign coverage check, use a separate test build to request a native session map transition after each map settles. Check all 27 chapter records in order, one shared run and seed and 26 incoming carries. This checks map startup and continuity only. For a retry, kill the test player twice in the same area, loading the same checkpoint each time. Relaunch the regular packaged helper with that isolated profile. Verify identical spending and random state, relief only after the second death, and exactly two recorded failures.

For geometry checks use positions from the local installation only. In a separate instrumented build sample both walking and sprinting headings. Compare eligible points after projecting the camera, then exercise staging and native opening touch, confirming a single charge and a single supply entry. Recheck a two-area approach with the live actor hull. Keep instrumentation, local geometry and captured saves out of the package. Windows and Linux remain unverified.
