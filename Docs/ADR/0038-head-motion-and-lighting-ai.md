# ADR 0038: Physical head motion, the Lighting AI layer and the AI show generator

- **Status:** accepted (Gevor, 2026-12-03, STATE.md #141). The four open questions were settled the way this ADR recommends (§9). The phases are L0–L8 (§8). L0 (this ADR and the baseline, §7) is done (STATE.md #141); L1 (the model and the subsystem, §2.1–§2.2) is done (STATE.md #142); L2 (fixtures, data, GDTF) is done (STATE.md #143), with MSpeed and the Motion inspector rows split off as L2b; L2b (MSpeed and the Motion rows, §2.3) is done (STATE.md #146). The order is L2b → L6a → L9–L13 → L3–L7 (§9 Q5); L6a (the role assigner) is done (STATE.md #147), so L9 is next.
- **Amendment accepted (Gevor, 2026-12-04, STATE.md #145):** §13, the AI show generator. It writes ordinary, editable cues on song time, with locks and partial regeneration. Phases L9–L15 (§8). Gevor took the recommendation on each of Q5–Q9 (§9), so the order is L2b → L6a → L9–L13 → L3–L7.
- **Related:**
  - ADR 0025 (output mix: one writer, layers), ADR 0026 §6 (HTP/LTP, masters), ADR 0027 (effects in the mix, effect weight), ADR 0029 (audio-reactive effects and flash safety).
  - ADR 0012 §3 and STATE.md #106–#109 (fixture benchmark; the light-rebuild workaround for moving heads), ADR 0018 §4.1 (moving-caster shadow limit), ADR 0037 (MegaLights rejected).
  - ADR 0019 (DMX input, External control), ADR 0033 (GDTF import), ADR 0034 (MVR, product tiers), ADR 0035 (MIDI and OSC).
  - `StageRigFocus::SolvePanTilt` (STATE.md #127): the aim solver tracking reuses.
  - Rules.md: Architecture (state by lifetime, the request bridge, push not poll), §21–22 (no polling tick, measure first), §36 (one source of truth), §54 (determinism), §71 (ADR).

## 1. Problem

Gevor asked (2026-12-03) for fixtures that behave like real stage lighting, plus an automated "Lighting AI" layer that user, DMX, MIDI and OSC control can take over from or blend with.

What StageCraft already has (no change needed): beam and field angle with zoom, frost and prism; light-function gobos, iris and blades; colour science (emitters, CMY, CTO, wheels, cells); photometrics; the shadow budget; GDTF and MVR import; a layered output mix with programmer, effects (including Circle and Sine position effects and fans) and audio-reactive modulation; MIDI/OSC for cues, playbacks and masters.

What is missing:

1. **Heads snap.** `ALightingFixtureActor::ApplyOutputs` puts the pan and tilt attributes straight onto the pivots. A cue with a zero fade, a DMX frame or a programmer click turns a head 540° in one frame. Neither `ULightingFixtureData` nor the GDTF import carries a pan or tilt speed.
2. **No automation that hands over.** There is no tracking, no rig-wide mood, and no rule for how an automated look shares a fixture with a person at the desk.
3. **Lamps are instant.** A tungsten fixture fades in with no thermal lag and keeps its colour at low level. This is a smaller gap.

**Naming:** `StageAI*` is already the voice and LLM assistant (ADR 0016, 0030). The new code is `StageLightingDirector*`; users see "Lighting AI".

## 2. Decision: commanded value vs. physical head

- `ALightingFixtureActor::Attributes` stays the **commanded** value, the output of the mix. It is what DMX output sends, what the inspector shows, what cues record and what undo restores. Nothing about the mix or the files changes.
- A transient **physical head state** (pan and tilt degrees, and their velocities) chases the commanded value. Only the pivots, and the things that follow the real head (throw trace, photometrics, shadow ranking and the moving-caster limit), read it.
- This is how a real rig behaves: the console sends a target and the motor takes time to get there. One model covers every source: cue, programmer, effect, tracking and **DMX input from an external console** (§9 Q1). StageCraft then acts as a visualizer that shows real move times.
- **Rejected:** putting the lag in the mix. DMX output would send lagged values, a stored cue would record a value mid-move, and the effects engine's relative position effects would chase their own lag.

### 2.1 The model (L1)

- `StageHeadMotion` is pure: no UObject, any thread, unit-tested. Each axis follows a speed- and acceleration-limited profile: it accelerates, cruises and decelerates so as to stop on the target without overshoot. A new target mid-move plans from the current position and velocity, so a reversal decelerates first instead of snapping.
- The target is clamped to the attribute's range. Moves never leave it, so a 540° pan takes the route the range allows. Large frame-time spikes (a hitch, a level load) are clamped before integrating, so a hitch never lets a head jump. Zero speed means snap: data without speeds keeps today's behaviour exactly.
- It is deterministic for a given sequence of time steps (Rules §54), so tests are exact.
- **Integration (L1 finding, STATE.md #142).** Each frame integrates the continuous time-optimal profile exactly, segment by segment (accelerate, cruise, brake in closed form). A per-frame braking speed computed from the frame's own dt was tried first: it was exact at a fixed frame rate but passed the target whenever dt changed between frames, which a real game loop always does. With exact integration the motion is independent of the frame rate, arrives in the frame containing the continuous move time, and never passes a target from rest.
- **Passing a target is physical only.** A new command inside the braking distance of a fast head cannot be met within MaxAccel, so the head passes it and comes back. The range ends are hard stops.

### 2.2 Ownership and ticking (L1 subsystem, L2 fixtures)

- `UStageFixtureMotionSubsystem` (a `UTickableWorldSubsystem`, Game and PIE worlds; L1) owns the physical state of every registered head, keyed by its owner actor. The owner registers its head with limits and resting angles, commands it when its pan or tilt attribute changes, snaps it when it must not travel, and unregisters it on EndPlay. A head whose owner was destroyed without unregistering is dropped on the next tick or lookup. At most 4096 heads (ADR 0025 §3 bound); non-finite poses are refused.
- **Ticking.** The subsystem's tick type is `Never` while no head travels and `Always` while one does, switched only on those transitions (`SetTickableTickType`). It is then not in the engine's tick list at rest at all, so an idle stage costs no per-frame work, not even an `IsTickable` query (Rules §21). Each tick steps only the travelling heads and broadcasts `OnHeadsMoved` once with the heads that moved. That broadcast is the seam L2 uses to move the pivots; a listener may command, snap or unregister heads.
- **L2** registers the fixtures and moves their pivots from the physical angles. As built (STATE.md #143): `ALightingFixtureActor` registers its head on BeginPlay (and again on a model swap during play) with a per-head `FStageHeadMovedDelegate`, so a tick calls only the heads that moved instead of every fixture filtering one broadcast (O(N²) at 500 heads). `ApplyHeadPose` is the only code that turns the pivots; it keeps the render workaround, the moving-caster note (`NoteHeadMoved`, so the shadow budget follows the physical motion) and the throw re-trace. Photometrics are notified once more when a head settles. Before play, in editor worlds and without a motion subsystem, the pivots take the attributes at once, as before.
- **Rejected:** putting this in `UShowControlSubsystem`. It already owns the mix, fades, strobes, effects and DMX timing, and motion is presentation, not show state.
- The pivot update keeps the measured engine workaround (`MarkRenderStateDirty` on the beam light; ADR 0012 §3, STATE.md #106): a moving head costs the same per frame as it does in a fade today. Heads now move for the length of their travel rather than the fade, so a snap cue costs frames it used to save. §7 has the baseline this is measured against in L2.
- **Load, undo and placement snap.** Restoring a scene, undo or redo, applying item data and duplicating all put the physical state on the commanded value at once. Only live changes travel. The physical state is never saved.
  - **As built (L2):** the rule is "applying item data snaps, every attribute write travels". Spawn, load, duplicate, a model swap and undo or redo of a deleted or re-created item go through `ApplyItemData` and snap. Undo of a look edit (programmer values restored through `RestoreFixtures`) is an ordinary attribute write through the mix and travels, like the edit it reverts. That is what a console does when the operator undoes a value, and it keeps one write path.

### 2.3 Data (L2)

- `ULightingFixtureData` gains `PanSpeedDegPerSec`, `TiltSpeedDegPerSec` and `PanTiltAccelDegPerSec2`. They are designer configuration with validation (finite, ≥ 0), and defaults come per fixture kind (beam fastest, washes slower). Existing fixture assets get the kind defaults through the content script, not by hand.
- **As built (L2):** four fields, `PanSpeedDegPerSec`, `TiltSpeedDegPerSec`, `PanAccelDegPerSec2` and `TiltAccelDegPerSec2` (a motor per axis), `EditDefaultsOnly`, default -1 = the kind's value. 0 speed snaps; 0 acceleration means no acceleration limit. Kind values: beam 270 °/s and 900 °/s², wash 160 and 450, every other kind 200 and 600. `ULightingFixtureData::GetHeadLimits` resolves and sanitizes them. Existing assets need no content change, because -1 already means the kind default.
- **GDTF:** the import fills speeds only from fields the GDTF specification actually defines. Checked against GDTF 1.2 (DIN SPEC 15800:2022): a ChannelFunction's `RealFade` (seconds to move from PhysicalFrom to PhysicalTo) and `RealAcceleration` (seconds to reach top speed), both default 0 = not given. No other motor-speed field exists. With the range D, T = RealFade and ta = RealAcceleration, the trapezoid D = V (T − ta) gives V = D / (T − ta) when T > ta, and A = V / ta (ta 0: no limit). Axes whose file gives no usable timing keep the kind default.
- **Split to L2b (done, STATE.md #146):** the `MSpeed` attribute and the Motion inspector rows below.
- **Movement speed (`MSpeed`):** an optional `StageCraft.Attribute.MovementSpeed` (0 = full speed .. 1 = slowest) for fixtures whose DMX mode has the channel. It is an ordinary attribute, so cues, the programmer and DMX drive it.
- **Inspector:** a Motion section with read-only speeds and the MSpeed row, through the existing parameter sections.
- **As built (L2b, STATE.md #146):**
  - **Direction.** `MovementSpeed` 0 (the default) is the motor's full speed and 1 the slowest, the direction most fixtures' MSpeed channels use, so DMX 0 is fast. The factor is s = 0.02 ^ value (`StageHeadMotion::ScaleForMovementSpeed`): speeds scale by s and accelerations by s², which stretches every move by exactly 1 / s (up to 50 times) without changing its shape. Speed-0 axes keep snapping, and unlimited acceleration stays unlimited.
  - **Data.** `ULightingFixtureData::bHasMovementSpeed` (off by default, so DMX footprints do not change) adds the attribute and, in the default layout, an 8-bit channel after tilt. It is a Position palette attribute.
  - **Actor.** A movement-speed write drives the new `EFixtureOutputs::Motor`, which hands the slowed limits to the head through `SetHeadLimits`. It is applied before `Pivots`, so a cue changing both moves at the new speed, and a change mid-travel replans the travel under way. Registration uses the slowed limits too.
  - **GDTF.** GDTF 1.2 Annex A defines `PositionMSpeed` ("Movement speed of the fixture's pan/tilt") with no physical unit and no direction. The import maps it to `MovementSpeed`, assumes the low end of the channel's physical span is fastest, and reports the channel as approximated.
  - **Inspector.** A Motion section with Pan Speed (max) and Tilt Speed (max), read-only and never written, plus the Slow-down (MSpeed) row on fixtures that have it.

### 2.4 Lamp and atmosphere (L3, smaller)

- **Lamp response:** an optional dimmer curve (linear, square law) and, for incandescent sources only, a first-order thermal lag with the colour drifting amber at low level. It goes through the same motion subsystem (presentation of a commanded value) and the same rules: commanded values unchanged, no tick at rest. LED fixtures stay instant.
- **Haze:** the beams' volumetric scattering follows one stage atmosphere value instead of being tuned per level. Shadows stay with the shadow budget; its moving-caster limit reads the physical motion.

## 3. Decision: the Lighting AI layer in the output mix

The mix (ADR 0025 §2, ADR 0027 §3) gains one layer, lowest priority first:

1. home look
2. main cue list and playbacks (HTP/LTP)
3. **Lighting AI** (new)
4. programmer
5. effects
6. highlight
7. intensity × masters

- **Manual control wins per attribute** (§9 Q2). The programmer, and through it the inspector, the assistant's edits and MIDI/OSC, overrides the AI only on the attributes it holds. Grab pan and the AI keeps driving the dimmer and colour, the way LTP channels behave on a console.
- **Hand-back blends.** When the programmer releases an attribute, the AI takes it back over a configurable blend time instead of snapping. The physical head motion (§2) smooths position on top.
- **Weight.** Each AI behaviour has a level from 0 to 1, like an effect's weight (ADR 0027 §3). The static look below shows through the rest, so the AI can blend instead of replace.
- **Effects** sit above the AI as they sit above the programmer. A relative position effect moves around the value beneath it, so it can move around the AI's aim.
- **External DMX:** the console owns the output, so the AI holds still and is not written, and the GameMode refuses AI requests, as for effects (ADR 0027 §3).
- **`UShowControlSubsystem` stays the only writer of the mix.** The director subsystem holds the AI's values and asks for a re-mix of the fixtures it changed. It never writes attributes itself.
- **Recording (§9 Q3).** A cue store, a look store and a palette record take the static look without the AI layer (`GetRecordableValues`), as they leave out effects. An explicit **Bake AI** request copies the AI's current values into the programmer as one undo step, so the AI's look can be stored as a cue and played through the existing cue timing, which gives timeline control without a second timeline.
- **Live layer vs. generated show (§13).** This layer is for live, improvised control and stays out of recordings. A pre-built show for a song is made by the show generator (§13), which writes ordinary cues straight into the cue list instead of going through this layer.

## 4. Decision: the Lighting AI's behaviours

- **State:** `UStageLightingDirectorSubsystem` (world, Game and PIE). It holds the active behaviours and their values per fixture ID and validates at its entry points (finite values, `StageCraft.Attribute` tags, the cue bounds of ADR 0025 §3). It writes only through requests: `AModularPlayerController` → GameMode `EvaluateLightingDirectorRequest` → subsystem. No tick of its own except while a tracked target moves.
- **Track (L5).** The target is a stage item (a `TWeakObjectPtr`, released cleanly when destroyed) or a world point. Pan and tilt come from `StageRigFocus::SolvePanTilt`. It re-aims on the target's transform-change events, and per frame only while the target itself is moving. Optional critically damped smoothing of the target position steadies jittery targets; the head's physical motion adds the motor feel.
- **Moods (L6).** `UStageLightingMood` primary data assets (Asset Manager scanned, cooked): Stage Wash, Dramatic Key and Dynamic Sweep to start. A pure **role assigner** gives each fixture a role (key, fill, back, wash, accent) from its kind and its position relative to the stage or the target, ordered by fixture ID so the result is deterministic (Rules §54) and testable on fixed rigs. A mood sets intensity ratios, colour temperature and aim per role.
- **Role assigner as built (L6a, STATE.md #147).** `StageLightingRoles::Assign` (pure, `Show/StageLightingRoles.h`) gives each fixture a role, judged from its kind and its azimuth and elevation around the target. The target is the performers: `GetStageTarget`, `StageRigFocus::FocusHeight` above the performance area's centre, or a tracked point. Rules in order:
  1. Effect kinds (Strobe, Laser, Blinder, PixelBar) are Accent.
  2. A non-finite location is Wash.
  3. At least 65° up is Wash (top light).
  4. More than 110° round from the front is Back.
  5. Soft kinds (wash heads, pars, fresnels) at the front and sides are Wash.
  6. Hard kinds (spot, beam and hybrid heads, profiles) at the front and sides are Key on the key side (`EStageKeySide`, stage left = +Y by default, with ±15° of straight downstage counting as the key side) and Fill on the other.

  The result is sorted by fixture ID and independent of input order. IDs below 1 are dropped, and duplicates are resolved by location. The roles and key side are UENUMs, so mood assets (L6) can key their ratios by role.
- **Movement and music reuse the effects engine.** A sweep is a generated position effect (Sine or Circle with a fan), and beat or level response is the existing audio Sync or Modulate with its flash safety (ADR 0029 §7). No second motion or beat system is built.
- **Controls (L7).**
  - New remote actions: Lighting AI on/off, mood select, AI level and track target. They go through the existing OSC and MIDI paths and the MIDI MAP editor (ADR 0035), so they need the Pro remote-control entitlement that MIDI and OSC already need.
  - A Lighting AI panel, laid out in a Widget Blueprint on a C++ base that only calls the controller's requests.
  - Optionally later, one assistant tool ("set mood"; ADR 0030).

## 5. Product tier

**Free** (Gevor, 2026-12-03; §9 Q4). Head motion and the Lighting AI need no entitlement. Remote control of the AI is reachable only by those who have remote control, which stays Pro (ADR 0034 §2, ADR 0035).

## 6. Files and scene format

- **Scene format:** one version bump in L7 saves the director's settings (enabled, mood, level, track target by item ID). Older files load with the AI off and look exactly as before. A target that no longer exists is reported and dropped.
- The physical head state and the lamp state are transient (§2.2).

## 7. L0 baseline (2026-12-03, STATE.md #141)

`Scripts/Bench/RunFixtureBench.ps1 -Counts 500 -Seconds 10 -Fade 2`: 500 `DA_Fixture_Beam`, zoom fading, Development `-game` at 1600x900, run in the order Move 1, Move 0, Move 1. Gevor's Kmidden editor was open during the runs (another UE 5.8 project, idle), so these numbers are comparable only with runs made under the same conditions. Every L2/L3 comparison repeats the baseline in the same session.

| Run | Idle frame mean (p95) | Crossfade frame mean (p95) | Crossfade game thread | Show tick | GPU |
|---|---|---|---|---|---|
| Move 1, run 1 | 15.52 (20.18) ms | 18.71 (24.00) ms | 17.01 ms | 7.02 ms | 10.5 ms |
| Move 0 (heads still) | 13.30 (15.76) ms | 13.55 (16.24) ms | 7.63 ms | 2.80 ms | 10.0 ms |
| Move 1, run 2 | 13.76 (17.18) ms | 18.36 (22.81) ms | 16.97 ms | 6.93 ms | 10.5 ms |

- **Moving heads cost about 4.8 ms a frame** (crossfade 18.4–18.7 vs. 13.6 ms), all of it on the game thread (17.0 vs. 7.6 ms; show tick 7.0 vs. 2.8 ms, the rest is the deferred render updates of the rebuilt lights). This is the cost head motion adds for every frame a head is travelling.
- Run 1's idle frame is higher than run 2's (15.5 vs. 13.8 ms): the first run of a session warms up. Compare like runs, never a first run against a later one.
- It agrees with STATE.md #109 (moving crossfade 17.3–18.6 ms without another editor open), so the open Kmidden editor costs little here.
- CSVs: `Saved/StageCraft/Benchmarks/FixtureBench_20261203-172744.csv`, `-172853.csv`, `-172947.csv`.

**Budget for L2:**
- With the bench's speeds high enough that every move ends within its 2 s fade, the moving-crossfade frame stays within 5 % of the Move 1 baseline (≤ 19.3 ms), measured in the same session.
- The idle frame and the Move 0 crossfade are unchanged within run-to-run noise (no tick at rest, no cost for still heads).
- With realistic speeds, heads travel longer than the fade. The per-frame cost may then not exceed the Move 1 baseline, only last longer.

**L2 result (2026-12-03, STATE.md #143, same conditions, Kmidden open):**

| Run | Idle frame mean | Crossfade frame mean (p95) | Crossfade game thread | Show tick |
|---|---|---|---|---|
| Move 1, run 1 (first of session) | 14.30 ms | 26.78 (41.62) ms | 25.64 ms | 3.89 ms (max 25.0) |
| Move 0 | 17.01 ms | 14.98 (20.35) ms | 8.41 ms | 2.97 ms |
| Move 1, run 2 | 13.51 ms | 19.04 (23.98) ms | 17.86 ms | 3.00 ms |
| Move 1, run 3 | 14.80 ms | 19.36 (26.70) ms | 18.25 ms | 3.14 ms |
| Move 0, repeat | 13.77 ms | 13.89 (18.05) ms | 7.67 ms | 2.81 ms |

- **Moving crossfade:** the warm runs average 19.2 ms against the ≤ 19.3 ms budget. That meets it, but only just: about 4 % over the L0 runs' 18.5 ms. The pivot work moved out of the show tick (7.0 → 3.0 ms) into the motion subsystem's tick. The first run of the session spiked (max 84 ms) the way L0's first run did not; it is reported, not discarded. Repeat it with Kmidden closed before treating it as a regression.
- **Idle and Move 0:** unchanged (Move 0 repeat 13.89 vs 13.55 ms, game thread 7.67 vs 7.63 ms). The first Move 0 run was noisy in idle too (17.0 ms).
- CSVs: `Saved/StageCraft/Benchmarks/FixtureBench_20261203-192617.csv`, `-192709`, `-192801`, `-192859`, `-192959`.

## 8. Phases

Each phase ends with its tests, a STATE.md entry, and a commit only when Gevor says so.

| # | Milestone | Acceptance |
|---|---|---|
| L0 | This ADR; 500-fixture baseline | Numbers in STATE.md #141 |
| L1 | `StageHeadMotion` pure model and `UStageFixtureMotionSubsystem` (registry, travelling set, tick only while travelling, teardown) | Unit tests: time to target, speed and acceleration never exceeded, no overshoot, mid-move reversal, range edges, frame-time spikes, zero speed snaps; subsystem: idle out of the tick list, wake and sleep on travel, destroyed owners, re-entrant listeners, bound, teardown; mutations caught |
| L2 | Fixtures on the motion subsystem (commanded/physical split, pivots from the physical angles), data and GDTF, Motion inspector rows | DMX out = commanded; no tick at idle; load, undo and duplicate snap; bench within budget (§7); scripted `-game` screenshots mid-move |
| L3 | Dimmer curve, lamp lag, haze, moving-caster limit on physical motion | Unit tests; side-by-side screenshots |
| L4 | Lighting AI layer in `StageShowMix`; override, blend, weight | `StageCraft.Show.OutputMix` extended: partial takeover, release blend, External refusal, recording without the AI, Bake as one undo step |
| L5 | Track | Integration test: a moving prop followed within a stated angle after settling; destroying the target releases the fixtures |
| L6 | Moods, role assigner, sweep and audio through effects. **L6a**, the pure role assigner (`StageLightingRoles`), can be done on its own: L11 needs it too | Role-assigner tests on fixed rigs; mood screenshots |
| L7 | Remote actions, Lighting AI panel, scene format bump | MIDI/OSC tests (latent commands); old scenes load unchanged |
| L8 | Shipping gate only now | `Scripts/Release/PrepareEpicPlaytest.ps1` READY |

**Show generator (§13, proposed; the order against L3–L7 is Q5):**

| # | Milestone | Acceptance and budget |
|---|---|---|
| L9 | Song time. Cue identity and origin (§13.4); the `Timecode` trigger; `StageCueTimeline` lays timecode cues out on song time; `UStageShowTimelineSubsystem` follows the File transport (play, pause, locate); `FStageShowTimeline` and its undo command; scene format 14 → 15 | Timecode cues fire in order at varying dt, none twice and none skipped; a locate gives the same look as GO TO and snaps the heads; the follower is out of the tick list at rest; version 14 files load unchanged (cues get Ids, Manual) and round-trip; an edit marks a generated cue Edited, and undoing it makes it Generated again; follower ≤ 0.05 ms a frame |
| L10 | Offline song analysis (§13.6.1). `IStageSongAnalyzer`, `FStageOfflineSongAnalyzer` on a worker (tempo, beat grid, downbeats, energy per bar, sections and labels, confidence); manual BPM, first beat and tap tempo | A structured test signal: BPM within 0.1, beats within 10 ms, section bounds within 1 bar, the synthetic Intro, Build-up, Drop and Outro labelled correctly. Gevor's annotated tracks (kept locally): ≥ 80 % of bounds within 2 bars. A 5-minute file in ≤ 4 s on a worker, ≤ 1 ms added to any game-thread frame; cancelling or replacing a run is safe |
| L11 | Arranger and full generation (§13.6.2–§13.6.5). Needs L6a. `UStageShowStyle` assets (three to start); `FStageRuleShowArranger`; rig snapshot; position timing aware of head motion, plus a lint; flash safety; palettes and groups; apply as one undo step | The same inputs and seed give an identical cue list; on fixed rigs every section has cues, cue times sit on the grid, intensity follows section energy, no position hit the motor cannot reach goes unflagged, strobes are within ADR 0029 §7; undo and redo restore cues, palettes, groups and timeline exactly. Arranging ≤ 250 ms on a worker (5 min, 500 fixtures); applying ≤ 50 ms on the game thread; cue data ≤ 2 MB saved; a generated show on the 500-fixture bench within the §7 moving budget (≤ 19.3 ms); screenshots of a generated drop |
| L12 | Locks and partial regeneration (§13.5). Locks on sections, cues and tracks; protection for edited cues; `StageShowMerge`; scope (sections, groups, include edited); a report | A merge test matrix: manual cues untouched; locked sections and cues untouched; edited cues protected, or replaced when scoped in; a locked track's fixture states byte-equal before and after; Ids and manual cue numbers stable. One undo step; mutations caught |
| L13 | Show Timeline panel (§13.8). C++ base, Widget Blueprint layout, `UStageTimelineCanvas`; move, trim, split, delete, fade, curve, locks, section edits; beat snap; transport and playhead; lint markers; generate dialog | Each edit made through the controller requests is one undo step, and a drag is one step; scripted `-game` screenshots; paint ≤ 2 ms with 1,000 visible blocks; no repaint while nothing changes |
| L14 | Optional: OSC/MIDI timeline play and locate; an assistant tool that only builds generate requests (ADR 0030) | Remote tests (latent commands); the assistant writes nothing except through the request |
| L15 | Shipping gate for the generator | `PrepareEpicPlaytest.ps1` READY |

## 9. Questions settled (Gevor, 2026-12-03)

1. **Does slew follow DMX input?** Yes. External-console input moves the heads physically; DMX output stays the commanded value.
2. **Where does the AI sit?** Below the programmer; any manual touch wins on the attributes it touches.
3. **Do cues capture the AI?** No. Recording leaves it out; an explicit Bake AI puts it in the programmer.
4. **Tier:** free.

**Settled for the show generator (Gevor, 2026-12-04, "go with your recommendations"):**

5. **Order.** L2b, then L6a (the pure role assigner), then L9–L13, then L3–L7. The generator delivers authoring value on its own and needs nothing from L3–L5.
6. **Which cue list.** The main cue list only, at first. Generating into one of the ten playbacks (at most 999 cues each) can come later.
7. **Tier.** Free, matching Q4. Remote control of the timeline (L14) stays Pro.
8. **Edited generated cues.** Regeneration protects them by default, and only an explicit "include edited" replaces them (still one undo step).
9. **Metre.** 4/4 only at first, with the BPM and first downbeat overridable by hand. Other metres and tempo maps come later.

## 10. Alternatives rejected

- **Lag in the mix** (§2): it corrupts DMX output, recording and relative effects.
- **Motion inside `UShowControlSubsystem`** (§2.2): it mixes presentation into the show-state owner.
- **The AI above the programmer:** a person at the desk could not take a fixture from the AI.
- **The AI writing attributes directly:** it would be a second writer of the mix (ADR 0025 §2).
- **A separate AI motion or beat engine:** the effects engine and audio analysis already do this, measured and flash-safe.
- **Show generator (§13):**
  - **A generated show kept only in the live AI layer.** Not editable, not recordable, and not playable by a console.
  - **A second timeline model with its own player.** Tracking, GO TO, DMX output, recording, MIDI/OSC and undo would all need duplicates, and the mix would get a second writer.
  - **Unreal Sequencer or Level Sequences as the timeline.** They are built for the editor, cannot be edited by users in a packaged game, write properties directly past the mix, and sit outside the history.
  - **An "edited" flag set by each edit path.** Every present and future path (programmer update, inspector, assistant, MIDI) would have to remember to set it. A content hash (§13.4) cannot be forgotten, and undo clears it by itself.
  - **An ML or LLM model choosing cues.** Not deterministic, needs a network and costs money per use. A future analyzer can still be plugged in behind `IStageSongAnalyzer`.

## 11. Consequences

- Snap cues and fast DMX now take real travel time on screen. That is the point, but it costs the per-frame pivot work for the length of each move. Measured in L2 against §7.
- Show files, DMX output and recorded cues do not change because of head motion.
- One more mix layer. Fixtures the AI does not drive keep today's main-only fast path (`IsMainOnlyMix`); the cost is measured in L4.
- **Show generator (§13):**
  - `FShowCue` grows by one small struct (§13.4), and the scene format goes to 15.
  - The cue list can hold hundreds of generated cues. Tracking deltas and palette references keep them small (budget in L11).
  - A locate in song time snaps the heads, which amends the §2.2 rule (§13.9).

## 12. Rollback

- **Head motion:** fixture speeds of 0 restore snapping per fixture. Removing the subsystem restores `ApplyOutputs` writing the pivots from the commanded value.
- **Lighting AI:** off by default and saved off in older files; removing the layer leaves the mix as ADR 0027 §3 had it.
- **Show generator:** generated cues are ordinary cues, so removing the generator leaves every show playable. Without the follower, `Timecode` cues behave as Go cues (L9 implements and tests this fallback). Version 15 files still keep their timeline data for a later build.

## 13. Amendment (2026-12-04, STATE.md #145): the AI show generator on an editable timeline

Gevor asked (2026-12-04) for the AI to generate a concert or show timeline from a song, or from a style and a length. The output must be native, editable timeline and cue data rather than an opaque live layer. Sections, cues and fixture groups can be locked, and only what is unlocked is regenerated. Generation and manual edits share one undo history. Accepted with the §9 Q5–Q9 recommendations.

### 13.1 What exists (checked in code, 2026-12-04)

- **Cue list.** `FShowCue` has a number, label, In time and `FStageCueTiming` (delay, Out time, feature times, curve), plus per-fixture states. Those states hold values and palette references (`FShowCueFixtureState::PaletteRefs`), and cue effects and effect stops sit alongside them.
  - **Triggers are relative.** `EStageCueTrigger` is `Go`, `Follow` or `Wait`. No cue is tied to a point in a song.
  - **The timeline only displays.** `StageCueTimeline::Build` is a read-only layout of GO sequences, drawn by `UStageCuePanel`.
  - **Cues are identified by number,** which changes when cues are renumbered.
- **Undo.** `FStageCueListCommand` holds the whole list before and after. `FStagePalettesCommand`, `FStageFixtureGroupsCommand` and `FStageBatchCommand` (all or nothing) already exist.
- **Audio (ADR 0029).**
  - The File source has an exact sample position, with play, pause, seek and loop.
  - Analysis runs as a stream: `StageAudioAnalysis::FFeatureExtractor` gives bands, onsets, a 6 s autocorrelation tempo and beat phase.
  - Nothing analyses a whole song: no bars, no sections and no energy envelope.
- **Undo history.** Each continuous edit becomes one step through `BeginEditTransaction` and `EndEditTransaction` on `AModularPlayerController`.
- **Scene format:** version 14 (`FStageSceneStore::FormatVersion`).

### 13.2 Decision: generated output is ordinary show data

- **What the generator writes.** It produces `FShowCue`s, `FStagePalette`s, `FStageFixtureGroup`s and cue effects (`FStageEffectEntry`). These are the structures the cue panel, programmer, inspector, tracking, DMX output, MIDI/OSC and the patch sheet already use. Every generated value can therefore be edited by the tools that exist today.
- **Playback needs no generator data.** Metadata the generator writes (sections, locks, the brief, the beat grid) is only for authoring. Deleting it leaves a cue list that plays the same.
- **No second timeline.** The "Show Timeline" is the cue list laid out on song time; it is not another model. This keeps §3's rule.
- **The live Lighting AI layer (§3) is a separate thing.** The generator does not use it. Both share the pure role assigner (L6a), the mood and style data, and the effects engine.

### 13.3 Song time (L9)

- **Trigger.** `EStageCueTrigger` gains `Timecode`, and `FStageCueTiming` gains `TimecodeSeconds` (sanitized: finite, at least 0, at most the song length plus a margin). Its delay and fades work as for any cue.
- **Clock.** The File source's sample position. Capture sources (Input, System audio) have no position, so timecode cues do not run with them, and the panel says why.
- **Follower.** `UStageShowTimelineSubsystem` (`UTickableWorldSubsystem`, Game and PIE) watches the transport.
  - **Playing:** it fires, in order, each timecode cue whose time the clock has crossed since the last frame, through `UShowControlSubsystem` as a GO would.
  - **Locate** (seek, start mid-song, loop wrap): it does a GO TO to the last timecode cue at or before the new time. Tracking (ADR 0026) gives the correct look, and the moved heads are snapped (§13.9).
  - **Pause** holds.
  - Its tick type is `Never` unless the File source is playing and the list has timecode cues (Rules §21), as in §2.2.
- **Manual GO** still plays the next cue, and the follower continues at the next crossing, as a console's timecode does. A per-list "Timecode on/off" stops the follower without changing the cues.
- **Fallback.** Without the follower, or with timecode off, a `Timecode` cue behaves as a `Go` cue.

### 13.4 Cue identity and origin (L9)

`FShowCue` gains `FStageCueOrigin Origin` (`SaveGame`, sanitized):

- `FGuid Id`: survives renumbering, so locks and regeneration are not tied to cue numbers.
- `EStageCueAuthor Author` (`Manual`, `Generated`) and `FGuid SectionId`.
- `uint32 GeneratedHash`: a hash of the cue's content when it was generated (timing, fixture states, effects; not its number or label).
- `bool bLocked`.

**Edited state.** The pure function `StageCueOrigin::GetEditState` derives `Manual`, `Generated`, `Edited` (the content no longer matches its hash) or `Locked`. No edit path has to set a flag: programmer update, inspector, assistant and MIDI all count automatically. Undoing an edit makes the cue `Generated` again by itself. Version 14 files load with new Ids and `Manual`.

### 13.5 Timeline data, locks and partial regeneration (L9 data, L12 behaviour)

`FStageShowTimeline` (scene, `SaveGame`, owned by `UStageShowTimelineSubsystem`) holds:

- **Song:** file name and size, length, and a fingerprint of the decoded audio. It is checked on load: if the song differs, the timeline is kept and a warning is shown.
- **`FStageBeatGrid`:** BPM, first downbeat, beats per bar.
- **`TArray<FStageShowSection>`:** Id, kind (`Intro`, `Verse`, `Chorus`, `BuildUp`, `Drop`, `Breakdown`, `Solo`, `Bridge`, `Outro`), label, start, end, energy 0..1, `bLocked`.
- **`TArray<FStageShowTrack>`:** fixture group Id, role, `bLocked`. A track is a fixture group.
- **`FStageShowBrief`:** style, intensity, movement, strobe allowed, colour choice, seed.
- **Generator version.**

Changes to this data go through `FStageShowTimelineCommand` (before and after).

**Merge rules** (`StageShowMerge::Merge`, pure; scope is the chosen sections × groups, and "include edited"):

1. Manual cues are never changed, moved or deleted.
2. Generated cues in a locked section, locked cues, and (by default, Q8) edited cues are kept as they are.
3. **Locked tracks.** Within a regenerated cue, the fixture states and effects of locked tracks' fixtures are copied from the old cue with the same Id. A regenerated cue whose slot no longer exists, but which held locked-track content, is kept with only that content.
4. **Ids and numbers.**
   - Regenerated cues keep their Id when they fill the same section slot.
   - New generated cues get numbers in their section's band.
   - Numbers that would collide go in between their neighbours at `StageCueRules::NumberResolution`.
   - Manual cue numbers never change.
5. The result comes with a report: cues kept, replaced, added and removed, and why each one was protected. The panel shows it before applying.

### 13.6 Pipeline and interfaces

Each stage is a separate class with one job (SOLID). The pure parts have no UObject, run on any thread, and are unit-tested.

1. **Analysis (L10):** `IStageSongAnalyzer` (C++ interface), with `FStageSongAnalysis Analyze(const FStageSongPcm&, FStageAnalysisProgress&)`.
   - The default `FStageOfflineSongAnalyzer` decodes the whole file on a worker (`FStageAudioFileDecoder`).
   - It runs the `StageAudioAnalysis` band and onset steps over all of it, then fits across the whole song:
     - tempo (autocorrelation over the whole onset envelope, refined as `FitBeats` does) and the beat grid;
     - downbeats (bar phase from low-band onset strength at each beat position);
     - per-bar features (band energies, onset density, level) and the energy envelope;
     - section bounds: novelty on a bar-level self-similarity matrix, snapped to 4- and 8-bar phrases.
   - **Labels are heuristics, and the user can change them:**
     - a quiet opening is Intro, and a quiet ending is Outro;
     - rising energy and onset density over at least 4 bars before a peak is a Build-up;
     - the peak after a Build-up is a Drop;
     - clusters of repeated features are Verse or Chorus;
     - a loud, mid-band, non-repeating stretch is a Solo;
     - a quiet stretch after a loud one is a Breakdown.
   - **Confidence** comes with the result. When it is low, the panel asks for the BPM, tap tempo or the first downbeat.
2. **Without a song:** `StageSongTemplates::FromBrief(Style, Duration, BPM)` builds the same `FStageSongAnalysis` from the style's section template. The rest of the pipeline is the same.
3. **Arrangement (L11):** `IStageShowArranger`, with `FStageGeneratedShow Arrange(const FStageArrangeInput&)`. The input is the sections, grid and energy, the brief, an `FStageRigSnapshot` and the scope.
   - **The rig snapshot** is gathered on the game thread: fixture IDs, kinds, attribute ranges, positions, head limits from `ULightingFixtureData::GetHeadLimits`, groups, and roles from the L6a role assigner.
   - **Determinism.** The default `FStageRuleShowArranger` is deterministic (Rules §54): it uses a seeded `FRandomStream`, and iteration is ordered by section and fixture ID.
   - **Recipes.** `UStageShowStyle` primary data assets (Asset Manager scanned, cooked, validated) give a recipe per section kind:
     - cues per bar;
     - palette strategy;
     - intensity ratio per role;
     - movement: a Sine or Circle position effect with a fan, its rate in beats;
     - beat response: the audio Sync or Modulate of ADR 0029;
     - strobe policy, within the ADR 0029 §7 limits by construction;
     - transition fade in beats, and its curve.
   - **Output** uses palette references and tracked changes only, so a palette edit recolours the whole show and the data stays small.
4. **Merge (L12):** §13.5.
5. **Apply.** One history step, an `FStageBatchCommand` holding `FStageCueListCommand`, `FStagePalettesCommand`, `FStageFixtureGroupsCommand` and `FStageShowTimelineCommand`, labelled "Generate Show" or "Regenerate Drop 2". Running an analysis is not a history step; putting its sections into the timeline is part of the generate step.
6. **Threading.**
   - The snapshot is taken on the game thread.
   - Analysis and arrangement run on a worker (`UE::Tasks`), cancellable.
   - Results carry a generation number, so a stale one is ignored (the ADR 0029 source pattern).
   - Applying runs on the game thread.
   - One job at a time.

### 13.7 Authority and edits

- **Requests.** `AModularPlayerController` gains `RequestAnalyzeSong`, `RequestGenerateShow(const FStageShowGenerateRequest&)` and `RequestEditShowTimeline(const FStageTimelineEdit&)`. The edits are move, trim, split, delete, set fade, set curve, set lock, and edit section.
- **Rules.** `AStageCraftGameModeBase::EvaluateShowTimelineRequest` (a BlueprintNativeEvent) refuses invalid scope, a generation already running, and missing subsystems. Anything it does not recognise is refused.
- **One writer.** `UShowControlSubsystem` stays the only writer of the cue list, palettes and groups. The timeline subsystem calls its validated whole-list setters and never edits cue arrays itself.
- **Manual edits are cue edits:**
  - moving a block changes `TimecodeSeconds`, snapped to beat or bar;
  - trimming changes the In time or delay;
  - splitting duplicates a cue at time t with a new Id;
  - deleting removes it;
  - fade and curve edits change the timing.
- **History.** Each edit is one history step. A drag is one step, through `Begin` and `EndEditTransaction`.
- **Fixture overrides** (pan, tilt, colour, zoom, dimmer) use the existing programmer and Update cue (Track or CueOnly), unchanged. The hash then marks the cue Edited (§13.4).

### 13.8 UI (L13)

- **`UStageShowTimelinePanelBase`** is the C++ `UUserWidget` base. It reads the timeline and cue list, binds to their change delegates (push, never poll) and calls only the controller requests. Its layout, toolbar and style are in a Widget Blueprint.
- **`UStageTimelineCanvas`** is a C++ `UWidget` over a Slate `SStageTimelineCanvas`. It draws, in one paint:
  - the bar and beat ruler;
  - an energy and waveform lane;
  - the section lane;
  - the cue lane;
  - a lane per fixture group;
  - lock and edited markers, lint markers and the playhead.

  It also does hit testing for drag, trim and split. It repaints only when the data changes or the playhead moves.
- **Selected block:** its details reuse the cue detail rows of `UStageCuePanel` through a shared builder, not a copy.
- **Generate dialog:** style, intensity, movement, seed, scope (sections, groups) and "include edited", with the merge report before applying.

### 13.9 How this lines up with L1/L2

- **Commanded vs. physical (§2).** The generator writes commanded values only, as cues. DMX output is unchanged, and the motion subsystem shows the real travel.
- **Position timing uses the L1/L2 model.** `StageHeadMotion::GetMoveSeconds` with each fixture's `GetHeadLimits` gives the time a move needs.
  - A move that must land on a hit starts early: in the previous cue if the fixture is dark there, otherwise as a pre-cue.
  - A hit the motor cannot reach is a lint marker on the timeline.
  - There is no second motion estimate.
- **A locate snaps.** A jump in song time is like loading a scene, not a live move. After the GO TO, the follower snaps the affected heads through the existing snap API of `UStageFixtureMotionSubsystem`. This amends the §2.2 rule to "applying item data, or a locate in song time, snaps; every other attribute write travels". Normal timecode playback travels.
- **L2b.** When a fixture has the channel, `MSpeed` lets the arranger slow a sweep.
- **Nothing in progress is touched.** L1 and L2 are committed (`09f212d`, `1b87f6c`). L9–L13 use only the public head-motion API.

### 13.10 Performance budgets

These are measured in each phase, in the same session and under the same conditions as §7.

| What | Budget |
|---|---|
| Timecode follower | ≤ 0.05 ms a frame while playing; not in the tick list at rest |
| Song analysis | 5-minute 44.1 kHz stereo file in ≤ 4 s on a worker; ≤ 1 ms added to any game-thread frame |
| Arrangement | ≤ 250 ms on a worker (5 min, 500 fixtures, about 300 cues) |
| Apply | ≤ 50 ms on the game thread, once, at a user action |
| Saved cue data | ≤ 2 MB for the show above |
| Playback | the 500-fixture bench running a generated show within the §7 moving budget (≤ 19.3 ms) |
| Timeline paint | ≤ 2 ms with 1,000 visible blocks; no repaint at rest |
