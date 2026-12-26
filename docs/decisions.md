# Decisions and tradeoffs

## Project name

**Accepted.** The official name of this independent community project is **Doom 3 Enhanced Edition**. Use it in the [README](../README.md) and release notes. Reserve *DOOM 3 BFG Edition* for the retail game and *RBDOOM-3-BFG* for the upstream engine and existing repository identifiers.

On macOS, [Setup](../modules/launcher/README.md) defaults to **Doom 3 Enhanced Edition** for new installations. Keep saved names on subsequent runs so an update preserves the player’s shortcut. The installer remains **RBDOOM Setup.app**. Bundle identifiers and save paths stay unchanged.

## Accepted — Keep fork features optional

Small upstream hooks delegate to [independent modules](../AGENTS.md#module-boundaries). This simplifies upstream merges and lets contributors test the original path. A module compiled out of the executable cannot be enabled by changing a setting. Verify both builds when changing a hook.

## Accepted — Share resources, select one executable

On Apple Silicon, Setup can select the original engine or the fork. The fork runs its own executable with matching shaders and reuses compatible Mac Source Ports libraries and resources. It reads retail data from the user's installation. This keeps updates small but requires a compatible resource provider. Verify the [runtime package](../modules/engine/README.md) and installed app after rebuilding. Existing shortcuts do not pick up a new checkout automatically.

## Pilot — Direct encounters in the fork

The [Director](director-spec.md) runs in an optional engine module with a dedicated playtest profile. It inspects the installed map and leaves files untouched. It can withhold an isolated activation under pressure, which makes the choice persistent for that run. Keep ordinary campaigns separate. Prototype 6 starts a fresh base campaign after the three-chapter pilot. Carry learned outcomes through the native player information dictionary. Rebuild chapter-specific allowances and plans on entry. Keep the menu decision open until the campaign trial is evaluated.

Prototype 8 keeps v7's economy fixed to isolate changes in delivery. A stale route permits one bounded search from the current position. A rejected door can be reconsidered as the player moves while a funded group is still in progress. Neither operation extends the wave, relaxes visibility checks or grants extra weight. Treat mixed attack ranges as an encounter design choice. Keep interactions between enemies out of the player skill model.

Prototype 7 keeps one ordinary chapter budget with a separate, capped window for Berserk. Stronger roles compete for weight and cannot preempt an authored introduction. A temporary power-up consumes neither ordinary encounter credit nor future ammunition credit. In a vacuum the ability to get back to air takes priority. Preserve one return opportunity inside the same ordinary limit.

Continue a prior run only through an explicit import of a copy. The pilot verifies the source metadata and the engine verifies the loaded world before changing its version in memory. An independent fresh run can then be compared without overwriting the continuation.

Keep one authority for delivery. Scout on a faster independent cadence within the simulation thread because live navigation and collision queries depend on mutable engine state. Revalidate a short-lived hint when spending the allowance. Keep the physical actor count separate from its current ability to threaten the player. Removing a remote actor would erase the possibility of an unexpected return.

Use an isolated local retry record for recent deaths. Restoring world state alone would erase every failure since that checkpoint. Carry no resources, successful choices or combat statistics through this record. The ordinary save remains sufficient to resume the campaign.

Treat the pickup response as one way to stage an ordinary encounter within the existing allowance. Check readiness before the refill and protect pickups while the player has supply credit. This keeps the cost of extra fights separate from the opportunity to stage one. Cancel the attempt when authored combat intervenes.

Use open render portals as a bounded search for screened arrival points. Validate travel independently with the actor navigation mesh. Keeping the old radial search as a fallback lets the same policy work in large single areas and complex rooms. The new search uses the same random draw and budget as the original plan.

Read a filtered preference overlay at launch. Keep the pilot profile and avoid copying unlocks, save slots and unrelated HD configuration scripts. Translate the older HUD and walking bindings to the equivalent fork controls.

For v5 retries, keep the imported checkpoint byte-identical to its source. Associate the import with the reserved slot for the pilot session. This preserves the existing save layout, avoids taking the player's quicksave slot and lets the game reload the start after death. Never fabricate missing chapter history in a later save.

Prototype 5 keeps the reduced Veteran pickup baseline. Extra encounters earn bounded ammunition credit at delivery. Spending it requires finding an existing map box with room in the player's reserves. Misses and weapon choice do not increase the amount. This keeps exploration and efficient play valuable. The [journal](director-journal.md) records the evidence and goals for each version. Only a verified private chain ending can be shortened. Skipping dormant activations avoids synthetic deaths and their side effects.

Prototype 3 alternates challenge and opportunities for decisive wins within one policy. Only a safe, private optional activation can be substituted, and only after the replacement exists. A temporary hold intercepts player touch on a screened automatic door and leaves native lock state intact. This permits AI or scripts to open the door and sometimes shortens the encounter. Prefer that outcome over any risk of requiring a kill to restore progress. Revisit this constraint only with progression tests across more maps.

## Recording a decision

Give the decision a status, explain the constraint, choice and cost, then link the relevant code or plan. State what evidence would justify revisiting it.
