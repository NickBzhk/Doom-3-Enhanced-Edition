# Engine findings

## Loading

Identify the slow phase first. These historical M1 measurements used Mars City with D3HDP Lite, 960×540 windowed and Steam disabled. Each row describes a different experiment. Do not add the timings or treat them as launch-to-play times.

| Scenario | What mattered | Recorded comparison and reproduction |
| --- | --- | --- |
| Empty image cache | The scalar DXT encoder reported progress every 16 pixels. Batching clock checks preserved all 1,687 generated files byte for byte. | [Initial map timer, 125.569 → 27.375 s](../modules/texture-progress/README.md). The earlier preload stage fell from 26.3 to 5.4 s. |
| New process, existing disk cache | A missing file could trigger metadata checks on every sibling. Matching names first reduces that work on POSIX. | [Map timer, 38.442 → 11.034 s](../modules/fast-lookup/README.md). Keep the disk cache identical. |
| Restore a save on the same map | The engine can restore the world while retaining recently referenced images in memory. A different map follows normal purging. | [Reload, 35.972 → 2.359–2.999 s](../modules/fast-reload/README.md). Disable reuse when editing assets in place. |

The first two comparisons had one run per configuration. Repeat before generalizing. Compare image counts, warnings and a copied save alongside timings. Next check for reloads: measure peak memory and retained image counts across repeated restores and a map transition.

Code entry points include [loading progress](../neo/framework/Common_load.cpp) and [file lookup](../neo/framework/FileSystem.cpp). Build defaults and packaged flags differ. Check the [runtime recipe](../modules/engine/README.md).

## Steam achievements

The generic unlock path also receives debug commands. The fork hooks gameplay completion in [Achievements.cpp](../neo/d3xp/Achievements.cpp). The launcher handles Steam delivery. A visible overlay alone does not prove an event reached Steam. Check the [eligibility rules and verification steps](../modules/achievements/README.md) before diagnosing a missed award. Keep automated tests offline.

## Controls and HUD

A fresh profile may execute default.cfg twice. Expansion initialization can undo startup bindings, and loading a saved profile restores even its empty key slots. Apply new defaults after the retail script, then check an old profile separately. See [binding migration](../modules/immersive-hud/bindings.h).

The Game Options movie has eight visible rows. Use the scrolling system options list and select by data source field so inserting a control does not redirect a neighboring setting. On macOS with a Russian layout the English SWF displayed asterisks for letters. The fork falls back to physical key names. Verify the [menu and bindings](../modules/immersive-hud/README.md) after restarting the game.

## Crouch speed can stall below the configured cap

In the Apple Silicon test room, a crouch cap of 60 produced about 10 units/s. The minimum ground friction (100 × 6) cancelled the full acceleration (60 × 10). Limiting the friction floor to the active speed cap for Quiet Crouch restored approximately 60 units/s. With s_showStartSound enabled, consecutive steps were 800 ms apart at steady speed. Test with sustained input on level ground. A cvar readout alone cannot verify actual movement.

## Adding a finding

Use the symptom as a heading. State the observed behavior, evidence type, conditions, relevant code, reproduction steps and remaining uncertainty. Label hypotheses explicitly. Link to the owning module for detailed results.

## Weapon focus and retained bodies

- [Weapon focus](../modules/weapon-focus/README.md) uses the scene inverse projection and 0.0254 m per world unit. Compare the same wall patch before and during reload. In the Apple Silicon test room at 1280×720 with filmic post disabled, detail stayed similar at 1.6 m, decreased slightly at 5.7 m and decreased clearly at 14.6 m. These are distances along the view axis. Off-axis pixels use radial distance.
- [Body retention](../modules/keep-bodies/README.md) sets burnaway before the death script reads it. Only marked dead actors trigger the closing-door exception. A test door burned a retained zombie and reached its closed state. Elevator doors still need a separate gameplay check.
- Fixed camera distances produced inconsistent stock blur across weapons. The pistol grip sits farther from the camera than the shotgun stock. Estimate visible length along rays from the screen edge toward the crosshair using the weapon mask. This assumes a contiguous silhouette reaching the edge. Verified stationary pistol and shotgun frames at 1280×720. Check grazing angles and other poses in motion.

## Difficulty-based supplies

- Adjust the temporary attributes in `idPlayer::GiveItem`. Ammo uses the feedback phase and armor uses the state update phase. Editing the entity itself risks applying the rule twice.
- Unused indices in `give ammo` can return null from `GetAmmoNameForNum`. Skip these before comparing reserve names. A Nightmare test save retained 220 bullets and 220 shells after reload and further pickups.
- The pistol script sets `next_attack` before playing the fire animation and compares it against real client time. Apply playback speed before reading the animation end time. The Apple Silicon test room measured 266–267 ms between shots, 389 ms to raise and 1547 ms to reload.

## Security camera feeds

In CPU Complex, finish or skip the intro, then use `noclip` and `setviewpos 914 -576 33 180`. Select Lab A Meeting Room and SecMon Entrance on the left panel. Compare two active feeds. A scripted offline screen or a changing label alone cannot establish whether rendering works.

On upstream ea29c006 the labels changed while both feeds stayed black with TAA. Subviews skip temporal AA, so they must tone map their own HDR input. The capture must blit the cropped, vertically flipped LDR region into the actual monitor stage texture. Recreate its framebuffer when the image is resized or purged.

Verified the isolated renderer patch with TAA on and off on Apple Silicon using MoltenVK and retail game data. The test set both `gui_parm1` and `cameraTarget` on `guicam` to match the selector. Other graphics backends still need verification.
The packaged fork also passed the Lab A → SecMon → Lab A switch with TAA enabled.

## Renderer binding cache

An intermittent NVRHI slot-zero layout mismatch occurred during a campaign load on Apple Silicon, including with the Director inactive. BindingCache hashed the resource description and layout together. Its bucket scan compared only the resource description. Equal descriptions can refer to different layouts, so both retrieval paths must also compare the actual layout identity. A local stress build sent all keys to one bucket and observed an equal description with a different layout. It rejected the incompatible entry and completed loading with validation enabled. The distributed helper retains the normal hash.

## Director pilot

The v7 retry recorder checked a literal version 6 even though ordinary scheduling was active. Portable retry tests passed while the engine ignored every death. Starting in v8 the recorder shares the running campaign check and requires active mode. Exercise real deaths, restores and a process restart in an isolated profile on each version change. A healthy campaign log alone cannot verify retry recording.

A v7 direct EnPro start can grant the stock items during the initial simulation frames before the automatic checkpoint. The restored player can have rounds split between the clip and the reserve. Check both. For Monorail, record the reserved slot on load completion and inspect version, chapter, campaign data and run identity when the restored world becomes available. Retain the original save format and write only new pilot slots.

The engine appends commands executed via `vstr` to the queue. During automated startup this can put the initial tempo selection after `quit`. Set the initial value and adjacent preset commands directly. Query settings after the final map load to catch overrides by native profiles.

A v6 fresh launch with the regular map command produced a native Director autosave before the opening scene finished. Restoring that autosave after a warm-up recovered the original run ID and random state. Set the retry life baseline from the restored player after RestoreObjects, then observe life each frame before the slower scheduling interval. A voluntary restore never constitutes a death.

The apparent planning delay in v5 included policy waits. Gameplay timestamps alone cannot measure CPU cost. AAS routing can populate caches even through a read-like query. Keep scene queries on the game thread and measure them separately from the quarter-second decision sample. In v6 a scan may succeed repeatedly at the same spot. Confirm the final actor and, for a hidden ambush, the opening touch separately. The staged actor consumes weight at creation and receives supply funding only on release.

A speculative FindEntityDefDict call for an unused monster can trigger synchronous media loading. On the same chapter, the initial approach search took 14,182 microseconds in a repeat trial with that lookup and 2 microseconds using only the navigation hull. Both rejected the player's navigation area. This is a single cold query comparison. Keep final actor bounds checks at delivery and measure activation costs separately.

Restoring a checkpoint during a pending response can assign a different entity number to the subsequent arrival. In the isolated v5 check the game time, type, cost and credit matched across both branches. Compare those fields across restores. Only join on actor number within a single timeline segment.

A fresh developer map start runs the map's own inventory relay. It differs from importing a prior chapter save. Map names returned by the game have their extensions stripped. The pilot matches the normalized path and stamps its mode into both world state and save metadata. Ordinary saves keep their existing fields.

On Apple Silicon a startup load command issued from the shell did not reliably enter the saved game. Starting the campaign with automatic saves suppressed, then restoring automatic saves and loading the selected slot, preserved the existing checkpoint byte for byte. This loads the chapter twice. Distinguish the warm-up start marker from the subsequent restore marker when reading diagnostics. Keep long automated console sequences in a local cfg file because the startup parser has 32 command slots.

In the first pilot, a ten-second delay before planning excluded most breaks on a fast run. Summing ammo fractions also saturated the estimate. Prototype 2 separates intent from placement, averages distinct ammunition pools and records first camera exposure separately from AI targeting. Replay of the old timeline can test timing only. A route may fail even when the schedule admits an encounter.

In the second playtest, high combat intensity coincided with healthy, fast play. The pooled ammo estimate remained below the reinforcement threshold. V3 separates vulnerability from intensity, compares viable weapons and records power-up duration. A v2 timing replay can only bound the effect of an unlogged power-up. The player's account is needed to interpret the interval.

A neighboring render portal alone was a poor proxy for room to retreat on the pilot map. Check an actual path and swept player bounds. Where no alternate opening qualifies, a clear walkable lane away from the held door can provide retreat space. The temporary guard expires independently of AI state and releases on restore.

In this fork `va()` returns a pointer into a temporary `idStr`. Use `va_str()` and keep an owning string when a formatted dictionary key survives the expression. A controlled melee kill after a restore exposed the lifetime bug in combat accounting.

The v3 autosave on entry to Communications is a stock checkpoint. V4 and V5 need both that checkpoint and a summary of the preceding timeline. Use the isolated copy only. Normal map transitions pass selected values through GetPersistentPlayerInfo. A debug map start bypasses that handoff. Read the chapter line after the warm-up when testing continuity.

A pre-save death can reload the same stock copy through the regular game menu. Its world contains no Director state and carries no slot name. OnLoadFilesCompleted has the successfully loaded slot in parms.description.slotName. Pass that information to the optional module before world restore and consume it on that load. In v5 the permission lasts for the verified pilot session. A one-shot permission silently disabled Director on the second attempt. An active mode marker in the following chapter establishes that the new chapter is active. Check carried and experience separately for continuity.

A walk through a door may validate in only one direction. Test from the actor side toward the player both when staging and when releasing. In two instrumented tests, a hidden actor had no target before touch and acquired the player on the first sampled update after opening. Targeting does not establish which attack animation ran. Large actors also need their own supported navigation mesh.

Most retail ammunition entities in the pilot have an inv_item key in the raw map. Rejecting every inv_ key silently excludes ordinary boxes. Check the key explicitly and reject custom grants. idItem::Pickup runs feedback and state update passes. Apply a supplement only after a successful state update, before activating targets. Measure the actual inventory change before charging the account.

A death relay can have a second incoming reference from a cleanup entity. In the verified encounter, that entity only removes the remaining death relays. Check its complete target set, keep it active, and recheck the dormant actors when the relay fires. The game passes the attacker through ActivateTargets. Prefer the original path if attribution or graph shape is ambiguous.

The [pilot test guide](../modules/director/README.md) covers the packaged shortcut. Treat the policy's combat weight as a tuning limit. It is not a calibrated measure of player difficulty.
