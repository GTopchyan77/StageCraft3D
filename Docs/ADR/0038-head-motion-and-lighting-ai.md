# ADR 0038: Physical head motion and the Lighting AI layer

- **Status:** accepted (Gevor, 2026-12-03, STATE.md #141). The four open questions were settled the way this ADR recommends (§9). The phases are L0–L8 (§8). L0 (this ADR and the baseline, §7) is done (STATE.md #141); L1 (the model and the subsystem, §2.1–§2.2) is done (STATE.md #142); L2 (fixtures, data, GDTF) is done (STATE.md #143), with MSpeed and the Motion inspector rows split off as L2b; L2b or L3 is next.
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
- **Deferred to L2b:** the `MSpeed` attribute and the Motion inspector rows below. L2 makes the motion visible and the data correct; the two rows add operator control and need their own tests.
- **Movement speed (`MSpeed`):** an optional `StageCraft.Attribute.MovementSpeed` (0..1 scales the speed) for fixtures whose DMX mode has the channel. It is an ordinary attribute, so cues, the programmer and DMX drive it.
- **Inspector:** a Motion section with read-only speeds and the MSpeed row, through the existing parameter sections.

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

## 4. Decision: the Lighting AI's behaviours

- **State:** `UStageLightingDirectorSubsystem` (world, Game and PIE). It holds the active behaviours and their values per fixture ID and validates at its entry points (finite values, `StageCraft.Attribute` tags, the cue bounds of ADR 0025 §3). It writes only through requests: `AModularPlayerController` → GameMode `EvaluateLightingDirectorRequest` → subsystem. No tick of its own except while a tracked target moves.
- **Track (L5).** The target is a stage item (a `TWeakObjectPtr`, released cleanly when destroyed) or a world point. Pan and tilt come from `StageRigFocus::SolvePanTilt`. It re-aims on the target's transform-change events, and per frame only while the target itself is moving. Optional critically damped smoothing of the target position steadies jittery targets; the head's physical motion adds the motor feel.
- **Moods (L6).** `UStageLightingMood` primary data assets (Asset Manager scanned, cooked): Stage Wash, Dramatic Key and Dynamic Sweep to start. A pure **role assigner** gives each fixture a role (key, fill, back, wash, accent) from its kind and its position relative to the stage or the target, ordered by fixture ID so the result is deterministic (Rules §54) and testable on fixed rigs. A mood sets intensity ratios, colour temperature and aim per role.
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
| L6 | Moods, role assigner, sweep and audio through effects | Role-assigner tests on fixed rigs; mood screenshots |
| L7 | Remote actions, Lighting AI panel, scene format bump | MIDI/OSC tests (latent commands); old scenes load unchanged |
| L8 | Shipping gate only now | `Scripts/Release/PrepareEpicPlaytest.ps1` READY |

## 9. Questions settled (Gevor, 2026-12-03)

1. **Does slew follow DMX input?** Yes. External-console input moves the heads physically; DMX output stays the commanded value.
2. **Where does the AI sit?** Below the programmer; any manual touch wins on the attributes it touches.
3. **Do cues capture the AI?** No. Recording leaves it out; an explicit Bake AI puts it in the programmer.
4. **Tier:** free.

## 10. Alternatives rejected

- **Lag in the mix** (§2): it corrupts DMX output, recording and relative effects.
- **Motion inside `UShowControlSubsystem`** (§2.2): it mixes presentation into the show-state owner.
- **The AI above the programmer:** a person at the desk could not take a fixture from the AI.
- **The AI writing attributes directly:** it would be a second writer of the mix (ADR 0025 §2).
- **A separate AI motion or beat engine:** the effects engine and audio analysis already do this, measured and flash-safe.

## 11. Consequences

- Snap cues and fast DMX now take real travel time on screen. That is the point, but it costs the per-frame pivot work for the length of each move. Measured in L2 against §7.
- Show files, DMX output and recorded cues do not change because of head motion.
- One more mix layer. Fixtures the AI does not drive keep today's main-only fast path (`IsMainOnlyMix`); the cost is measured in L4.

## 12. Rollback

- **Head motion:** fixture speeds of 0 restore snapping per fixture. Removing the subsystem restores `ApplyOutputs` writing the pivots from the commanded value.
- **Lighting AI:** off by default and saved off in older files; removing the layer leaves the mix as ADR 0027 §3 had it.
