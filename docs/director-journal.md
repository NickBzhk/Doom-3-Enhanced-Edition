# Director development journal

Use this log to explain why each pilot exists. Before changing code for a new version, append an entry with the previous playtest evidence, the problem, the hypothesis, the changes to try, the constraints to preserve and the test that could disprove the hypothesis. After testing, append results and open questions to the same entry. Keep player logs and saves local. The [specification](director-spec.md) describes current behavior.

## Director 1 · first map experiment

Retrospective. A player familiar with the original campaign wanted unpredictable encounters and genuine rest. Test whether an engine module can use retail geometry and the player's condition to vary Communications Transfer without shipping modified maps. Preserve classic play and story triggers.

**Result** — The first full run felt indistinguishable from the original. The delay before planning excluded short opportunities during fast traversal. A logged decision alone did not demonstrate that a player saw a change.

## Director 2 · fast traversal

Retrospective. Plan earlier, separate choice from placement and log both targeting and camera exposure. Try the same map on Veteran at near-speedrun pace.

**Result** — Occasional additions became noticeable. Reinforcement still failed to engage a confident player. The pooled ammunition gate stayed above observed readings, clean wins looked like stress and the log missed the context of Berserk.

## Director 3 · combat and momentum

Retrospective. Separate combat intensity from vulnerability. Alternate challenge and momentum, track weapon effectiveness and power-ups, and allow staged groups with recovery. Check that a fast player can meet reinforcements alongside the original cast.

**Result** — Mixed fights were memorable, including a double kill attributed by the player to a barrel. Six of seven additions were imps. Early spending and a short memory limited variation. The log could not identify the barrel. Door checks found no safe hold.

## Director 4 · continuity and variety

Retrospective. Carry combat history and fatigue across three chapters, widen the roster, try rare door ambushes, recognize barrel damage and double the extra threat ceiling. Check continuity, perceived pressure, plausibility of arrivals and sustainability of supplies.

**Result** — The first two chapters had 29 additions. Easy opponents still prolonged tension. Some ordinary arrivals became visible almost immediately. No door ambush or hold succeeded on that route. In Recycling Sector the player reached a mandatory heavy fight with depleted reserves. Even after all ranged ammunition ran out, the model could report 62% readiness. Prior successful runs with the fork's reduced pickups support keeping scarcity, but do not isolate every cause of this shortage.

## Director 5 · supply follows encounter cost

**Before implementation.** Eleven added enemies preceded the heavy fight. The player saved ammunition by using the chainsaw against five of them. Director 4 used the best weapon as a proxy for endurance, generalized saw success against wraiths and found no eligible optional single-target triggers. The last five additions cost no recorded ranged hits. Suppressing only the next spawn would have arrived too late.

**Hypothesis** — Pay for extra encounters through a bounded increase to authored ammunition pickups. Base the allowance on Director decisions so a player who saves shells keeps the benefit. Preserve scarcity, the original placement of supplies, meaningful misses and the risk of skipping a pickup. Avoid drops on kills or arbitrary item placement. Separate survival from the ability to hurt the current enemy. Restore space for quiet by recognizing a narrowly verified optional encounter sequence.

**Checks** — Compare equal plans with different weapon choices and misses. Exercise rejected placements, full inventory, reload, transitions, alternate modes, low ammunition against a heavy enemy and an isolated scripted sequence. Replay the depleted run to identify earlier intervention opportunities. A trace alone cannot demonstrate that a player would collect enough ammunition or clear the room. Check the packaged helper independently and leave old profiles intact.

**Verification before playtest** — The three v4 chapter traces provided 1,013 samples. Across 32 seeds per chapter, timing tests retained opportunities when placement succeeded and suppressed all deliveries in the fully depleted and total-rejection controls. The first two chapter traces never crossed the new thin-reserve threshold. In the third, 133 of 312 samples fell below it. The checkpoint reading of 0.03 pooled supply and 0.45 usable ammo now gives about 39% readiness and 51% pressure at rest. Real outcomes will change with actual pickups and combat.

The first in-engine test found that the candidate filter excluded standard boxes with inv_item metadata. After correction, two delivered opponents in a controlled packaged run earned 200 units. A subsequent machine gun box granted 12 extra rounds and left 104 units. The same balance survived both chapter transitions. Restoring before and after the box confirmed a single debit. In an isolated instrumented run four actual deaths in a verified seven-actor encounter left the final three dormant under scarcity. No credit for fictional kills was recorded.

**Open question** — Can a player who conserves ammunition still enjoy added pressure and reach the mandatory fight with useful options? Compare normal play from the same starting inventory. Ask about the need to scavenge, stretches without recovery, unearned surplus, visible arrivals and the usefulness of sound cues. The prior trace cannot measure the new pickup route or establish that the chapter is now beatable. Add player feedback here before planning the next version.

### Director 5 · starting checkpoint reload

**Problem** — In the first Communications run the player died before a native pilot checkpoint existed. The game restored the stock import again after the one-shot import flag had cleared. The second attempt ran without Director. Monorail Skybridge started with active mode but no inherited combat history. The earlier smoke test had saved before reloading and missed this path.

**Goal and checks** — Make the reserved start behave like a repeatable checkpoint without requiring manual saving. Repeat the load before saving, compare the imported experience, opening, seed and inventory, then test a regular save, a separate stock slot and a chapter transition. Preserve existing progress and never infer events from the missing portion of the run.

**Result** — The patched Setup helper passed a controlled death before the first native save followed by a load of directorstart. Both attempts recorded the same opening inventory estimate, experience, delay and seed. A native map exit then carried the campaign history. A byte-identical stock copy in another slot stayed classic. A regular v5 save restored without reimport. A copy of the existing Monorail Skybridge autosave resumed in active mode on Veteran and the original files remained unchanged. The missing Communications history remains unknown. The smoke check now repeats the import before saving and rejects a missing or inconsistent restore.

### Director 5 · contextual pickup response

**Problem** — The pilot already adjusts individual boxes to account for the cost of additional fights. Collecting supplies otherwise has no bearing on the staging of an encounter. Turning every refill into combat would penalize exploration and undermine the scarcity test.

**Goal and checks** — Try a single contextual reaction within the ordinary chapter allowance. Protect recovery and compensated pickups, give authored action priority and require a believable arrival. Exercise eligibility, interruption, placement failure, reload and the chapter limit. Resume a copy of the current Veteran checkpoint without changing the live pilot.

**Result** — The Apple Silicon pilot resumed a copy of the existing v5 Veteran autosave. A controlled engine run used real map items, a shortened opening and a known actor. A compensated pickup spent its last 80 credit on ten rounds without arming a response. Separate tests rejected an empty roster and obstructed placement, and cancelled on renewed combat. On a valid route a checkpoint taken 700 ms into the wait restored in the uninstrumented engine. Both timelines delivered one long summon at the same simulation time, charged three weight and earned 120 credit once. Replaying the previous Skybridge trace gave unchanged ordinary scheduling. It lacks the pickup events needed to estimate live frequency.

**Next check** — Compare candidate, cancellation and delivery counts on the next uninterrupted playtest. Ask whether exploring still felt worthwhile. Keep the chapter limit and Veteran quantities fixed during this test.

### Director 5 · forward placement and pilot preferences

**Problem** — Radial placement can miss an approach around the next corner, especially at sprint speed. The pilot also needs to pick up personal controls and presentation settings without importing a campaign.

**Goal and checks** — Prefer screened approaches through open areas within the ordinary encounter rules. Check actual walkability, cover, closed passages, fallback and prior saves. Compare the fork and HD configuration sources. Verify that the pilot uses the intended settings across launches, retains diagnostics and leaves source profiles and campaign slots intact.

**Result** — On a copy of the Skybridge map, a controlled scan of 720 position and heading pairs found 7 one-area candidates and 22 two-area candidates. The other 691 retained the ordinary fallback. These deliberately sampled points are not a player trace. A forced plan immediately after moving the test player was correctly cancelled as unsafe. After settling, one ordinary arrival used the deeper approach with a single charge and supply entry. The Setup helper loaded a copy of the existing Veteran slot with the translated HD bindings, field of view, sensitivity, flashlight and starting tempo. The first smoke check caught a queued tempo command. Direct initialization fixed it.

**Next check** — Compare contact and exposure times for forward placements and radial fallbacks on an uninterrupted run. Ask whether the approaches feel natural at both walking and sprinting pace. The geometry check cannot establish how often a player notices an arrival.

**Interim Skybridge feedback** — The player enjoyed the opening wave and noticed both added Pinkies without recognizing Director's involvement. Ammo quantities drew no attention. Difficulty felt acceptable so far, with judgment reserved until more play. The player attributed neither death to Director and reported that a Revenant rocket detonated nearby barrels on the first attempt. The damage log alone cannot identify that cause. The player supported holding back at low health despite strong performance.

On the retry the first arrival at 40.266 seconds set a ten-second delivery deadline. At 44.266 seconds, when the third stage first became eligible by time, four opponents were engaged. At 49.266 seconds five were engaged. The ordinary limit blocks delivery at three or more. The outstanding stage expired at 50.266 seconds. No existing actor was removed. All three forward searches across the two attempts returned depth zero. No change to tuning pending further play.

### Director 5 · completed three-map playtest

**Coverage** — The Veteran autosave reached Monorail. Communications lost Director after the earlier pre-save retry, so only the two uninterrupted successful Recycling timelines support the following totals. Exclude warm-up maps and abandoned attempts. Skybridge recorded 80 authored kills plus 16 of 16 additions, spending 50 of 57 weight. Recycling Sector recorded 66 authored kills plus 7 of 8 additions, spending 24 of 43. The second chapter inherited 80 wins, 68 clean outcomes, 0.71 experience and four unspent supply units. Its opening rest was about 20 seconds.

**Supply** — Twenty pickups delivered 129 machine gun rounds, 60 cells, six chaingun rounds and three shells. All 2,280 earned units were spent. The first recorded pooled supply after entering Underground Hazard Disposal was 0.20 compared with 0.02 on the earlier v4 attempt. All three Mancubi fell. Pooled supply reached 0.11 after combat and recovered to 0.25 by the final sample. The stronger reserve coincided with different weapon use and fewer added opponents on the final map. This comparison cannot isolate the effect of compensation.

**Open issues** — The last wanderer acquired the player 47.75 seconds after arrival. No first exposure or kill was logged for this instance. One owned actor remained alive at the exit. The live guard blocks new groups and pickup responses even when interaction is unconfirmed. Eleven later plans were cancelled. Five forward searches fell back to radial placement, ten door hold checks and two ambush checks declined, and no pickup response armed. Check threat relevance and rejection reasons before increasing budgets. Ask the player about supply pressure, perceived arrivals and pacing late in Recycling Sector.

**Player feedback** — The player noticed the long lull in Recycling Sector and had been waiting for a door ambush. No conspicuous arrivals in front of the player stood out. Running out of shells and pistol ammunition at times kept the scarcity meaningful. Clean victories sometimes left the player eager for more combat. Repeated deaths produced a different mood. Keep the current supply amounts and concealment rules for the next comparison. The player is open to a full base campaign with a quieter opening focused on immersion, horror and the unfolding disaster.

**Scheduler check** — At 08:26.516 in the successful Recycling Sector run the player had 100 HP, 113 armor, four recent quick kills and 0.88 mastery. A standalone replay of the v5 scheduler with the recorded kills, observations and pending presence plan kept the ordinary plan with one owned actor alive. Changing only the live count to zero promoted it to a group. With 32 HP the group remained ineligible. This checks a planning decision. It cannot establish a valid placement, prove that the wanderer was stuck or explain all eleven cancellations.

**Next hypotheses** — Keep a separate hard population limit. Test releasing a distant actor's pacing hold after sustained lack of contact and approach progress. Restore threat status on renewed contact. Check an approaching pursuer, a stranded actor and a return visit. Collect route and door opportunities before the final placement roll and log rejection stages. Compare those opportunities with actual deliveries at both walking and sprinting pace. Preserve recovery after injury and retries. For an opening chapter trial, let safe ambient cues work without a combat-ready inventory, protect dialogue and authored first appearances, and allow uninterrupted quiet. These are design candidates pending implementation.

### Planning ahead during recovery · design discussion after v5

**Evidence** — Across the two completed Recycling timelines the scheduler chose 27 ordinary presence or wanderer plans. Five reached the forward search and two logged a failed door search. On Recycling Sector at 06:45.766 the Director chose a wanderer in area 53 just after a kill. During the five-second rest the player entered areas 30 and 27. The first door and route checks ran at 06:50.766, in area 27. We do not know if either earlier area had a usable door. The log measures simulation time and cannot establish CPU saturation.

**Candidate design** — Separate scouting from permission to act. During combat and rest, keep a short list of nearby opportunities. Recheck safety, current threat, route, visibility and the remaining allowance before committing in the game simulation. First measure elapsed search time, candidate age, rejection reasons and frame cost at walking and sprinting pace. Compare a bounded incremental scan with a worker scoring immutable snapshots if needed. Route queries can mutate engine caches. Keep live queries and actor creation on the game thread. Discard expired results and work from a prior map or load. Preserve one encounter decision and one charge.

**Player direction** — Include short-lived memory of repeated deaths near the same obstacle. Distinguish an observed death from a voluntary reload. Keep inventory and committed events checkpoint-bound. Allow quiet ambient presentation without a weapon, while protecting dialogue, authored reveals and recovery. Treat campaign phases as preferences. Vary the rhythm across runs, avoid recent repeats, and preserve a given run's choices across reloads. Compare two seeds along the same route and verify that a retry does not reroll a committed event. These are proposals for the next prototype.

## Director 6 · original campaign trial

**Before implementation** — The v5 run above left one distant survivor holding up later waves. Forward searches and ambush checks all missed. The player noticed the lull and wanted more action after clean victories but valued recovery after deaths. Early immersion needs to work before the player has ammunition.

**Goal** — Run the base campaign from its opening in an isolated profile. Separate bounded advance scouting from the current decision, retain physical population and supply limits, remember repeated failures at a location and vary chapter preferences between runs. Keep v5 pickup rates and concealment.

**Hypothesis and acceptance** — Earlier searches should discover opportunities during cooldown without spending or acting. Measure timing and rejection causes, revalidate before use and discard stale work on restore. Compare sprint and walk, a straggler and returning pursuer, strong and wounded play, repeated deaths versus voluntary reload, a quiet unarmed opening and two seeds. Check saved decisions, adjacent transitions, observer and inactive operation, campaign boundaries and a fresh Veteran launch through the packaged helper. Keep runtime evidence separate from model tests.

### Prototype 6 verification

**Packaged pilot** — The Apple Silicon helper started a new Veteran game with diagnostics and imported controls. Relaunch restored the same run ID, chapter random state and spending. All three native autosave files remained byte-identical. The archive matched the helper and 137 shader files. Classic mode, observation, a build without the module and a map from an expansion produced no Director encounters. The quiet unarmed opening had no ammunition crisis. A controlled test played a neutral sound there.

**Campaign and retries** — A scripted engine session loaded all 27 original maps in order with 26 adjacent transfers of the same run. Map commands bypassed gameplay and objectives. A separate transfer check carried injected combat history and 173 supply units. Two controlled deaths at the same position survived automatic checkpoint reloads. Local relief appeared only after the second death. Restarting the regular helper restored relief with the same random state and spending, without recording a third death.

**Scouting** — Controlled probes at walking and sprint speeds of 95 and 320 found both door and two-area approach opportunities. A separate staged door test released the actor on the player's opening touch with a single encounter charge and a single supply entry. A second probe delivered an arrival through two areas. The probes selected eligible positions and player states. They establish feasibility, not the frequency on a natural route. Avoiding a speculative actor definition lookup removed a measured cold search spike on the test map. The timing target applies between steps and does not bound an individual engine query or media load.

**Timing replay** — The two successful v5 Recycling timelines supplied 526 observations. Across 32 seeds, two assumed lifetimes and two positive placement models, projected additions ranged from 15 to 16 on Skybridge and 10 to 12 on Recycling Sector. Peak weight was 51 of 57 and 37 of 43 respectively. All 96 negative controls per chapter delivered nothing. This model does not reconstruct routes or prove lost contact from v5 logs. A separate test of the 08:26.516 situation promoted the plan after modeled loss of contact, while the wounded player remained protected. The two C++ suites passed with address and undefined behavior sanitizers. All 17 launcher tests passed.

**Next playtest** — Review the first three chapters of a fresh campaign. Check whether quiet periods, dialogue and the first changes of pace feel natural. Continue in the same profile. Later, compare sightings with delivered placements, track lost and renewed contact, and review local relief after genuine retries. The full campaign still needs a human playthrough.

### Prototype 6 · separate EnPro HD start

**Goal** — Start directly at EnPro Plant with the installed HD visuals, preserving the original campaign rules and the existing Mars City autosave.

**Check** — The packaged helper started chapter nine on Veteran with diagnostics in a fresh test profile. It reported no inherited history, a nonzero ammunition reserve and active Director mode. File traces confirmed reads of the local EnPro textures and the creation of private binary images. The second launch restored the same run and random state with all three autosave files unchanged. The renderer reported some duplicate material definitions and missing images. The load check does not establish how every surface looks during play. For comparison with a continuous campaign, account for the direct start inventory and missing earlier history.


### Prototype 6 · EnPro HD to Monorail playtest

**Scope** — The player reached Monorail on Veteran. Count the five completed chapters after the equipped EnPro restart. Keep the first pistol-only session, the warm-up map and the replayed part of Communications Transfer separate. Director added 57 opponents. The player killed 46 of them. The player found the campaign slightly more interesting and liked the extra encounters. The largest missed opportunities were the reactor spaces, the sentry escort, outdoor combat, Berserk and fights that should feel different from an ordinary reinforcement.

**Composition** — Across the completed route the additions were 24 zombies, 18 imps, 11 maggots and four wraiths. The player asked for tougher opponents, particularly Revenants, Pinkies and airborne enemies. The v6 roster excludes Revenants. In normal waves the large roles are eligible only on the first placement attempt for the first member of an unboosted Challenge group, subject to prior exposure, player condition, navigation and cost. The log does not identify rejected species.

**Missed opportunities** — On Communications Transfer, the opening crossing shows a ready scheduler and an unsafe player sample while the full 50 whole points are still available. Near the final airlock both the safety and population checks fail. The player and placement checks each reject vacuum. The safety flag alone does not distinguish vacuum from other exclusions. During Berserk every recorded sample showed two living additions, 100 health and 125 armor. Twelve authored opponents fell to single punches and there were no reinforcements. Both distant survivors continued to occupy the two physical slots. The player wanted a surge with stronger targets during the effect.

**Doors** — Scouting counted 299 successful door geometry checks, including repeated positions. There was no logged attempt to use an ambush and no staged actor. The player wants an immediate attack when the door opens. A hidden actor receiving normal activation does not guarantee a particular attack. The single lockdown in Recycling Sector accompanied a zombie and an imp. It ended after 1.5 seconds of a planned eight when the area changed from 50 to 49 within Storagehall1. The player did not notice it and expects a sustained fight whenever a door is held.

**Calibration** — Keep the existing ammunition compensation for comparison. The player approved no special relief after one death. At 11 HP on Skybridge the perceived tension was moderate because the player knew where the health packs were. The player felt fine on reaching Monorail. The 0.56 carried strain describes recent load and cannot establish subjective fatigue.

**Next experiment, pending implementation** — Interpret the suggested 10% increase as a relative change from 20% to 22% of authored weight. Compare at equal pacing and distinguish remaining credit from permission to act. Prioritize a reachable heavy lead, separate short Berserk and outdoor encounters, and reserve a full group before a lockdown. Preserve the airlock route and account for air and travel time. Log candidate type, rejection reason and the time from a valid door opportunity to the opening touch. Count actual attacks and meaningful contacts. Compare the two outdoor crossings and Berserk in Communications Transfer, the EnPro reactor and escort, and a small indoor room spanning multiple render areas. Keep the existing save and pilot available for comparison.

## Director 7 · encounter design

**Before implementation** — The five completed v6 chapters above exposed missed opportunities despite unused weight. Distant additions consumed both slots. The same eligibility rules excluded outdoor fights and most large opponents. Good door geometry rarely coincided with the scheduler. A short hold ended at an internal area boundary. Keep the v6 pilot and on-disk Monorail progress separate.

**Goal and acceptance** — Increase the ordinary allowance by 10% relative to v6. Make room for distinct grounded and flying leads, the scale of an arena, friendly support, short outdoor encounters with air checks and a separate time-limited Berserk surge. Rework pursuit, independent door opportunities and staged room holds while preserving recovery, resource accounting, first appearances and progression. Keep the existing supply policy, add costs for new roles and assess safe substitutions and nearby health resources. Verify the last five-map pace excluding warm-up and discarded play, negative controls, state persistence, inactive paths and a fresh isolated Veteran launch with local HD visuals, personal controls, three additional weapons and diagnostics. Separate simulations, engine observations and human playtest evidence.

### Implementation and verification

**Policy** — The ordinary limit is now 22% of authored weight, up from 20%. A heavy lead can spend more of that allowance while adding fewer actors. The total remains distinct from player readiness and from the separate Berserk allowance. An equipped, healthy player can face a familiar Revenant, melee commando or Mancubus where navigation, space and cost permit. A live actor that loses contact still exists and counts toward the physical cap. A blocked private substitution leaves the original trigger intact. No new scripted chains were made eligible. The stock ammunition baseline, one-death response and requirement to discover a class first are unchanged.

**Pacing** — The local replay retained 1,296 samples across the five completed chapters, 391 kills, 57 v6 additions and 46 player kills of those additions. It began at the equipped EnPro restore, excluded warm-up and rolled Communications Transfer back to the saved branch. It ran the scheduler every 250 ms over 32 seeds. All 320 map and seed combinations for depleted reserves without power and for complete placement failure produced zero deliveries. The sanitizer and optimized results matched. These are scheduling tests. They hold observed player outcomes fixed and assume placement and actor lifetime.

**Short opportunities** — With two assumed remote survivors during the recorded Berserk interval, modeled arrival times of 750 ms and eight seconds both allowed six additions. A thirty-second delay allowed none. The old log did not identify those two survivors as remote during the effect. Their placement and the player's actual reactions remain unknown. Under a separate assumption of safe footing, 28 seconds of air and 5.5 seconds to retreat in the two reported crossing windows, the first calculation lost the later encounter to ordinary spending. Holding part of the same allowance after one successful crossing preserved both opportunities under all 32 seeds. With eight seconds of air both were declined. Oxygen and the reason for unsafe readings were absent from v6.

**Spatial checks** — A separate Apple Silicon test build sampled positions on the installed maps with the highest smoothed speeds observed for EnPro, Communications Transfer and Recycling Sector, respectively 257, 270 and 278 game units per second. These tests supplied positions, headings and prior familiarity. The outdoor sample had valid flight routes at 28 of 82 positions. The fixture recorded actual door opening and first attacks at 334 and 317 ms after opening on two maps. EnPro's opening state was off the ground and did not stage an actor. Valid retreat candidates permitted controlled holds on the other two maps. Their duration and impact in natural play remain open. A separate stationary test with supplied resources or power recorded an outdoor group that stopped after damage, and a six-actor surge including a Revenant. No ordinary weight was spent on the surge. None of these fixtures are in the packaged engine.

**Runtime** — The first tests exposed an intermittent renderer layout mismatch even in classic mode. A forced hash collision demonstrated that equal binding descriptions can reference different layouts. Both cache lookups now require layout identity. With validation enabled the collision test and the packaged Communications Transfer launches in classic, observe and active modes completed. This covers the observed case. Longer sessions still need observation.

**Handoff** — Updated the arm64 Setup runtime, reused 137 unchanged compiled shaders and verified the signed helper and bundle. The portable policy and retry tests passed under AddressSanitizer and UndefinedBehaviorSanitizer, as did the door timing assertions and 20 launcher tests. The eight integration translation units passed syntax checks with Director disabled. The packaged HD shortcuts loaded Veteran profiles with local diagnostics and filtered controls. EnPro restored all three additional weapons from its first autosave. The reserved Monorail import preserved the run, random state, inventory, 333 wins, 269 clean wins, 0.82 mastery and seven units of supply credit. The prepared native checkpoint resumed 50 ms after the source game time. The v6 automatic and quick slots remained byte-identical.

**Next check** — Continue from Monorail. Compare the player's sense of pressure with contacts, attack timing, repeated types, remaining ammunition and how often a hold actually delays a door touch. Use the separate EnPro run for an earlier-chapter comparison if desired. No full v7 human campaign, Windows build or Linux build has been completed.

### Veteran playtest · Monorail through Delta Labs Sector 2B

The player found the wider roster much more enjoyable and felt genuinely challenged. Across four completed chapters, excluding abandoned attempts, 45 of 50 staged enemies acquired the player and entered view. The player killed 44. The Director spent 178 of 191 ordinary weight units. Keep the current budget and pickup compensation for the next comparison. The player still had a reason to switch weapons even with a high combined reserve.

**Encounter composition** — In Delta Labs Sector 1 the Director added a Revenant and a Pinky alongside an authored Pinky. The player found this combination genuinely challenging and used the surroundings to get through the fight. Keep this example as a reference for encounter design.

**Doors and positioning** — The player thought they noticed the ambushes. Four were staged, three released and one produced a confirmed opening attack. Keep the frequency steady and check attack timing. All three proposed holds lacked a qualifying door with a retreat route. None of six cached approaches survived revalidation. Four were already behind the player. Prioritize these placement failures before raising the budget.

**Open defect** — Two deaths in Delta Labs Sector 1 produced no retry records. The runtime retry gate still requires version 6. Verify recording, persistence across reload, relief after repeated nearby deaths and no relief after a single death in the packaged v7 pilot. The two observed deaths alone do not establish that relief was warranted.

## Director 8 · reliable encounters

**Before implementation** — The v7 player enjoyed the mixed roster, challenge and weapon changes. All three proposed holds failed the retreat check. Four of six attempts to use a cached route were behind the player by decision time. A version check silently disabled retry memory. Retain the 22% allowance, supply policy, ambush frequency and original campaign protections. Leave the player's choice of tactics out of the skill model.

**Hypothesis** — A fresh route and a verified escape path should make the same budget more effective. Use nearby connected space and short-lived opportunities to stage mixed encounters. Keep the existing limits on timing, sight, navigation, recovery and story doors. Skip a hold whenever safe retreat is uncertain.

**Acceptance** — Test one death, two nearby deaths, reload and recovery on the current version. Reject expired or exposed placements, unsafe rooms and blocked routes. Check actual placement and door release separately from selection. Replay the retained v7 route, keeping simulated outcomes distinct from live evidence. Build the optional Setup runtime and continue from an isolated copy of the Veteran Delta Labs Sector 3 checkpoint with HD visuals and diagnostics. Preserve the original saves and comparison build.

### Verification · Apple Silicon

**Continuation** — The packaged Setup helper adopted the reserved copy and restored a native v8 slot in a new process. Inventory, clips, campaign history, spending and random state matched. The previous profile's saves and log kept their checksums. The playable continuation starts with an empty retry history. A separate fresh start produced a Veteran Mars City autosave.

**Retry regression** — Two controlled deaths at the same location in a disposable profile produced two persisted records. Reloading after one gave no relief. After two, relief applied and survived a process restart. Recovery after leaving the site was covered in the portable suite.

**Previous pace** — Replayed 1,203 observations from the four completed chapters of the v7 comparison across 32 seeds and eight scenarios. The budget stayed at 22%. The two controls produced zero deliveries when every placement failed or when supplies were depleted without an active power-up. The replay holds player state fixed and models actor lifetimes. It cannot reconstruct paths, door access or new player outcomes.

**Engine probes** — A separate instrumented build sampled 660 floor positions across four Delta maps with a speed of 275 units per second. It found 37 covered routes, including 22 across two portals. The test stopped spawning after two successes per map and confirmed eight actual placements. All 24 controlled door checks intercepted touch and released it on forced timeout or wave end. A separate test seeded a three-stage challenge with known roles and a stationary, invulnerable player. The ordinary scheduler delivered two actors, started a hold, delivered the third and released the door after two seconds when the safety check failed. The control with no familiar roles delivered nothing.

**Next playtest** — Check how often natural movement leaves time for a hold, whether the player notices it, how many forward placements reach contact and whether the existing supply balance still encourages weapon changes. The controlled samples do not establish rates in ordinary play. Windows and Linux remain unverified.

[Implementation and verification record](archives/director-8/progress/MASTER.md)

### Veteran playtest · Delta Labs Sector 3 to the finale

The player completed the ten remaining maps after loading the native v8 checkpoint. The log records the final boss defeat and a consistent run identity across nine map transitions. Counts below follow the completed path. They exclude startup warm-ups and events rolled back by a load. The retry count includes abandoned attempts.

**Deliveries** — The Director staged 89 actors across 12 enemy variants. Of those, 82 acquired the player, 78 appeared in view and 79 were credited as player kills. Reinforcements accounted for 55 deliveries. In Hell, Berserk triggered seven extra actors in about eleven seconds, used 35 of 36 surge weight units and left the ordinary allowance untouched. Delta Labs Sector 4, Central Processing and the final map were protected and had no additional actors.

**Geometry** — Three of six staged door ambushes opened on the completed path. The imp in Caverns Area 1 used the opening attack 250 ms after the door opened. Four actors were placed ahead from cached routes, three across two portals. All four acquired the player, entered view and were killed. The fresh fallback found no candidate in 60 searches. All 16 hold checks ended before retreat validation. Fourteen found no eligible screened door and two found the door out of range. No hold started.

**Resources and retries** — The Director supplemented 79 existing pickups. Eight reserve-crisis samples clustered around the transitions into and out of Hell. After the return, the first ammunition pickup cleared the recorded crisis by the next sample. Five deaths were persisted across all attempts, each with one strike at its site. Three strikes cleared after progress. There was no repeated-failure relief during this run.

**Follow-up** — Determine whether earlier door discovery would yield real hold opportunities, and why the fresh forward search rejected every candidate in ordinary play. Preserve the known-safe retreat and visibility checks. Ask how the Hell surge, the Caverns ambush and the late-campaign supply balance felt before changing tuning. The run began in Delta Labs Sector 3. Earlier v8 campaign chapters remain outside this playtest.

## Director 8 · Setup campaign menu

**Goal** — Make the existing Director available in the installed fork through New Game. Classic and Director both lead to the original difficulty screen. Keep the two automatic and quick slots distinct. Preserve the original campaign intro and the dedicated pilot.

**Verification** — On Apple Silicon the native menu rendered both descriptions and preserved the Back path and Nightmare lock. The original Start flow launched Director on Marine and Classic on Veteran in a disposable profile. Load Game showed both sets of saves and identified Director slots. After a restart the engine restored the selected saves. A controlled activation of the native chapter exit in both modes loaded Underground. Director kept its run identity and Marine difficulty. Classic stayed inactive even with the pilot cvar set to 2. All twelve files in the four test slots retained their checksums during the read-only reload trial. Both add-ons were visible under Expansions.

Adding text to the native SWF exposed missing color data in dictionary entry assignment. Copying the channel scale in both assignment overloads restored the original colors. The updated runtime uses the existing release shaders. Full post-menu campaign balancing and checks on Windows and Linux remain open.
