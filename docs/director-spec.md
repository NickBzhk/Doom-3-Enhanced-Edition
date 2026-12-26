# Director specification

**Status** — Director 8 is available for the original DOOM 3 campaign through the [Setup helper and isolated playtest profiles](../modules/director/README.md). The Delta HD shortcut continues from a copy of the v7 checkpoint at Delta Labs Sector 3. The earlier comparison profiles keep their existing helpers.

## Player experience

Let a familiar campaign surprise the player while keeping the chapter's identity and giving them real breathing room. The same person may explore slowly, rush forward after a victory and run for cover minutes later. The Director reads recent play in context. It cannot measure a person's emotional state.

The pilot runs in the engine distributed with Setup. It uses local retail content, independent saves and optional diagnostics. It needs no HD pack, New Game+ profile, Steam session, online model or modified retail map. The repository contains original logic and tuning. No retail map geometry, encounter tables, sounds, saves or navigation files are part of the module.

## Prototype 8 · reliable encounters

**Campaign and retries** — Use the same runtime version check for the campaign and retry history. Only an active original-campaign Veteran world in the reserved `deltaexport` slot can migrate. Require an explicit one-shot request, a v7 world, the Delta Labs Sector 3 chapter in both the world and the loaded map, and a positive run ID. Consume the request on restore and update only the version and chapter marker for adoption. Resume native v8 saves without conversion. Do not transfer, infer or backfill retry history from a different profile.

**Mixed groups** — In a roomy indoor encounter, give a second actor with a different attack range twice the usual selection weight on the first two attempts. Keep the existing roster, introduction, cost, fallback, damage and supply checks. This preference does not apply outdoors or during Berserk. No movement or enemy interaction is classified as a player tactic.

**Placement** — Use fresh portal searches and moving door checks under the constraints below. Keep one scheduler, the same ordinary and surge limits, the same supply policy and the same ambush frequency.

## Encounter opportunities introduced in prototype 7

**Decision order** — Keep one scheduler. Check recovery and protected scenes first. A time-limited power-up or a viable excursion into vacuum can supersede an ordinary plan or cooldown. Completed deliveries retain their cost and population slots. Check every subsequent stage against current player condition, local threats, physical capacity and placement. Save the stage, target, special opportunity flags, crossings, travel estimate and spending with the world. Keep scout caches transient.

**Local context** — Probe eight directions at eye height every 750 ms. Four clear rays of 360 units signal an open space. A visible active friendly sentry within 720 units can support a larger encounter. A visible standard health pack within 384 units can increase the preference for a stronger role. Sight does not establish pickup access. Credit no health in advance. Never override distress, ammo or damage safeguards because help is nearby.

**Composition** — Keep authored introductions. Favor a familiar, different lead on the first two attempts of a group. Loosen the preference on later attempts. Permit Pinky, cacodemon, Revenant, melee commando and Mancubus alongside the existing roster. Check the actual actor hull, presence of its navigation data, estimated firepower and remaining group allowance. A Mancubus requires an arena, ample firepower and no current heavy threat. Use a flight path for a cacodemon and a screened arrival outside the player's view. Use native summon animation only for known compatible roles. A private optional activation can change to a more costly familiar role through the same checks. No simulated kills or edits to the map.

**Outdoor encounters** — Detect vacuum through the engine's air portals. Read actual oxygen and estimate retreat as accumulated travel at 160 units per second plus 1.5 seconds. Require at least nine seconds of air and six seconds above that estimate. Require 70% health, damage below 0.14 and, outside Berserk, at least 0.13 pooled supply and a 0.32 usable weapon rating. Check the air region again at placement and creation, leave 144 units around doors, and never hold a door outside. Allow one planned group per excursion and stop as soon as the player leaves or conditions fail. Try up to four stages within 10.5 seconds. After the first successful crossing, retain up to twelve units or a quarter of the ordinary chapter ceiling, whichever is lower, while indoors for a possible return. This reserve can remain unused on a one-way route.

**Berserk** — Permit one surge per activation even if the ordinary allowance is spent or a heavy enemy is engaged. Use up to eight stages, 36 separate weight units and 26 seconds, subject to remaining power time. Prefer reachable ground targets and exclude flyers and the Mancubus from this surge. No ammo credit, ordinary spending or mastery gain comes from these additions. For time-limited arrivals estimate travel from route length at 160 units per second and add four seconds for a long portal. Require four usable seconds after arrival. The estimate cannot guarantee a hit. Preserve injury, dialogue, physical cap and retry safeguards. An actor that survives the effect remains in the world.

**Diagnostics** — Log environment, sentry and pickup observations, local and distant counts, oxygen, return time, role rejections, stage target and both spending counters. Distinguish a scout hit from staging, door touch, opening, actual release and the first recorded attack. Report a hold's reason and actual duration. A targeting event records AI intent. An observed attack, damage or kill is stronger evidence of contact.

## Campaign rhythm introduced in prototype 6

A new run has its own identity and a seed. Derive each chapter's random sequence from that seed and its index in the 27 original maps. Keep the same choices when returning to a checkpoint. Reuse slow experience, fatigue, observed classes and outcomes, ammo credit, last type, last event, cue variant, pace and intent alternation only across adjacent maps in the same mode. Reset short combat history, placements, spending and timers. Give new runs independent retry histories even when testing a fixed seed. Skip expansions, multiplayer, other map names and non-base game directories.

The v6 EnPro shortcut keeps its original enprostart slot. For v7 the one-shot kit is restricted to a fresh direct EnPro start in active mode on Veteran. Grant the three stock weapons through the normal item path during initial frames before the native autosave. Clear the request on start and restore. Import a complete v6 Veteran Monorail quicksave only through a dedicated copy in the v7 continuation profile. Require the explicit import request, reserved slot, original data, matching chapter, active mode, v6 world and positive run ID. Convert the version keys in memory and preserve history, resources, seed, timers and charges. Subsequent native saves belong to v7. Keep the source and v6 helper available.

### Chapter preferences

| Context | Policy |
| --- | --- |
| Mars City and the start of Underground | Preserve authored combat. Allow silence, distant metal or movement sounds only. No electrical flicker or monster cues. Lack of a weapon before combat is normal. |
| Underground after the first local unboosted authored kill, Mars City after the incident and Administration | Increase the odds of quiet and horror. Require three recent authored kills and at least 0.50 mastery for an ordinary group, in addition to the normal damage and inventory checks. |
| Alpha Labs | Favor suspense while keeping ordinary arrivals possible. |
| Enpro through Delta Labs Sector 3 | Use the normal balance of exploration, pressure and challenge. |
| Later chapters | Give ordinary presence more weight and give quiet more weight when the player is running low. |
| Delta Labs Sector 4, CPU Boss and Hell Hole | Preserve the authored fights. Continue tracking history and saves, with no new encounters, omissions or cues. |

These weights influence a fresh decision. The player's current condition still decides eligibility. Avoid repeating the most recent event, opponent and sound variation when alternatives exist. Introduce an opponent through original gameplay before allowing it in the roster, a door ambush, a monster sound or an individual omission.

A cue has its own safety test, independent of the ammunition needed to start a fight. Require safe travel, a quiet combat state, at least 55% health, recent damage below 0.12 and the applicable post-fight rest. Skip rushing, retreat, power-ups and retry relief. Protect cinematics, cameras, the PDA, radio and PDA playback and nearby non-monster AI voice channels. Keep a 2.5-second margin after detected speech or camera sequences. This is a channel and proximity check. It cannot identify every scripted line played on a generic emitter. Respect movement and cooldowns. After a peaceful opening cue wait at least 30 seconds. Keep silence eligible even when a cue would be safe.

### Advance scouting and delivery

Run a bounded scout independently of the quarter-second decision interval, including during combat and recovery. It may query geometry every 48 gameplay milliseconds when grounded and safe on a combat chapter in active mode. Run these queries on the game thread. Each pass tests at most three steps per search and checks a 450 microsecond target between steps. A single query can take longer. The scout cannot create an actor, spend weight, fund supplies or advance the plan generator. Use the ground navigation hull for speculative searches to avoid loading an unused actor definition. Only the final placement may rely on the actual actor shape.

Keep up to six approach hints and four door hints per supported role. Expire them after 2.5 seconds and discard all hints on a map change or load. Recheck actor bounds, route, floor, portal identity, occlusion and safety before delivery. A short-lived door opportunity may use an ordinary cooldown once at least nine seconds have elapsed since delivery and recovery is complete. Never interrupt a group or hold. A rejected hint consumes no draw or charge.

Record search steps, rejection categories, elapsed and peak microseconds, age on reuse and the outcome of revalidation. Report peak observation and decision time separately. Compare measured costs with and without motion before considering a background worker. Live AAS queries can mutate routing caches.

### Lost contact and repeated attempts

* Count all living additions toward the physical ceiling of eight. Local ceilings are three normally, four in open spaces, with an escort or outside, and six during a surge. At 640 units or more, twelve seconds without sight, recent attack, hit or 64 units of actor approach release the pacing block. Measure actor displacement against the current player position so backtracking alone cannot imitate pursuit. An armed or hidden actor keeps its block. Restore the block on renewed evidence or proximity below 512 units. A remote survivor keeps its AI, physical slot and charges.
* Only active mode records a transition from living to dead. Cluster failures in the same run and map within 256 horizontal and 96 vertical units. Two recent deaths grant relief locally. Keep up to three strikes at each of twelve locations for up to 30 minutes since the last death. Use a small profile-local file outside the checkpoint. Loss of this file resets relief only.
* During relief, withhold new pressure, cues and door holds. Preserve a saved plan until its original deadline and let overdue stages expire. Never remove a delivered opponent, award resources or alter the checkpoint's inventory. Voluntary reloads add no strike. After revisiting a failure site, spend twelve safe seconds outside its wider 384 by 144 unit boundary without combat to remove one strike. A reload resets progress toward this recovery.

## Prototype 5 · decision-funded ammunition (option C)

Read the [version journal](director-journal.md) before changing a pilot. The historical v5 comparison started from the same original Communications checkpoint and v3 summary as v4, in a separate v5 profile. A fresh comparison must include the approach to the heavy fight. Loading an already depleted checkpoint cannot reconstruct earlier pickups.

### Supply

* Keep campaign pickup quantities and reserve limits as the baseline. Only a committed extra encounter in active mode creates a finite allowance. Use a fixed expected cost by enemy class, independent of actual hits, misses, kills, health, ammo left or weapon choice. The player keeps any savings from melee or environmental kills. Charge a hidden door actor only on release. No supply from failed plans, cancelled traps, cosmetic cues or observation.
* Spend this allowance on subsequent original ammunition boxes, at their authored locations. Limit the supplement by type, credit remaining and real inventory headroom. Leave weapons, drops, custom quantities, armor, health and world geometry alone. Do not award ammo at death or inject it directly into the inventory during a fight. Debit only the extra rounds actually received, once. Bound accumulated credit and carry its balance across adjacent pilot maps. Reloading a checkpoint restores both the credit and pickup state.
* Separate durability, available firepower and sustained reserves. Scarcity raises pressure in quiet areas too. A saw helps only against supported opponents with demonstrated clean saw kills. It cannot excuse an empty arsenal against a mancubus or authorize an extra wave. In a resource crisis stop new pressure, cancel pending escalation and release temporary holds. Keep survival dependent on the player's actions.
* Reclaim threat weight from proven omissions under the existing withholding ceiling. Avoid paying twice for a substitution. Try shortening only an isolated terminal section of a verified monster sequence. Never fake a kill or route through an unverified objective, script, counter or door. Preserve original behavior whenever validation fails.
* For ordinary arrivals check imminent exposure as well as current visibility. Prefer actual cover and use a local sound for a rear maggot. Retain native visible summons where supported.

### Initial tuning and safeguards

Use two separate limits. Encounter weight limits the net change to the chapter. Supply credit estimates how much extra ranged damage those changes may cost. Neither figure predicts the player's actual damage or a guaranteed outcome.

| Delivered opponent | Supply credit |
| --- | ---: |
| Zombie or maggot | 80 |
| Imp or wraith | 120 |
| Cacodemon | 170 |
| Pinky | 200 |
| Melee commando | 170 |
| Revenant | 272 |
| Mancubus | 1,000 |

Cap unused credit at 1,200. When an optional encounter is withheld, offset future costs in that chapter by 35 per withheld weight unit, up to 1,200. Apply that offset before funding a replacement. Leave any already earned credit intact. Discard the unused offset at the chapter boundary. The hard net encounter ceiling and the separate 10% withholding ceiling still apply.

An eligible named map box grants its normal contents first. The supplement is the smallest of the per-box limit, available capacity and remaining credit divided by the unit cost, rounded down. Preserve the remainder. Standard inv_item metadata is allowed. Custom inventory grants, weapon pickups and drops are excluded. A missed box supplies nothing. The same rule applies at high and low reserves, so discarding ammunition does not create credit.

| Ammunition | Credit per round | Maximum extra per small / large box |
| --- | ---: | ---: |
| Pistol | 10 | 6 / 12 |
| Shells | 80 | 4 / 6 |
| Machine gun | 8 | 12 / 20 |
| Plasma | 15 | 12 / 20 |
| Chaingun | 18 | 15 / — |
| Grenades | 120 | 2 / — |
| Rockets | 150 | 2 / 3 |

Use the same round costs to estimate current ranged damage, plus 300 per BFG round. Count each shared reserve once and loaded clips separately. Compare against 125% of the remaining health of nearby active attackers that require ranged fire. Give the saw credit only for the specific zombie, maggot or wraith class with demonstrated success. Keep the reserve constraint even when every current attacker is suitable for melee.

* Stop ordinary escalation below 0.10 pooled supply or 0.25 best usable weapon rating. Enter recovery below 0.045 pooled supply, below 0.15 usable rating or when estimated damage falls short of the current ranged requirement. The separate Berserk window requires at least four seconds of remaining power.
* Raise resource stress as pooled supply falls below 0.12, usable rating falls below 0.33 or available damage falls below the encounter requirement. Use the largest of the three deficits. Maximum contributions are 0.68, 0.80 and 1.0 respectively. Reduce the first two by 35% only against an entirely proven melee group without a heavy threat. Multiply readiness by one minus stress and give vulnerability at least that stress.
* Recognize a private chain of dormant cherubs with one target per relay, one death link per preceding actor and no outgoing link from the final actor. Permit a verified remover that only cleans up those links. Exclude scripts and other incoming references. At a player-caused death, check the live graph again. With thin reserves or a weak usable weapon, withhold up to the last three activations together within the 10% cap. Keep the initial encounter and cleanup intact. Never simulate a death, award kills or fast-forward the next objective.
* For ordinary actors in the player's path, verify static obstruction from the current eye and up to three predicted positions. Limit prediction to 0.8 seconds and 256 game units, stopping at obstructions. Allow safe side and rear routes during a sprint. A rear maggot attempts a positional idle sound with a footstep fallback. A visible native summon requires at least 340 units of separation.

### Contextual pickup response

An active combat chapter may deliver one ordinary presence in response to a successful large ammo pickup. Require a named map box marked for supply, within 128 units, without a binding, activation targets or script reference. A dropped item cannot participate. Any outstanding supply credit before pickup protects the box, including the one that spends the final credit.

* Use the latest observation from before the refill, at most 300 ms old. Require at least 75% health, 0.18 pooled supply and 0.40 usable rating, with recent damage below 0.10. Apply ordinary presence, recovery, opening, budget and cooldown checks. Require an idle schedule, a free slot, no blocking Director actor, no engagement and no boost.
* Recheck on each sample. Wait 1.25 seconds for authored action. Abandon the response if the player leaves a 480-unit radius, the state becomes unsuitable or the sample arrives after 1.75 seconds. A protected pickup during the wait also cancels it. Save the timestamp, origin and chapter limit with the world. Absent keys in older v5 saves mean no pending or delivered response.
* Make one placement attempt with a familiar actor capable of a long summon. Skip on rejection. Commit ordinary weight, funding, random state and cooldown only on successful delivery. Keep the same chapter ceiling and no extra wave or door hold.

### Acceptance

1. Equal delivered encounters earn equal credit across efficient and wasteful play. No delivery means no credit. Verify bounded and partial grants, no double spend, full reserves and a save between earning and collecting.
2. Recheck the old checkpoint readings and the no-ammo heavy encounter. A healthy player with only a saw must enter recovery against heavy opposition. Maintain ordinary encounter opportunities on the earlier healthy trace.
3. Check private sequence endings, mixed or referenced triggers, observer and classic behavior, chapter carry and save isolation. No retail assets or coordinates in the repository.
4. Validate the packaged engine with real pickups and compare to an unmodified control. A successful timing simulation does not establish that the player will find every box or complete the map.
5. Check the pre-refill gate, a compensated box, an interrupted wait, unavailable roster and blocked placement. Reload a pending response and verify a single delivery charge per timeline. Verify the chapter limit after a successful encounter.

## Campaign continuity from prototype 4

The third playtest confirmed that a mixed fight can feel natural and memorable. Repeated opponents, early spending and the loss of context between chapters limited the effect. Keep the successful alternation described below and test its pacing over consecutive chapters.

* Only the historical v4 and v5 comparisons seed the first continuation from the completed v3 run. Copy the Veteran checkpoint and reconstruct familiarity, weapon outcomes, the last mastery sample and average load in the final minute from the local timeline. This estimate cannot recover unrecorded combat causes.
* Track a slower skill estimate alongside the chapter estimate. Each unboosted victory against an authored enemy moves it 6% toward the observed outcome. Heavy recent damage scores zero, a clean win scores one and other wins score 0.45. Quiet time leaves skill unchanged.
* Carry this estimate, win counts, encountered classes, weapon outcomes, previous selection, combat intent alternation, movement baseline and barrel kills through adjacent chapters of the same mode. Reset active plans, actors, short combat history, local timers, map analysis and spending. A clean start in another mode receives no prior experience.
* Smooth load plus 45% of recent damage over about a minute. Blend 65% of this result with 35% of the previous chapter's fatigue estimate. Allow 15–60 seconds free of ordinary Director pressure at entry, with longer recovery after sustained strain. Authored events continue normally.
* Select from supported classes already encountered in play. Learn them from combat history, kills and visible engaged enemies. Prefer a different class after a delivery. Allow multiple zombie variants and ground demons. A healthy, equipped player may face larger opponents in a challenge if there is room for a follow-up. Validate wide navigation for Pinky and an unobstructed flight route for a cacodemon. A failed large placement can fall back to a smaller opponent.
* For player-attributed barrel explosions, log the barrel entity and victims. Use the same timestamp and barrel ID to associate multiple kills. Avoid attributing the blast to the weapon currently held.

## Encounter policy from prototype 3

The first pilot left too little time to act on a fast run. The second made occasional encounters noticeable, yet the player still found the chapter easy. Its pressure estimate rose during clean victories and its reinforcement gate exceeded the observed ammunition readings throughout the run. The player identified a temporary power-up during one particularly fast sequence. The v2 log did not record its start or end.

**Option B** alternates a tactical challenge with an opportunity to enjoy a decisive advantage. Both belong to a single policy. Alternate only after an actual first delivery. A power-up can favor the latter experience immediately. A missed placement creates no obligation to compensate later. Protect quiet exploration and let a change in the player's condition end an escalation.

| Intent | Opportunity | Behavior |
| --- | --- | --- |
| Exploration | No strong reason to intervene | Leave the area quiet. Time passing alone cannot trigger repeated encounters. |
| Horror | Slower movement with room to pay attention | Consider a local positional sound or a temporary light change. Apply the separate presentation checks above. |
| Pressure | Safe traversal or a revisit after recovery | Consider a single local arrival or wanderer. |
| Challenge | Recent fast wins against original enemies with little damage | Test a harder combination, including a short local door hold when safe. |
| Power fantasy | A successful challenge followed by another qualifying opportunity, or active Berserk | Favor immediate, reachable opposition while momentum lasts. Leave the door alone. |
| Recovery | Retreat, injury or a lack of effective weapons | Cancel outstanding pressure. Allow relief on isolated optional triggers. The campaign can still initiate combat. |

### Observations and capabilities

Sample about four times per gameplay second. Compare a three-second moving speed estimate with a minute-long baseline and recent sprint use. Check recent health loss, backing away, active attackers, current armor, travel since the last decision and revisits. Pause delivery while airborne. Reject unsafe spaces, vacuum, ladder use, cameras, cinematics, the PDA and teleports. Re-evaluate on every attempt.

Track combat intensity, vulnerability, readiness and mastery separately. Pressure includes vulnerability plus a small contribution from intensity. Sprinting alone cannot establish mastery. Learn from ordinary player kills over the chapter with a smoothing factor of 0.22. Close wins within eight seconds raise the estimate fastest when recent damage is low. Kills during Berserk and kills of added enemies update combat time without training the next escalation. A fast clearance of an added enemy can qualify only the current group for an extra stage.

For the pooled ammunition measure, normalize each owned ammunition type once, including loaded magazines. For mean fraction x use 2x / (1 + x). Separately estimate usable shots for each owned ranged weapon and scale the best rating by 0.65 + 0.35 times the pooled measure. These are tuning estimates. A depleted weapon cannot prevent use of another functional weapon.

Record actual health removed, hit count, finishing weapon, first-hit-to-kill time and net health and armor loss per enemy. Match projectiles by their own declaration and melee attacks by the current weapon and damage definition. Report an unknown finisher when attribution fails. Separate enhanced blows from normal melee. Require at least two clean saw victories and a clean majority for the specific eligible class before granting defensive melee credit. A clean win requires the finisher to account for at least three quarters of the larger of starting health and recorded damage, a duration of at most six seconds and at most twelve points of net loss. Keep per-class weapon results across the pilot chapters.

### Limits and timing

* Sum coarse class weights of monsters present after difficulty filtering, including dormant actors. Cap ordinary net additions at 22% of that weight rounded down, a 10% relative increase over v6. Keep withholding at 10%. Preserve the authored denominator. Extra commandos cost four, Revenants six and Mancubi nine. The other class weights are unchanged. Only a verified omission releases weight.
* Release up to 20 ordinary units initially and one per pair of unboosted original kills under the cap. Reserve the minimum cost of the following stages when choosing a role. Charge successful creations only.
* Give ordinary arrivals ten seconds of recovery after combat, reduced to three or five after clean wins, raised to sixteen or thirty after harm or depletion. Ordinary single arrivals use a 38-second cooldown. Use the opportunity and local population rules above for exceptions.
* Consider an ordinary group after two recent original kills or one with demonstrated mastery and forward progress or suitable space. An active escort can support the single-win case. Require enough weight for a pair, no local additions, at least 70% health and little recent damage. Admit up to three stages in ordinary rooms or four with space or support. Limit engaged enemies to three in ordinary rooms, five in larger fights and six during Berserk, rising to eight after a fast group kill with little damage.
* Hold one plan. Wait at most 1.25 seconds for transient movement. Recheck each stage. A third ordinary stage in a confined room requires a fast group kill or a valid hold. End ordinary delivery within fourteen seconds of the first arrival. Leave 55–62 seconds after a group, subject to the opportunity rules above.
* Try up to four placements for an ordinary arrival and six per group stage. Failures consume no weight. Only a failed ordinary opportunity may fall back to a cue when the current tempo still permits it.

### Space and agency

Analyze the installed map in memory without a list of authored coordinates. Resolve collision bounds, floor, hazards, movers, occupancy, triggers, sight and a short walking route on the compatible AAS. Favor the upcoming path at speed. Ordinary arrivals require concealment. A visible arrival requires the native long summon at a distance. During Berserk, try immediate concealed arrivals first. After two failed attempts the long summon is eligible only with at least eight seconds of the power-up remaining. Check the position again before creation. Native activation and AI handle pursuit. A wanderer can receive a private waypoint. A light change affects only the submitted render copy. Positional cues never call the AI alert system.

At the first placement attempt of each ordinary indoor ground stage, including wave members, look one or two open render areas ahead. Skip pickup responses, active holds, reserved ambushes, exterior crossings and power windows. Singles still require no local Director opponent. Revalidate up to three cached points. A two-area hint can still be valid after the player enters the intermediate area.

If no hint survives, search again from the current eye and horizontal movement heading. Examine up to 24 first portals, rank up to four entrances, then inspect up to 12 onward portals per entrance. Test up to 24 positions on eight ranked openings. Share a 1.5 ms soft target between the cache and fresh searches. Individual engine queries and logging can overrun it. Favor enough lead for the projected movement and a short walk. Ignore blocked, invalid, looping and nearly horizontal portals. Require static cover from the current and projected viewpoints, a suitable floor, actor clearance and a verified walking route. A successful approach always uses a concealed arrival. A render area may cover only part of a room.

Fall back to the ordinary radial search when the forward search finds no candidate. Repeat placement checks at creation. A slower approach can use a private waypoint. Fast interceptions retain native activation. Both paths share the existing plan, actor allowance, charge and recovery. Log the selected depth and successful delivery separately. No route or new map data needs to survive a restore.

For individual omissions and substitutions, require a one-shot trigger with one private hidden teleport target. The separate sequence rule above allows only omissions. Exclude behavior keys outside the allowlist, shared references, outgoing monster targets and detected script references. Recheck the live relationship at activation. Under strain, skip the activation while preserving one-shot cleanup. When mastery is established, the player is healthy and supplied and the room is quiet, allow a higher-cost substitution only after successful creation. Charge the new actor and record the omitted weight once. A failed substitution leaves the original activation intact. Preserve original entities and story logic. Static inspection cannot prove arbitrary script behavior.

Stage at most two ambushes per chapter at screened automatic doors, at least 90 seconds apart and never twice at the same portal. Prioritize doors ahead without a random eligibility draw. Stage only when grounded, supplied and out of combat. Test the route on both sides, actual occlusion and clearance from the moving door. Keep the actor hidden and insensitive to sound or activation until the player's opening touch. Revalidate and wait for actual opening. An imp may use a native opening shot if the muzzle and flight path are clear. Defer to normal combat on obstruction or with the other roles. Recheck every game frame. Cancel on invalidation or after 8.5 seconds without a touch. Staging costs weight, release funds supply.

An indoor challenge may intercept the local player's automatic door touch while at least two local members of the current wave are alive and another stage is budgeted and pending. Require at least 75% health, recent damage below 0.12, a safe supplied player and more than 500 ms left on the plan. Try up to three times per group within three seconds of the latest delivery. Recheck only after 750 ms and 64 units of displacement. Never delay a stage or extend the wave for a hold.

Require a screened door and a verified alternate opening or reachable refuge within connected indoor space. Test a short or lateral escape when the longer lanes fail. Require a stable floor, standing clearance, a walking route, at least 72 units of travel and 112 horizontal units from the held door for a new refuge. Remember a replacement refuge during revalidation. Keep native locks, scripted activation and AI. Release on reaching the refuge, loss of safety, clearing the group with no further stages pending, restore or the 14-second watchdog. Report the failed screening step separately from an actual interception. A skipped hold leaves the fight intact.

## State, privacy and compatibility

* Sample the mode on fresh map population. The saved world owns the policy state, budget, pending action, random sequence, recent observations and visited areas. Entity-specific flags belong to the corresponding actors and triggers. Restore them with the normal save dictionaries. Keep the binary layout unchanged.
* Ordinary saves remain classic. A fresh v8 run starts with its own native Veteran autosave. Require matching directorMode, directorVersion, directorMap, expansion, language and difficulty on resume. Use the newest complete matching slot. A foreign or incomplete autosave blocks automatic startup. Keep earlier versions in their own profiles with their original helpers. The special directorstart import applies only to the legacy helpers.
* Save/load must not mint new budget, duplicate a pending actor or reroll a committed plan. A fixed seed reproduces policy choices given the same observations. Physics, timing and native AI can still diverge. Cosmetic light pulses and temporary door holds expire on load. Keep the plan stage, alternation, combat statistics and remaining allowance.
* Diagnostics stay local. Record stress, firepower, current ranged need, heavy threats, resource crises, credit earned per delivery, the reserve after the base pickup, the actual bonus, unspent credit and any sequence reduction. Record gameplay time, area, pressure, readiness, movement, resource estimates, decisions, reasons for skips and cancellations, outcomes and restore markers. Record intent, load, vulnerability, mastery, power-up time, combat contributions and the result of each group stage. Link arrival, targeting, exposure, damage contributions and death by actor number within a timeline segment. Read the boost remaining at each kill. Record targeting and first estimated visibility separately. An unobstructed sightline inside the camera frustum is evidence of exposure only. It cannot prove the player noticed an actor. No on-screen debug HUD, raw input history, personal identifiers or remote reporting.

### Pilot preferences

On Apple Silicon the v5 through v8 shortcuts read personal settings from the local HD configuration on each launch, falling back to the matching Setup fork profile. Apply recognized display settings at startup and a filtered overlay after restoring the pilot. Preserve the pilot's difficulty, diagnostics, game files and saves. Keep a one-time backup of existing pilot preferences before the first import. The source profile remains read-only.

## Validation and feedback

1. Compare the same map in classic, observation and active modes. Check that only active mode changes gameplay and that other maps remain unaffected.
2. Exercise quiet exploration, return travel, sprinting after a win, retreat after damage and a long idle period. Compare similar elapsed times under different conditions. Check both recovery and threat limits.
3. Save during a plan and after an encounter. Reload, compare state and verify objectives, exits, original triggers and checkpoints remain usable.
4. Run the offline timing check on a local, uninterrupted trace. Compare ordinary supplies, near exhaustion, repeated placement failures and total rejection. Probe real collision and navigation separately. Keep private traces outside version control.
5. Check enhanced and unenhanced melee separately. Compare the same pacing with different health, elapsed boost time and supplies. A denied placement must spend nothing. Recheck live actor limits after each group stage.
6. Exercise a door with and without a viable retreat. Verify release after timeout, injury, leaving the area, clearing the wave and loading a checkpoint. Confirm the next normal touch works and an unrelated door still opens.
7. Validate fresh startup, native autosave metadata and byte preservation on resume. Compare a voluntary reload, one death, repeated deaths, an engine restart, clearing the area and an independent new run. Exercise adjacent transitions and compare incoming history, fresh allowance and opening delay. Confirm that changing modes or skipping chapters breaks the chain.
8. At a screened door verify a hidden actor without a target before approach and a visible, targeting actor after opening. Check timeout, obstruction and an unrelated touch separately.
9. Ask the player when they felt rushed, safe, tense, bored or unfairly challenged. Correlate the approximate location and sequence with the private trace. Tune one policy before adding another mode.

## Campaign menu

**Campaign → New Game → Select Campaign Mode → Difficulty** starts the original campaign from Mars City. Show Classic and Director with their descriptions in the native menu. Both choices open the ordinary difficulty screen with the existing Nightmare unlock. The Campaign menu has an Expansions entry for the two add-ons. An engine without Director support or running a gameplay mod keeps the original New Game flow.

Track the explicit mode on the world and carry it to the next chapter independently of difficulty. Loading a save restores its own mode. A menu-started Director run uses `director_autosave` and `director_quick`. Classic keeps its existing slots. Mark active saves in the Save and Load screens. Continue chooses the latest save. During an active run F9 selects its quicksave, while selecting a save by name in the menu loads that exact slot. Warn before replacing an existing autosave of the selected campaign mode. The isolated pilot shortcuts keep their existing profiles and slots.

### Follow-up playtests

Candidate extensions include longer route planning, coordinating patrols with ambushes and more pickup interactions. Full balancing on Recruit, Marine and Nightmare remains open.
