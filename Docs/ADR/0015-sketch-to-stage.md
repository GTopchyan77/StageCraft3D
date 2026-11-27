# ADR 0015: Sketch to Stage (2D drawing window and 3D generation)

- **Status:** accepted. See STATE.md #42; amended in §5 (STATE.md #113: saved with the scene) and §6 (STATE.md #121: hung fixed lights focused on the stage; #123: decks already on the stage; #125: Build from Photo; #127: moving heads' home aim).
- **Related:**
  - ADR 0005 §2 and ADR 0007 §4 (spans and drawn paths: the truss lines become `AStageSpanActor` paths).
  - ADR 0003 and ADR 0004 §3.3 (undo history, `FStageBatchCommand`), ADR 0010 (rules decide undo).
  - ADR 0001 §3.1 (panels are data: `UStagePanelDefinition`).
  - Rules.md: Architecture (state by lifetime, request bridge, push not poll), Engineering Standard §21 (no tick), §37 (explicit state), §54 (determinism), §55 (validate at the trust boundary), §60 (one generation in flight).

## 1. Problem

Gevor's milestone (2026-10-21), "Step 2: Drawing Window & Interactive 2D Sketch-to-3D Reconstruction":

1. A dockable **drawing canvas** with tools: freehand line, polygon (stage shape), straight truss line, fixture point markers; stroke smoothing; erase and clear.
2. A **generator subsystem** that turns the strokes into 3D: closed polygons → stage decks / risers with a height; straight and curved lines → truss spans with corner joints; points → fixtures on grid-snapped positions.
3. The window opens from the main menu and a toolbar button. **Generation is undoable** through the existing history.
4. `TObjectPtr`, encapsulation, no per-frame tick, tests, zero warnings, STATE.md.

What exists:
- Truss runs are `AStageSpanActor` paths of whole sections with corner parts (ADR 0007 §4), placed by `USpawnSystemComponent::SpawnConfiguredItem` (the GameMode validates the full segment count).
- There is **no deck item**: no actor can take an arbitrary floor outline. `ProceduralMeshComponent` is already a module dependency (the gizmo uses it).
- Placements are recorded one step per item (`FStagePlaceItemCommand`); multi-item steps use `FStageBatchCommand`.

## 2. Decisions

### 2.1 Layers and ownership

| Piece | Kind | Owns |
|---|---|---|
| `FStageSketchStroke`, `FStageSketchSettings`, `FStageSketchBuildPlan` (`Sketch/StageSketchTypes.h`) | value types | — |
| `StageSketchMath` (`Sketch/StageSketchMath.h`) | pure functions | smoothing, simplification, grid snap, closing, distance to a stroke, stroke sanitizing |
| `StageDeckMath` (`Placement/StageDeckMath.h`) | pure functions | polygon area, orientation, simple-polygon test, ear-clipping triangulation, point in polygon, outline sanitizing, the extruded deck mesh, panel count |
| `StageSketchGenerator::BuildPlan` (`Sketch/StageSketchGenerator.h`) | pure function | strokes + rules → plan (decks, truss paths, fixtures, warnings) |
| `UStageSketchSubsystem` | `UWorldSubsystem` (Game, PIE) | **the sketch** (strokes, settings, chosen catalog items) of this stage session; planning; streaming the plan's items; one generation in flight |
| `StageSketchBuilder::Execute` (`Sketch/StageSketchBuilder.h`) | function | spawns a plan through a player's `USpawnSystemComponent`, **all or nothing** |
| `AModularPlayerController::RequestGenerateFromSketch` | request bridge | guards, asks for the plan and its assets, executes, records one undo step, reports refusals |
| `UStageDeckData`, `AStageDeckActor` | catalog item, placed item | a deck's outline and height (SaveGame) and its procedural mesh |
| `UStageSketchCanvasWidget` (panel) + `UStageSketchSurfaceWidget` (canvas) | views | the tool being used and the stroke being drawn (transient UI state only) |

- The sketch lives in a **world subsystem**, not in the widget: closing and reopening the window, floating it to another monitor or re-docking it keeps the drawing, and console commands and tests reach the same document. It is per stage session (dropped on level change). It is saved in scene files since §5 (format v13).
- Sketch edits (add, erase, clear, settings) are tool state, not stage state. The panel writes them through the subsystem's validated setters, as the Preferences panel writes the snapping component. Everything that changes the stage goes through the controller.
- The subsystem never iterates the world and never ticks. Views bind `OnSketchChanged` and `OnGenerationFinished`.

### 2.2 Coordinates

Sketch points are stored in **world plan coordinates in cm** (`FVector2D(X, Y)`). The canvas draws them like the viewport's Top projection (`StageViewMath`: pitch −90°, so screen up = +X, screen right = +Y). Strokes are bounded (±10 000 cm, 256 strokes, 512 points per stroke); out-of-range and non-finite points are dropped when the stroke is added (§55).

### 2.3 Strokes and tools

| Tool | Gesture | Stroke | Becomes |
|---|---|---|---|
| Freehand | press, drag, release | points sampled every 4 px, stabilised while drawing (exponential "lazy brush", strength = Smoothing), then simplified (Ramer–Douglas–Peucker, 15 cm) | ends within 75 cm of its start (and ≥ 3 points) → **closed shape → deck**; otherwise a **curved truss line** |
| Stage shape | click corners; click the first corner, double-click or Enter closes | closed polygon | **deck** |
| Truss line | click points; double-click or Enter finishes; a click on the first point closes a loop | polyline | **truss path** (straight legs, corner parts) |
| Fixture | click | one point | **fixture** |
| Erase | click near a stroke (8 px) | — | removes that stroke |

Backspace removes the last clicked point, Esc drops the stroke being drawn. UNDO STROKE removes the last stroke and CLEAR empties the sketch (both buttons, not history steps: the sketch is a scratch pad, the stage is what the history protects). New shapes take the panel's current deck height.

### 2.4 Plan rules (`StageSketchGenerator::BuildPlan`)

Deterministic: the same strokes and rules always give the same plan (§54).

- **Grid.** With snapping on, deck corners and floor fixtures snap to the grid step (25, 50 or 100 cm). Truss points of a whole-section item snap to its **section length** (2 m for F34), so a drawn rectangle has whole sides and closes; stretched items use the grid step.
- **Decks.** Corners are snapped, duplicates and collinear corners removed, and the outline must be a simple polygon (no self-crossing) with at least 0.25 m², else the shape is skipped with a warning. The deck stands on the floor (`FloorHeight`, 0), its origin at the outline's centroid; the height is the stroke's, clamped to the deck item's range.
- **Truss.** Laid out with `StageSpanMath::ComputePathLayout` exactly as the span actor will normalise it, at the truss height (default 6 m). A loop that cannot close, or a path cut by the section cap, is built as laid out and warned about.
- **Fixtures.** A marker within 75 cm of a planned truss is projected onto it (its distance along the leg snapped to the grid) and **hung**: at the truss height, rolled 180°. Otherwise a marker inside a planned deck stands on the **deck top** (the highest deck), otherwise on the floor.
- **Items.** One catalog item per kind, chosen in the panel: a `UStageDeckData`, a `UStageSpanData` whose item type is Truss, and a `ULightingFixtureData`. A missing kind skips its strokes with a warning ("No deck item in the catalog: 2 stage shapes skipped").

### 2.5 Generation request: validate, load, spawn all or nothing, one undo step

1. `UStageSketchCanvasWidget` (GENERATE 3D) → `AModularPlayerController::RequestGenerateFromSketch()`.
2. The controller refuses while a gizmo drag or navigation is in progress, while another generation is loading, or when the plan is empty (the reason, including the plan's warnings, goes to `OnRequestRejected` and the status bar).
3. `UStageSketchSubsystem::RequestPlanAssets` streams the chosen items' Game bundles (`UAssetManager::LoadPrimaryAssets`), keeps the plan pending, and calls back (possibly at once). One generation at a time (§60); the handle is cancelled in `Deinitialize`.
4. `StageSketchBuilder::Execute` spawns each element through `SpawnConfiguredItem`, so `EvaluatePlacement` sees every item with its real quantity (deck panels, truss sections) against the totals of the ones already spawned. **If any element is refused, every element spawned by this request is removed again** and the refusal is reported: the stage is unchanged.
5. On success the controller records **one** history step, `UStageEditHistoryComponent::RecordPlacements` → `FStageBatchCommand` of `FStagePlaceItemCommand`s ("Generate from Sketch (12 items)"). Undo removes all of them; redo restores them through `RestoreItem`, validated by the rules again (a batch is all or nothing, ADR 0004 §3.3).
6. `UStageSketchSubsystem::ReportGeneration` broadcasts the result for the panel's message line; the status bar already shows the recorded step.

The sketch is kept after generating, so a shape can be corrected and generated again (Ctrl+Z first removes the previous attempt).

### 2.6 The deck item

- `UStageDeckData` (catalog): default footprint, default / minimum / maximum height, panel size (quantity unit), surface and skirt materials (Game bundle). Specs (weight, power) are **per panel**; `GetQuantity` = ⌈area ÷ panel area⌉, so session limits and the bill of materials count rental deck panels.
- `AStageDeckActor`: SaveGame `Outline` (actor-local, cm) and `DeckHeight` (cm), so undo snapshots and scene files carry decks with **no scene format change**. Restored values are sanitized in `ApplyItemData` (non-finite or out-of-range points dropped, a self-crossing or too-small outline replaced by the default footprint, height clamped), counted as state repairs (ADR 0013 §3.2).
- A `UProceduralMeshComponent` builds the extruded prism: section 0 the top (triangulated by ear clipping), section 1 the skirt walls (flat-shaded quads, outward normals). No bottom face. Query-only collision on the stage item channel, so decks are selectable and placement surfaces (items can be placed on them). Rebuilt only when the outline, height or item changes.
- Inspector "Deck" section: Height (editable, an undoable shape parameter, refused while locked: `Param_Deck_Height` is in `IsShapeParameter`), Area, Panels and Corners (read-only). Decks do not scale (`SupportsScaling` false). Placing a deck from the Library gives the default footprint.
- Triangle winding follows the engine's own face normal, `(P1 − P2) × (P0 − P2)` (`UKismetProceduralMeshLibrary::CalculateTangentsForMesh`); every triangle is built and then checked against its intended normal, and the tests assert it.

### 2.7 Window and entry points

- Panel tag `StageCraft.Panel.Sketch`, definition `DA_Panel_Sketch` (headless script `Scripts/Content/create_sketch_content.py`), not in the default layout: it opens as **its own pop-up window, like a floating Unreal Editor tool window** (Gevor, 2026-10-21: docking it squeezed the viewport and its toolbar). The shell registers a default window size of 1100 × 820 for it (`FTabManager::RegisterDefaultTabWindowSize`; Slate's fallback is 1000 × 600). Like any panel it can still be docked by dragging its tab, and the layout remembers where it was.
- Entry points: Edit › Sketch to Stage..., the Window menu, and a SKETCH button at the end of the viewport toolbar.
- The canvas is a `UUserWidget` that paints in `NativePaint` (grid, filled deck shapes, truss lines, fixture markers, the stroke being drawn, the snapped cursor) and repaints only on input or `OnSketchChanged`. Wheel zooms about the cursor, right or middle drag pans, Frame resets the view to the strokes.

### 2.8 Alternatives considered

- **Sketch state in the widget.** Lost when the tab closes or the window is re-docked; not reachable by tests or console commands. Rejected.
- **Generator that spawns from the subsystem with its own validation.** A second spawn path would bypass the GameMode or duplicate it. The subsystem plans; the player's spawn system spawns, so the only validation is the existing one.
- **Partial generation** (keep what fits, report the rest). One click would then leave a half-built stage and an undo step that does not match what was asked. All or nothing is simpler to reason about and to undo.
- **Decks from instanced 2 × 1 m panel meshes.** Exact for rectangles only; drawn shapes are arbitrary polygons. The procedural prism fits any simple polygon; the panel count still bills rental decks.
- **Dynamic Mesh / Geometry Script.** More capable, but a new plugin dependency for an extruded polygon. ProceduralMeshComponent is already linked.
- **Interactive 3D preview while sketching.** Useful, but doubles the work of every tool; the plan's counts and warnings in the panel cover the decision before generating. Follow-up.

## 3. Verification

- Pure tests: `StageCraft.Sketch.Math` (smoothing, RDP, snapping, closing, distance, sanitizing), `StageCraft.Sketch.Deck` (area, orientation, self-crossing, triangulation of convex and concave outlines, mesh normals by the engine formula, panel count, outline repair), `StageCraft.Sketch.Plan` (decks, truss snapping to sections and closing, fixtures hung on truss / standing on a deck / on the floor, invalid shapes and missing items as warnings, determinism).
- World test `StageCraft.Sketch.Generate`: a plan spawns decks, a truss path and fixtures through a spawn system; one undo step removes everything; redo restores it; a refusal of the last element leaves the stage empty; a deck's height edit and a restored damaged outline.
- Scripted Standalone run: draw through the console commands, generate, screenshot, undo, redo, save and reload a scene with a deck.

## 4. Consequences

- New placed item type (`AStageDeckActor`), saved through SaveGame properties: scene files stay at format v3.
- The truss height is one value per generation; truss legs are level. Towers, motors and ground supports are not generated.
- The sketch is saved with the scene since §5 (format v13). There is no 3D preview of the plan.
- A fixture on a deck counts as rigged in the cable schedule when the deck top is 2 m or higher (existing rule, ADR 0014).

## Amendment: toolbar dropdowns (STATE.md #100, 2026-11-17)

The window had five rows of segments above the canvas (tools and actions; heights; grid, snap and smoothing; the three item buttons; the photo row). It now has one tool row and one slider row, as the viewport bar did in #87 (ADR 0008 amendments):
- **Tools** stay as the five-button segment (FREEHAND ... ERASE): they change every few strokes, so they stay one click away.
- **Edit**: Undo Stroke and Clear Sketch (greyed out on an empty sketch), Frame Sketch.
- **Snap** ("Snap 50 cm · Smooth Low"): grid step 25 cm / 50 cm / 1 m, Snap to Grid, freehand smoothing Off / Low / High. A pick changes that one setting through `UStageSketchSubsystem::SetSettings`.
- **Items**: one submenu per element ("Deck: Stage Deck 2x1") listing every catalog candidate. This replaces click-to-cycle: any item is one pick away. The pick names the item itself (held weakly), and `SetItem` still refuses one that is no longer a candidate.
- **Photo** ("Photo", "Reading..." during an import): Import Photo..., Remove Photo, Show Under the Sketch, and Read By This PC / Claude (Claude greyed out with the reason when it cannot be reached).
- Sliders: DECK, TRUSS and PHOTO WIDTH share one row.
- TRACE ANYWAY and USE COLOURS stay buttons, next to the result line, shown only while an image is refused as a photograph: the refusal message names them, so they must be visible then.

The menus are pure functions of the sketch's state (`StageSketchMenus`), tested in `StageCraft.UI.SketchMenus`.

## 5. Amendment: the sketch is saved with the scene (STATE.md #113, 2026-11-26)

§2.1 "not saved in scene files" and §4 "not saved with the scene" are superseded.

**Measured before the change** (scripted `-game` run `Sketch113Before`): after three strokes and a truss height change the stage still read "clean"; the saved file (v12) had no sketch. After clearing the sketch and loading the scene, it had 0 strokes, and the truss height was the session's, not the file's.

- **Scene format v13** adds `"sketch"`: `settings` (deckHeight, trussHeight, gridStep, snap, smoothing, photoWidth), `items` (the item chosen for an element, keyed `Deck` / `Truss` / `Fixture`, only when one was chosen) and `strokes` (kind, closed, deckHeight, points as flat x, y pairs in cm). It is written only when the sketch is not empty (`FStageSketchSceneState::IsEmpty`), so starter stages and stages nobody sketched are unchanged.
- **Reading is a trust boundary** (`FStageSceneStore::ReadSketch`). A missing sketch or setting keeps its default, and settings go through `SanitizeSettings`. Item paths must be under the catalog roots that placed items use (`IsCatalogItemPath`). Each stroke goes through the new `StageSketchMath::SanitizeSavedStroke`, and only `MaxStrokes` are kept. Anything dropped is counted in `FStageSceneParseReport::InvalidSketchEntries` and logged; the rest of the scene loads. Older files (v1–v12) read as an empty sketch, and one found in them is ignored.
- **`SanitizeSavedStroke`, not `SanitizeStroke`.** A finished stroke must not go through the gesture work again. Re-running freehand closing on a saved outline whose last edge is longer than `CloseDistance` would open it, turning a deck into a truss line. The saved variant keeps the point, range and height rules and the closed flag as saved. Both share `CleanPoints` / `FinishStroke`.
- **The subsystem stays the source of truth.**
  - `CaptureSceneState` and `RestoreSceneState` are called only by `UStageSceneComponent`: from `CaptureStage`, and from `ApplyDocument` with the environment, before the load marks the stage clean or unsaved.
  - Restore replaces the whole sketch with one `OnSketchChanged`. It cancels a photo import in progress and removes the reference photo (they belonged to the replaced sketch), and chooses a saved item only while it is still a candidate of its element on this PC (deny by default; otherwise the first candidate builds it).
  - Opening a scene, autosave or starter stage replaces the sketch drawn before.
- **Unsaved changes.** `UStageSessionSubsystem` listens to `OnSketchChanged`, as it does to the show data. Drawing, erasing or changing a sketch setting during play marks the stage unsaved, so autosave and the exit prompt cover it.
- **Not saved:** the reference photo (a transient texture made from a file the scene does not own) and the photo import state.
- **Marketplace.** A package whose scene needed a sketch repair is refused like any other repair (`StagePackage::Read`, publishing). The cloud server accepts scene v13 (`sceneCheck.ts`), and validates the sketch on the client only, like the environment and the show data.
- **Measured after** (`Sketch113After`, `Sketch113Fresh`): sketch edits show "unsaved changes"; the file is v13 with the sketch; clear, then load, gives 3 strokes at truss 750 cm, stage clean; a fresh launch that loads the scene gives the same, shown in the Sketch window.

Rollback: stop writing `"sketch"` (and the session binding); v13 files still load, because the field is optional.

## 6. Amendment: hung fixed lights focused on the stage (STATE.md #121, 2026-11-26)

**Measured before** (new test `StageCraft.Sketch.HungFocus`, run before the change):
- Pars drawn on a front truss (X −600) and a back truss (X 400) over a drawn 120 cm deck hung straight down (roll 180), like every fixture the Sketch window hangs.
- The AI assistant had focused the same pars on the stage since STATE.md #119. The same rig therefore looked different depending on how it was added.

**Decision:**
- **One rule for every hanging path:** `StageRigFocus` (`Placement/StageRigFocus.h`), moved out of the assistant's parser.
  - `IsFocusedAtStage(Item)`: fixed LED pars, profiles and fresnels.
  - `FindFocusPoint`: the deck box's centre in depth, the fixture's own Y kept within the deck width, 150 cm above the top.
  - `AimHungFixture`, and `HungRotation`, which combines them.
- **What the Sketch focuses on:** a fixture hung on drawn truss is focused on the decks drawn in the same sketch (`FPlannedDeck` outlines at their tops).
- **What stays straight:**
  - moving heads, strobes and bars (blinders face the audience since STATE.md #124, ADR 0016 §8);
  - fixtures in a sketch without a deck;
  - fixtures standing on a deck or the floor.
- **Where it applies:** a photo imported into the sketch becomes strokes and gets the same rule. Build from Photo (Vision, `StageVisionBom`) places its own hung fixtures; since STATE.md #125 it turns them with the same rule.

**Not done (closed in STATE.md #123):** decks already on the stage were not considered, only the ones drawn in the sketch, because the generator saw only the sketch. A sketch of truss alone over an existing stage hung straight.

**Decks already on the stage (STATE.md #123, 2026-11-27):**
- **Measured before** (`-game` `Sketch123Before`, Concert template with a sketch of one truss line at X −1400, 7 m, in front of the deck X −1100..700, and two pars on it, no deck drawn): both pars hung at (−1400, ±300, 700) with the plain hang, pointing straight down at the audience floor.
- **Decision:** `UStageSessionSubsystem::GetPerformanceArea()` (read-only; the box over every placed deck's top, corners in world space) is the one source for "where the stage is". The assistant's runner uses it instead of its own copy. `FStageSketchBuildRules::StageArea` carries it into the still pure generator, which joins it with the drawn decks, so a drawn extension beside a built deck moves the focus to their joint centre. `UStageSketchSubsystem::MakePlan` fills it, so the window's "Will build" preview and GENERATE agree.
- **Alternative rejected:** giving the generator the session or actors. It stays pure and deterministic, so the area is passed in as a value.
- **Verified:** `Sketch.HungFocus` (+5 checks) and the new world test `Sketch.StageArea` (an empty stage has none; a placed deck's top at its height; a moved deck moves it; truss alone is none). Two mutations caught. `-game` `Sketch123After`: the sketched pars and the assistant's "front truss" pars all beam along (0.941, 0, −0.337), 70.3° from straight down, onto X −200, Z 270.
- **Closed in STATE.md #125:** Build from Photo placed its own hung fixtures straight (Vision).

**Build from Photo (STATE.md #125, 2026-11-27):**
- **Measured before:** the new `StageCraft.Vision.HungFocus` against the old `StageVisionBom::MakeBuildInput` failed only its three aim checks: a flown LED par on the photo's front run, a flown blinder on its back run, and a par over an already built deck all hung with the plain roll 180. Placement and the straight moving heads already passed.
- **Decision:** `MakeBuildInput` takes `StageArea` (the decks already on the stage, default none), joins it with the photo's own deck box (the whole stage at the deck height) and turns each flown light with `StageRigFocus::HungRotation` per spot, so pars, profiles and fresnels focus on the performers, blinders face the audience (STATE.md #124) and the rest hang straight, as in the Sketch window and the assistant. `UStageVisionBomSubsystem::MakeBuildPlan` passes `UStageSessionSubsystem::GetPerformanceArea()`. It stays pure: the area is a value.
- **Verified:** `Vision.HungFocus` (pure: par beam (350, 0, −330) onto the photo deck's centre, blinder (−1750, 0, −430) towards the audience, moving heads straight, a photo without a deck over a built stage focused, nothing anywhere straight) and the world test `Vision.HungFocusOnStage` (through the subsystem: a truss-and-pars bill hangs straight on an empty stage, then focused once a real deck is placed). Two mutations caught (the subsystem passing no area; the pure function ignoring `StageArea`). No `-game` run: Build from Photo needs the online vision model.

**Moving heads hung with a home aim (STATE.md #127, 2026-11-27):**
- **Measured before** (`-game` `Home127Before`, Concert): "hang 2 moving heads on the front truss" placed fixtures 10 and 11 at Pan 0 / Tilt 0, beams straight down onto the deck's front edge under the truss, while pars on the same truss were focused on the performers. The Sketch window and Build from Photo did the same.
- **Decision:**
  - A moving head (`StageRigFocus::IsHomedAtStage`: a fixture with pan and tilt) keeps the plain hang: its body is clamped square to the truss.
  - Its **home pan / tilt** points the beam from the pivots (`PanPivotOffset + TiltPivotOffset`) at the same focus point as a par hung there (`FindFocusPoint`). The value is solved within the fixture's ranges, using the nearest reachable aim when the focus is out of reach. That is how a programmer sets a rig's home position, and a cue or the programmer still moves the head from there.
  - `FHungFocus::HomePanTilt` carries it. It is unset without a deck and for every other fixture.
  - The plans carry it too: `FStageSketchFixturePlan` / `FStageSketchItemPlan::HomePanTilt` and `FStageVisionBomPlacement::HomePanTilt`.
  - `StageSketchBuilder` gives it to the deferred fixture before play (`ALightingFixtureActor::PrepareHomePanTilt`, which `PrepareImportedPatch` now uses as well). The fixture shows it at once, keeps it as its home look (`HomeAttributes`, saved with the scene), and undo / redo restore it.
  - The assistant's reply says "focused on the stage" for them as for pars.
  - `SolvePanTilt` / `BeamDirection` moved from `StageMvrImport` into `StageRigFocus`, so MVR focus points and hung moving heads use one solver (ADR 0034 §6).
- **Alternatives rejected:**
  - Tilting the body like a par: a moving head is clamped square, and its beam is aimed with pan / tilt.
  - Aiming at the audience or leaving the plain 0 / 0: the performers are what a home position lights.
  - Setting only the home look: the output would stay at 0 / 0 until the next cue.
- **Not done:** the Concert starter stage's own Beams keep their saved 0 / 0. Fixtures already placed are not re-aimed.
- **Verified (#127):**
- **`Sketch.HungFocus`:** moving heads still hang straight and now get a home aim: front Pan 0 / Tilt −45.36, back Pan 0 / Tilt 56.64. Over a built stage they are aimed the same way; without a deck, and for pars, there is none.
- **Test `StageCraft.Sketch.MovingHeadHome` (world):**
  - a real `ALightingFixtureActor` placed through the builder hangs plain;
  - its output and home look are Pan 0 / Tilt −30.83, and its beam lands on the deck's centre 150 cm above the top;
  - the same holds after undo and redo.
- **`Vision.HungFocus`:** a flown moving head is aimed at the photo deck by its home pan / tilt.
- **Mutations:** three caught. The old rule (no home aim) fails 7 aim checks across the three tests. A builder ignoring the plan's aim fails 6 world checks. Setting only the home look and not the output fails 4.
- **`-game` `Home127After`** (Concert): the same request placed fixtures 10 and 11 at Pan 0 / Tilt −45.43 with the reply "focused on the stage". Save, New from Template, then Load brought both back at the same values.

**Verified:**
- **Test `StageCraft.Sketch.HungFocus`:**
  - a front par aims along (400, 0, −430) and a back par along (−600, 0, −430);
  - a deck par is not turned;
  - moving heads, blinders, non-fixtures and a sketch without a deck hang straight.
- **`-game` `SketchFocus121`:**
  - a sketch loaded from a scene file with a 16 × 16 m deck at 120 cm and pars generated front pars at P 42.93°, the back par at P −54.37° and the deck par at R(0), matching the assistant's;
  - the generation is one undo step.
