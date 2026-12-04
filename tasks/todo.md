# StageCraft 3D — Task List

See `STATE.md` for detailed history of completed work.

## Phase 3 — Player Controller & Spawning/Deletion
- [x] Implemented, compiled, headless smoke-tested (see STATE.md #3)
- [ ] Manual PIE verification (Gevor): place props by holding LMB, lights by single click, RMB deletes

## Phase 4 — Selection & Transform Gizmo
- [x] `Gizmo` trace channel (ECC_GameTraceChannel2) + `StageCraftCollision::GizmoChannel`
- [x] `USelectionComponent`: interface-based selection, OnSelect/OnDeselect highlight swap, auto-release on OnDestroyed, `OnSelectionChanged` delegate
- [x] `AModularTransformGizmo`: world-space translate arrows / rotate rings, drag via cursor ray vs. drag plane, snapping props, Space toggle, constant screen size (ticks only while attached)
- [x] Controller click arbitration (gizmo > item select > empty deselect+place; RMB item delete > empty deselect+disarm), Space binding with legacy-key consumption
- [x] Game target compiles clean (editor target blocked by Live Coding while the editor was open)
- [x] Editor target rebuilt and up to date
- [x] Clean -Rebuild of Game + Editor targets, 0 errors / 0 warnings; config + input fallback audited (STATE.md #8)
- [ ] Manual PIE verification (Gevor): see STATE.md #8 checklist; re-run it on the Phase 5 build, since `AModularBaseActor` changed

## Phase 5 — Concert Production & Lighting Suite (architecture: STATE.md #9)

### 5.1 Core C++ (implemented; Editor target compiles clean; PIE smoke-tested by Claude, STATE.md #10)
- [x] Equipment data model: `ULightingFixtureData`, `UAudioEquipmentData`, `UStageTrussData`, `FStageEquipmentSpecs`, `EStageItemType::Truss/Audio`
- [x] Placed-instance state: `ALightingFixtureActor` (FixtureId, DMX patch, attributes, pan/tilt/beam), `AAudioEquipmentActor`, `AStageTrussActor`
- [x] Parameter model: `FStageParameterValue/Descriptor/Section`, `IStageParameterInterface`, Param/Attribute/FeatureGroup native tags
- [x] `AModularBaseActor`: Info + Transform sections, `OnParameterChanged` (including gizmo moves via root `TransformUpdated`), `InstanceLabel`
- [x] Inspector C++ bases: `UStageInspectorPanel`, `UStageParameterSectionWidget`, `UStageParameterRowWidget`, `UStageCraftUITheme`; `HUDWidgetClass` on the controller
- [x] `UShowControlSubsystem`: fixture registry, auto fixture ID and auto-patch, patch conflict query, cue store/go/fade, Internal/External control source
- [x] DMX boundary: `UStageDMXBridge`, fixture `WriteDMX`/`ReadDMX` (8/16-bit, CMY), `RenderDMXUniverse`
- [x] New catalog category tags (Stage.Deck/Riser, Truss.*, Rigging.*, Lighting.*, Audio.*)
- [x] Editor target build with the editor closed (STATE.md #10)
- [x] Row widget builds missing editors at runtime in `EditorSlot` (one generic row WBP for every type; interim Color R/G/B editor)
- [ ] Rebuild the Game target after the `EditorSlot` change (only the Editor target was rebuilt)

### 5.2 Content (Part 2, STATE.md #10)
- [x] `DA_StageCraftTheme` (UStageCraftUITheme, C++ default palette)
- [x] `WBP_StageParameterRow` (generic row: GroupColorStrip, LabelText, EditorSlot, ValueText, UnitsText); replaces the planned per-type row WBPs
- [x] `WBP_StageParameterSection` (HeaderBar, GroupColorStrip, HeaderText, RowContainer) and `WBP_StageInspectorPanel` (TitleBar, TitleText, SubtitleText, EmptyState, SectionContainer ScrollBox; defaults for Theme, SectionWidgetClass, FallbackRowWidgetClass)
- [x] `WBP_StageCraftHUD` (inspector docked on the right) + `BP_StageCraftPlayerController` (HUDWidgetClass) + `BP_StageCraftGameMode`, set as the `L_StageTest` GameMode override
- [x] Test equipment in `/Game/StageCraft/Data/`: `DA_MovingHead_Test`, `DA_LineArray_Test`, `DA_Truss_Test`; Data folder added to the Asset Manager scan
- [x] `L_StageTest`: volumetric fog, night lighting, 40 m floor fix, two moving heads + line array + truss pre-placed
- [ ] HUD layout: left catalog, bottom show panel, top bar; stretch-anchor the inspector top-to-bottom in the designer
- [ ] Style the runtime editors from the theme (SpinBox/EditableTextBox styles in `UStageCraftUITheme`); widen the units column
- [ ] More test content: LED par (RGBW, no pan/tilt), subwoofer, 2 m / 3 m truss, chain hoist; real meshes instead of 1 m engine shapes

### 5.3 Features on top of the core
- [ ] Light color picker WBP (HSV wheel + RGBW faders) calling `CommitValue`, replacing the old `bSupportsColorEditing` path
- [ ] UMG catalog panel: category tabs from `StageCraft.Category.*`, icons via the UI bundle, click to `SelectItem`
- [ ] Show panel WBP: cue list, Store / Go / Back / Delete, fade time, control source switch, patch conflict warning
- [ ] Strobe clock in `UShowControlSubsystem` (one tick for all strobing fixtures)
- [ ] Beam visual: cone mesh/material driven by Zoom and Dimmer; laser fixture actor (Niagara)
- [x] ~~`StageCraftDMX` module over the DMX Engine plugin~~ replaced by our own Art-Net / sACN input (STATE.md #46, ADR 0019); DMX output still open
- [~] Show file save/load: stage scenes done (STATE.md #26, JSON scene files with items, transforms, ids, SaveGame state); cue list not saved yet
- [ ] Rigging: snap fixtures to truss `RiggingPoints`, truss-to-truss `Connectors`, load per point against the safe working load
- [ ] Audio: coverage cone visualisation, line array hang builder (splay chaining)
- [~] Multi-select done (Ctrl+Click, group gizmo and numeric transforms, batch delete; STATE.md #26); group edit of non-transform inspector parameters still open

### 5.4 Verification (Gevor)
- [x] (Claude, automated PIE) Select Spot 102: the inspector shows Info/Transform/Patch/Dimmer/Position/Color/Beam with live values; Dimmer 25 dims the beam
- [ ] PIE: open `L_StageTest`, click each pre-placed item (Spot 101/102, Main L 01, Truss DS 01); check the Audio and Rigging sections
- [ ] PIE: edit Pan/Tilt/Zoom/Color R-G-B/Label; the light and rows update live
- [ ] PIE: drag with the gizmo; the Transform rows update live
- [ ] PIE: StoreCue 1 / change values / StoreCue 2 / GoToCue 1; the fade runs over the fade time
- [ ] Output Log: `Fixture N registered (...), patch U.AAA.` for each placed fixture, with no patch overlaps

## Backlog
- [x] RMB fly navigation (mouse look, WASD/QE, wheel speed) with click-vs-drag arbitration (STATE.md #11)
- [ ] PIE verification (Gevor): STATE.md #11 checklist (look/fly/speed, RMB click-delete vs. drag, buried gizmo visible and draggable, fog)
- [ ] Orbit (Alt+LMB) / pan (MMB) / focus-on-selection (F)
- [ ] Hover highlight via IInteractableInterface::OnHoverBegin/End (needs a cheap throttled cursor trace)
- [ ] Gizmo handle hover highlight
- [ ] Place onto an existing item with a modifier (plain LMB on an item now selects it)
- [x] Gizmo drawn on top of geometry: `M_GizmoHandle` (Disable Depth Test) + `TraceHandles` picking (STATE.md #11)
- [ ] Local-space gizmo option
- [x] Undo/redo (STATE.md #25, ADR 0003)
- [ ] Overlay materials for hover/selected (content)

## Editor UX fixes, round 2 (STATE.md #12)
- [x] Placement dead after RMB delete/miss: RMB on empty no longer disarms; Esc = Cancel; press-position click trace; threshold 12 counts
- [x] RMB capture moved to `UStageCraftGameViewportClient` (engine-native hide/raw-delta/restore); no mid-press SetInputMode or context churn
- [x] Editor build clean; PIE startup log clean, custom viewport client active
- [ ] PIE verification (Gevor): STATE.md #12 checklist (delete then place loop, RMB look/fly, gizmo drag + RMB, alt-tab)

## Fly camera rewrite (STATE.md #13)
- [x] `AStageCameraPawn` as plain APawn: damped look (pitch clamp 89, no roll), W/S look-vector, A/D strafe, E/Q pure world Z on its own axis, damped velocity, wheel speed
- [x] RMB navigation-only; Delete key deletes the selection (replaces RMB-click delete)
- [x] Editor build clean; in-PIE flight test passes (pure Z, smooth ease, 89 clamp)
- [ ] Feel check with a physical mouse (Gevor): STATE.md #13 checklist

## Wheel fly speed (STATE.md #14)
- [x] Wheel changes fly speed with or without RMB; uniform on all axes; eased; 10 cm/s to 200 m/s; `OnFlySpeedChanged` + interim on-screen readout
- [x] Editor build clean; in-PIE speed test passes (injected wheel, per-axis speeds, mid-flight easing, clamps)
- [ ] Bind `OnFlySpeedChanged` in `WBP_StageCraftHUD` and drop the debug-message readout
- [ ] Feel check (Gevor): STATE.md #14 checklist

## Look speed follows fly speed (STATE.md #15)
- [x] `GetLookSpeedScale()`: sqrt curve vs 1200 cm/s, clamp x0.5..x3, toggle `bScaleLookWithFlySpeed`; smoothing unchanged
- [x] Editor build clean; in-PIE look test matches formula exactly at 4 speeds incl. both clamps
- [ ] Feel check (Gevor): fast flight turns faster but controllable; tune exponent/clamps if needed

## Phase 5 Part 2 UI: inspector binding, dropdowns, fader bank (STATE.md #16)
- [x] `UStageParameterViewWidget` / `UStageParameterControlWidget` bases: selection follow, live refresh, commit + read-back, focus-safe refresh, deferred rebuild
- [x] Inspector + rows on the new bases; Enum type + dropdown rows; item Type selector (swap fixture/speaker model in place)
- [x] `UStageFaderWidget` (fader / toggle / color channel), `UStageEncoderWidget` (painted dial), `UStageFaderBankWidget` (quick-access bar)
- [x] `WBP_StageFaderBank` + docked in `WBP_StageCraftHUD` bottom-left; `DA_MovingHead_Wash_Test`
- [x] Editor + Game targets build clean; in-PIE two-way binding / clamp / focus / type-swap / audio test passes
- [ ] Visual + mouse check of faders and encoders (Gevor): STATE.md #16 checklist
- [ ] DMX mode list per fixture (data + patch), exposed through the Enum row
- [ ] Optional: one-line fix of `HandleAddWidgetToBlueprint` (UnrealNGGMCP) to honour `user_widget_class`

## Pan/Tilt encoder usability (STATE.md #17)
- [x] Vertical delta drag past the drag threshold, no value jump; high-precision mouse with the cursor restored on release
- [x] Shift fine mode (`FineScale` 0.2) for drag and wheel; clamped accumulator with no dead zone
- [x] Value popup ("Pan: 45.0°", "fine"), escapes the bar's clipping; hover/active highlight; `ResizeUpDown` cursor; eased needle
- [x] Double-click `ResetToDefault()` via the new descriptor `DefaultValue` (fixture defaults)
- [x] Editor + Game builds clean; in-PIE synthetic-input test passes on Pan and Tilt
- [ ] Feel and visual check with a physical mouse (Gevor): STATE.md #17 checklist
- [ ] Optional: share drag/popup/reset with `UStageFaderWidget`

## Core architecture & shop foundation (STATE.md #18)
- [x] `UStageProfileSubsystem` (persistent profile/wallet/entitlements, SaveGame slot, integrity hash, friend-only mutation)
- [x] `UStageEconomySubsystem` (product catalog, ownership, validate → backend → re-validate → atomic commit) + `UStageCommerceBackend` / local backend
- [x] `UStageProductData`, `UStageUnlockCondition` (+ Entitlements / ProfileLevel), economy structs and result codes; item `RequiredEntitlement` / `ParameterEntitlements`
- [x] `UStageSessionSubsystem` (placed items, power/weight totals, session limits, single parameter write path, dirty flag)
- [x] GameMode rules (`EvaluatePlacement` / `EvaluateParameterChange`, `SessionRules`); controller request bridge; views commit via the controller and show locks
- [x] Dev console commands (`StageCraft.Shop.*`, `StageCraft.Profile.*`), Shipping-safe
- [x] Editor / Game / Shipping builds clean; in-PIE economy test passes (locks, purchase, forged product, funds, parameter lock, power rule, travel, persistence, tamper)
- [x] Rules.md architecture + economy security section
- [ ] Manual check (Gevor): STATE.md #18 checklist
- [ ] Shop widget + wallet readout (refusals and purchases now show in the workspace status bar, STATE.md #24)
- [ ] Lock badges / Unlock buttons in the catalog
- [ ] Session-limit check on Type swap; parameter display names in lock messages
- [ ] Server-authoritative commerce backend + RPC requests when multi-user/marketplace starts

## Phase 6 — Dockable workspace, detachable viewport, preferences (design: `Docs/ADR/0001-dockable-workspace.md`, STATE.md #20)
- [x] Architecture designed; engine facts verified in UE 5.8 source (ADR §2)
- [x] Gevor approved the ADR decisions (Standalone/packaged-only workspace, PIE keeps the current HUD; UMG panels in Slate dock tabs; existing view-binding pattern)
- [x] Phase 0 spike on `spike/dockable-workspace`: GO (ADR §8, STATE.md #21). Verified by Claude in Standalone Game: docked viewport + panels, float to monitor 3, cursor picking docked and floated, unknown tab on restore, reset, level travel, saved resolution untouched; +0.32 ms GPU at 1600x900
- [ ] Gevor, by mouse in Standalone Game (Play > Standalone Game): drag-split/re-dock/tear-off tabs, move the floating viewport between monitors, RMB fly + gizmo + Delete in a floated viewport, Alt+Enter/F11 with a floated viewport, OS-close a floating viewport window, resize the main window
- [ ] **Phase 1 as requested by Gevor 2026-10-06 ("Core Window Manager & Workspace Layout System") = ADR Phase 1 shell + ADR Phase 2 layouts.** The spike code is the base. Plan (ADR §9):
  - [x] `UStagePanelDefinition` (`StagePanel` primary asset, ID name = panel tag, widget class in the `UI` bundle, async load); replaces the interim `InspectorPanelClass`/`FaderBankPanelClass` config
  - [x] Shell: spawners from the subsystem's panel list (idempotent), tab labels from definitions, menu bar slot, `CaptureLayout`, main-window placement capture/apply, persist hook, main-window close snapshot (`RequestDestroyWindowOverride`)
  - [x] `FStageLayoutStore` (pure): versioned JSON file, name validation, list/save/load/delete, corrupt/version mismatch -> `.bak`, clamp main + floating windows to monitor work areas
  - [x] Subsystem API: `ClosePanel`, `GetAvailablePanels`, `GetPanelDisplayName`, `ApplyLayout`, `SaveCurrentLayoutAs`, `DeleteLayout`, `GetBuiltInLayouts`/`GetUserLayouts`, `GetActiveLayoutName`; `OnLayoutApplied`, `OnLayoutsChanged`; session autosave (deferred, async write) + restore on launch
  - [x] `SStageWorkspaceMenuBar` view: Window (panel toggles, Reset Layout) and Layout (built-ins, user layouts, Save As, Delete) menus; reads state when opened, commits through the subsystem
  - [x] Console commands: `OpenPanel`, `ClosePanel`, `SaveLayout`, `LoadLayout`, `DeleteLayout`, `ListLayouts`
  - [x] Automation tests `StageCraft.Workspace.LayoutStore.*`
  - [x] Data assets `DA_Panel_Inspector`, `DA_Panel_FaderBank`; AssetManager `StagePanel` scan entry
  - [x] Build Editor + Game (Development, Shipping), run tests, scripted Standalone verification (save, restart, restored; corrupt file; off-screen clamp; level travel). STATE.md #22
  - [ ] Gevor, by mouse in Standalone Game: menu bar visuals, Window/Layout menus (toggle, Reset, Save As + inline error, Delete), drag tabs/windows then restart restores, maximized main window round-trip (STATE.md #22)
  - Left for later phases: viewport-overlay HUD layer, fullscreen routing, viewport tab close button, floating window titles (ADR Phase 5)
- [ ] Phase 3 preferences: `UStageCraftUserSettings`, Preferences panel (General, Layout, Viewport, Graphics)
- [ ] Phase 4 key bindings: IMCs to assets with player-mappable keys, `UEnhancedInputUserSettings`, Keyboard page
- [ ] Phase 5 polish: Slate style from `UStageCraftUITheme`, overlay DPI rule, per-monitor fullscreen viewport

## Phase 7 — Placement mode, transform editing, audio (requested by Gevor 2026-10-06; design: `Docs/ADR/0002-placement-and-audio.md`, STATE.md #23)
- [x] `StagePlacementMath` (pure transform rules) + `USpawnSystemComponent` reduced to a stateless spawn/delete executor; continuous placement (`EStageItemPlacementMode`) removed
- [x] `UStagePlacementToolComponent` (Select/Place mode, armed item, preview state, single-click place, snap/fail events) + `AStagePlacementPreview` (ghost mesh + landing decal)
- [x] Controller: screen-position input handlers, Place-mode click routing, hold never spawns, event-driven preview refresh (viewport `OnCursorMoved` + camera moves, coalesced to next tick), P / Esc / Space keys, `RequestPlaceItem`
- [x] Gizmo Scale mode (axis + uniform) and Space cycling; inspector Scale row with clamping
- [x] `UStageItemLibraryPanel` + `Panel.Library` + `DA_Panel_Library`, docked left in the Default layout
- [x] Audio: `UStageAudioSubsystem`, `UStageCraftUserSettings` (master/effects/mute, persisted), `UStageAudioDeveloperSettings` (cue map), `UStageEditorAudioFeedbackComponent`
- [x] Menu bar: Edit (modes) and Audio (mute, sliders) menus; console commands `StageCraft.Edit.*`, `StageCraft.Audio.*`
- [x] Content via Python commandlet: `M_PlacementGhost`, `M_PlacementMarker`, `SFX_*` feedback sounds, `DA_Panel_Library`
- [x] Automation tests `StageCraft.Placement.*`, `StageCraft.Audio.*`, `StageCraft.Gizmo.*`
- [x] Builds (Editor, Game Dev, Game Shipping) + scripted Standalone verification (STATE.md #23)
- [ ] Gevor, by mouse: ghost/marker look, click vs hold, Library panel, menus/sliders, hearing the cues, scale gizmo drag
- [ ] Designer: add `UStageItemLibraryPanel` to `WBP_StageCraftHUD` (left side) so PIE has a Library too
- [ ] Follow-ups: gizmo scale snapping, local-space gizmo, audio page in the Preferences panel (ADR 0001 Phase 3)

## Phase 7b: Library redesign, stamping, status bar (requested by Gevor 2026-10-06; ADR 0002 §7, STATE.md #24)
- [x] Stamping: Place mode + ghost stay after each placement; exit only by Esc / P / Library PLACE toggle / Edit menu; verdict re-evaluated after each stamp
- [x] Library panel restyled from `UStageCraftUITheme`: toolbar (title, count, PLACE toggle), search, collapsible categories, themed rows with armed outline
- [x] `UStageToolButton` (never takes keyboard focus) for Library buttons
- [x] Workspace status bar (`UStageStatusBarWidget`): mode chip + hint, timed messages; viewport `AddOnScreenDebugMessage` feedback removed
- [x] Keyboard focus restored to the viewport after every layout change / viewport move (fixes keys going nowhere after Reset / float / dock)
- [x] Tests `StageCraft.UI.LibrarySearch`, `StageCraft.UI.StatusHint`; dev `StageCraft.Edit.Key`, `StageCraft.Workspace.Screenshot`
- [x] Builds + scripted Standalone verification with screenshots (STATE.md #24)
- [ ] Gevor, by mouse: Library look/hover/collapse/search, PLACE toggle, stamping by real clicks, Esc/P on the real keyboard, status bar messages
- [ ] Designer: add `UStageStatusBarWidget` (and the Library) to `WBP_StageCraftHUD` so PIE gets the status bar too
- [ ] Follow-ups: item thumbnails (icons are empty in the test catalog, rows show initials), lock badge on locked Library items

## Phase 8: Undo/redo and object snapping (requested by Gevor 2026-10-06; design: `Docs/ADR/0003-undo-redo-and-object-snapping.md`, STATE.md #25)
- [x] Command history: `IStageEditCommand` + Place / Delete / Transform commands, `FStageCommandHistory` (depth 100), `UStageEditHistorySubsystem` (per world), `UStageEditHistoryComponent` (controller)
- [x] Stable item ids + SaveGame snapshots; undo of delete restores through `USpawnSystemComponent::RestoreItem` (placement rules apply)
- [x] Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z (Enhanced Input chords), Edit menu History section, status bar "Undo: ..." messages
- [x] Object snapping (`StageSnapMath`, `UStageSnappingComponent`): placement (X/Y) and gizmo Move (dragged axis), magenta guides, Snap cue, Edit > Snap to Items
- [x] Tests `StageCraft.History.Stack`, `StageCraft.History.ItemCommands`, `StageCraft.Snap.Math`; scripted Standalone runs (STATE.md #25)
- [ ] Gevor, by mouse/keyboard: shortcuts on the real keyboard (and not while typing in a field), mouse gizmo drag snapping + guide, Edit menu entries, status bar messages, Snap cue
- [ ] Follow-ups: hold-to-bypass snap key, placement snapping for Blueprint-only visuals

## Phase 9 — Multi-selection, Clear Stage, scene files, renders (STATE.md #26, ADR 0004)
- [x] Selection set with Ctrl+Click toggle, Select All, group gizmo and numeric transforms, batch delete as one undo step
- [x] Clear Stage with confirmation submenu, undoable
- [x] Scene save / load / delete (async, validated JSON), File menu
- [x] Render subsystem + Render panel (presets, AA, post, watermark), Render menu, status bar
- [x] Editor / Game / Shipping builds clean; 20/20 automation; scripted Standalone runs R26_Run1-6
- [ ] Manual verification (Gevor): STATE.md #26 "Not verified" list
- [ ] Render banding in wide gradients: compare with viewport at the same framing; HDR capture + dithered quantisation
- [ ] Render cancel button; group edit of non-transform parameters (cue list saved with scenes since STATE.md #38)

## Phase 10 — Spans, Outliner, Bill of Materials (STATE.md #27, ADR 0005)
- [x] Span data (whole / stretch fit, segment + joint parts, caps), pure span math, instanced geometry component, span actor (Length parameter, quantity, no scale)
- [x] Two-click span tool with ghost, polar angle snap, chained runs, Esc steps back; status bar length / segment readout
- [x] Quantity-aware rules: validator + EvaluatePlacement quantity, spawn validates the prepared actor, lengthening checked, shrinking always allowed
- [x] Undoable span length edits (parameter command through the GameMode)
- [x] Visible / Locked item flags (SaveGame, inspector rows); GameMode lock rules; selection-wide transform checks; hidden items unclickable, unsnappable, skipped by Select All
- [x] Outliner panel (disciplines, eye / lock tri-state, filter, group selection, Ctrl add / remove)
- [x] Bill of Materials subsystem (derived cache), panel (tiles + table + subtotals), async atomic CSV export, File > Production menu
- [x] Content: DA_Panel_Outliner, DA_Panel_BillOfMaterials, DA_Span_TrussF34 / Railing / CableRun, span materials
- [x] Editor / Game / Shipping builds clean; 29/29 automation; scripted Standalone runs R27_Run1-4 (two bugs found and fixed)
- [ ] Manual verification (Gevor): STATE.md #27 "Not verified" list
- [ ] Auto-numbered labels for repeated items ("Truss Run 1, 2…"); hide / lock keyboard shortcuts
- [ ] Rigging loads per point and per-phase power distribution (amps) in the BOM
- [ ] Quantity check on span Type swaps; user-defined layers

## Phase 11 — Inspector polish, runtime model import (STATE.md #28, ADR 0006)
- [x] Themed inspector editors (numeric, checkbox, dropdown, text, 22 px fields, X/Y/Z tags, swatch); WBP units column, padding, amber headers
- [x] Runtime import subsystem (Interchange: glTF/GLB, OBJ, FBX where available), queue, validation, Imports.json restore, Imported category
- [x] OS drag and drop on every panel (Slate drop target with hint), IMPORT button + File > Library (IDesktopPlatform, dev-tool builds)
- [x] Library cards: format/size subtitle, clay thumbnails; GameMode EvaluateModelImport
- [x] Editor / Game / Shipping builds clean; 33/33 automation; scripted Standalone runs R28_*
- [ ] Manual verification (Gevor): STATE.md #28 "Not verified" list
- [ ] Remove imported models from the Library; per-import units/axis for OBJ; weight/power for imports
- [ ] Packaged build test of runtime import; repair engine InterchangeAssets material (Kmidden reference)
- [ ] Datasmith scene import (DatasmithRuntime) if needed; native dialog in Shipping

## Phase 12 — Professional lighting, patch sheet, span paths, inspector grid, import/render hardening (STATE.md #30, ADR 0007)
- [x] Unblock the build: 19 plugins from `b8448a5` + UnrealNGGMCP disabled in the `.uproject` (Gevor's choice for the 19; UnrealNGGMCP half-reverted)
- [x] Inspector column grid: label/units fixed columns enforced in C++, ellipsis + tooltips, read-only values aligned with field text, DMX Mode / Channels rows
- [x] Fixtures: CTC, stepped Gobo + rotation, Iris, four blades + rotation, capabilities, default DMX layout, validation, pure DMX mapping
- [x] Projection: `M_StageBeamLightFunction` + eight generated gobos; MID only for fixtures with beam shaping
- [x] Strobe clock in `UShowControlSubsystem` (ticks only while strobing)
- [x] `StagePhotometry` + Photometrics section; fader short names, Shapers group, sideways-scrolling bar
- [x] DMX Patch panel (table + channel map, conflicts, Patch Unpatched); `DA_Panel_Patch`; Default layout tab
- [x] Span paths: path math + tests, actor state + `SpanLength` migration, multi-point tool, close refusal, corner hub, cable sag (undoable, lock-aware)
- [x] Import: Win32 `IFileOpenDialog` in Shipping; Datasmith refusal
- [x] Render: self-registering editor helpers; banding A/B (HDR rejected, cause = fog slicing without temporal AA; no change)
- [x] Editor / Game / Shipping builds clean; 37/37 automation; scripted Standalone runs R30_Run1–8
- [ ] Manual verification (Gevor): STATE.md #30 "Not verified" list
- [ ] Re-enable plugins one by one once they compile with StageCraft (`PlacementGizmo` enum rename; UnrealNGGMCP pick one version)
- [ ] Haze render banding in Off/FXAA: force temporal AA or finer fog Z for haze renders (measure first)
- [x] Undo for attribute and patch edits (patch edits undoable since STATE.md #46; fixture looks through the programmer; every other item parameter since STATE.md #112)
- [x] Cue list saved with scenes (scene format v3, STATE.md #38; stale box ticked in #112)

## Milestone audit (STATE.md #31, 2026-10-19)
- [x] Audit every Tick / timer / polling path; gobo, iris and shutter MID updates only on attribute writes; patch sheet and faders push-only
- [x] Encoder: per-frame NativeTick replaced by a self-stopping Slate active timer (`DisableNativeTick`)
- [x] Span Info Weight / Power = spec x quantity, live on length / undo
- [x] Photometrics: "No surface" instead of 0.0 m / 0.0 lx when the beam hits nothing
- [x] Fader / encoder names: real ellipsis (left-justified text in a centred slot); audio "Polarity" short name
- [x] `bUsedWithInstancedStaticMeshes` on span and ghost materials (`fix_instanced_material_usage.py`)
- [x] Shipping unity fix: `WindowsHWrapper.h` before COM headers in `StageFileDialog.cpp`
- [x] Editor / Game / Shipping (full unity) builds clean; 37/37 automation; scripted runs R31_Run1-4 with screenshots
- [ ] Manual verification (Gevor): STATE.md #31 "Not verified" list
- [ ] BOM: current (A) at a configured supply voltage and per-phase distribution; rigging point loads

## Phase 13 — Viewport toolbar, ortho projections, view modes, global grid snap (STATE.md #32, ADR 0008)
- [x] Types + pure math: `EStageViewProjection`, `EStageViewMode`, `StageViewMath` (rotations, ortho fit/zoom, screen-scale distance, grid lines, snap presets), `StagePlacementMath::WithGlobalGrid`; tests
- [x] Settings: grid snap, angle snap, grid visibility (sanitised to presets)
- [x] `UStageSnappingComponent`: grid/angle snap + `OnSnapSettingsChanged`; controller pushes to gizmo, placement and span tools
- [x] Gizmo: absolute grid alignment on moves; ortho-aware screen scale (gizmo + snap guides)
- [x] Camera pawn fixed view (exact axis rotation, planar motion)
- [x] `UStageCraftGameViewportClient::ApplyStageViewMode` (Lit / Unlit / Lines)
- [x] `UStageLineViewCameraModifier` + `M_StageLineView` (content script)
- [x] `AStageGridActor` (line batch, no tick, render helper)
- [x] `UStageViewportComponent`: projection switch, ortho pan/zoom, view mode, grid; controller input routing (RMB pan, wheel zoom in ortho)
- [x] Render capture follows projection
- [x] `UStageViewportToolbar` + shell callback in the viewport tab
- [x] Dev console `StageCraft.View.*`, `StageCraft.Snap.*`
- [x] Builds (Editor / Game / Shipping full unity), automation, scripted runs with screenshots
- [x] STATE.md #32
- [x] Toolbar layout revision (STATE.md #33): grid and angle snap as one-click segments beside LIT / UNLIT / LINES / GRID, gizmo segment last
- [x] View menu (Unreal-style dropdown: Lit, Unlit, Wireframe / CAD Lines, Lighting Only, Detail Lighting, Reflections, Show > Grid) and toggling snap segments (STATE.md #34)
- [ ] Manual verification (Gevor): View menu open/pick/close by mouse, snap and angle toggles by mouse (STATE.md #34)
- [x] Toolbar sections with visible dividers (projection | view | grid snap | angle snap | gizmo) (STATE.md #35)
- [x] Outdoor environment: Sky Creator backend, Environment panel (sky on/off, weather presets, time, sun height/direction, clouds, rain, snow, fog) (STATE.md #35, ADR 0009)
- [ ] Manual verification (Gevor): Environment panel sliders and presets by mouse (STATE.md #35)
- [x] Packaged build: Sky Creator assets cooked, sky renders; measure sky GPU time / VRAM (ADR 0009 §7) — STATE.md #37
- [x] Save environment settings with scenes (scene format v2) — STATE.md #37
- [ ] Fix invisible 1 px header lines in code-built panels with `StageCraftWidgetStyle::MakeLine` (ADR 0009 E7)
- [ ] Manual verification (Gevor): STATE.md #32 "Not verified" list (toolbar clicks, right-drag pan, wheel zoom, WASD in ortho, packaged Unlit / Lines)
- [ ] Grid fade with distance in perspective (batched lines cannot fade; would need a line material or a mesh grid)

## Audit follow-ups (STATE.md #36, Docs/PROJECT_AUDIT.md)
- [x] PROJECT_AUDIT.md + CURRENT_SYSTEMS.md; 46/46 automation
- [ ] Review the audit and answer its open questions (Gevor; PROJECT_AUDIT.md §10)
- [ ] Untrack `Config/UserEngine.ini`, rotate the UnrealNGGMCP token; confirm the #29 Anthropic key was rotated (R1)
- [x] Partial scene load stays dirty, does not silently drop items on re-save; load waits for pending imports (R2) — STATE.md #40 (stale box, re-checked in #103: loads are refused with ImportsPending while models or fixture types load)
- [x] Undo/redo transforms checked by the GameMode (lock) (R3) — STATE.md #37
- [x] Coalesce inspector spin-box drags into one undo step (R4) — STATE.md #37
- [x] Quit prompt when dirty; timed autosave (R5) — STATE.md #37
- [x] Sanitise restored SaveGame state: fixture attributes, patch, loudspeaker gain/delay (R6) — STATE.md #40 (stale box; #103 re-checked the state added since: home look, gel, patch options, decks, stairs, audience, curved truss, MVR origin)
- [x] Move a corrupt Imports.json aside instead of overwriting it (R8) — STATE.md #40 (stale box); #103 extends it to the fixture library index and the marketplace publish record
- [ ] World-based tests: GameMode rules, request bridge, selection, ApplyDocument, patch conflicts, cues, economy (R11)
- [ ] Docs: Rules.md subsystem table + foreign RunEditor/DamenTools8/UnrealClaude sections; ADR 0001 §3; stale todo boxes; Content/Python setup script (R12)

## Phase 14 — Edit rules on undo/redo, one-step drags, autosave + exit prompt, scene format v2 (STATE.md #37, ADR 0010)
- [x] `StageTransformRules::IsSaneTransform` (finite, |location| <= 10 km, non-degenerate rotation); scene store uses the same limit; tests
- [x] GameMode `EvaluateTransformChange` (every changed part through `EvaluateParameterChange`: lock, scale support, ownership)
- [x] History: `TransformValidator` on `UStageEditHistoryComponent`; undo/redo transforms refused for locked items; insane targets dropped; bound by the controller
- [x] Group edits: per-follower sanity check in `FollowLeader`; batch undo/redo checks every item (all-or-nothing rollback)
- [x] History transactions (`BeginTransaction` / `EndTransaction`): edits recorded in between merge into ONE step (first "before" per item / parameter)
- [x] Inspector rows: spin-box slider drag = one transaction (control widget interaction start/finish → view → controller); closed on destroy, re-inspect, undo/redo
- [x] Scene format v2: `environment` object; v1 files migrate (default environment); v3+ refused; environment sanitised; tests
- [x] Environment edits mark the scene dirty (session binds `OnEnvironmentChanged`); load applies the environment before MarkClean
- [x] Autosave: while dirty, every N s to `Saved/StageCraft/Scenes/Autosave/<Scene>.json`; deleted after a real save or Discard; File > Recover Autosave (stays dirty)
- [x] Exit prompt: closing the main window with unsaved changes shows Save / Don't Save / Cancel in the workspace; Save waits for the write, then quits
- [x] World tests: locked undo/redo (single + group), transaction coalescing; scene v1→v2 migration
- [x] Builds: Editor Development, Game Development, Game Shipping; automation
- [x] Package (Development + Shipping): Sky Creator assets cooked, no missing-asset errors; packaged run with sky on; GPU frame time and VRAM measured sky off / on
- [x] ADR 0010; STATE.md #37
- [x] Manual verification (Gevor, reported 2026-10-21): one undo step per inspector spin-box drag (Location / Rotation / Scale, span Length / Sag); exit prompt buttons and name field by mouse; File > Recover Autosave (STATE.md #37)
- [ ] Measure the sky on a machine without a second editor open (STATE.md #37 numbers were taken with the Kmidden editor sharing the GPU)

## Phase 15 — Cue list panel, cues in scenes (v3), patch sheet PDF + CSV (requested by Gevor 2026-10-21; STATE.md #38, ADR 0011)
- [x] `StageCueRules`: number range 0.001..9999.999 (thousandths, double precision), fade 0..600 s, label 256, list repair; tests
- [x] Show control: Store returns false for bad numbers, UpdateCue, Back, FindCue, ReplaceCues (undo keeps playback)
- [x] GameMode `EvaluateCueRequest`; controller RequestStoreCue / UpdateCue / DeleteCue / GoToCue / CueGo / CueBack / SetControlSource
- [x] Undo: `FStageCueListCommand` (whole-list snapshots) through `IStageItemEditor::SetCueList`; cue edits close an open drag first
- [x] Cue edits mark the stage dirty; scene format v3 `cues` (v1/v2 migrate with none; damaged entries dropped and counted); tests
- [x] Cue panel (`UStageCuePanel`, `DA_Panel_Cues`), default layout tab, File > Production > Cue List...
- [x] Patch sheet: `FStagePdfDocument`, `StagePatchSheet` (PDF + CSV), `UStagePatchSheetSubsystem`, File > Production entry, Patch panel EXPORT PDF, status bar; tests
- [x] Builds: Editor / Game Development / Game Shipping; 54/54 automation; scripted runs R38_Run1-4 (cue ops, refusals, undo, save/load v3, playback on fixtures, PDF checked)
- [ ] Manual verification (Gevor): Cue panel by mouse (GO/BACK, STORE/RE-RECORD, inline label/fade, GO TO, DELETE, source segment), File > Production entries, EXPORT PDF, print the PDF (STATE.md #38)
- [x] GO keyboard shortcut (Ctrl+Enter GO, Ctrl+Backspace BACK, rebindable; StageKeyBindings), tracking cues and follow/wait times (F3a, STATE.md #61) (box found stale in #113)
- [x] Cue timeline view: LIST / TIMELINE in the Cue panel, one bar per cue by sequence, Wait cut-offs marked; `StageCueTimeline::Build` checked against playback (STATE.md #128, ADR 0026 §2.1)
- [ ] Timeline follow-ups: drag bars to edit times, a moving playhead, played length rather than configured length (needs the starting look), effect timing
- [ ] Manual check (Gevor): Cue panel TIMELINE by mouse, bar tooltips, switching back to LIST (STATE.md #128)
- [x] Packaged build check with the new panel asset (#39: DA_Panel_Cues in the Shipping and Development containers)
- [ ] PDF: embedded Unicode font if non-Latin labels matter

## Phase 16 — Production reports (BOM PDF, cable schedule and power plan), fixture benchmark, Shipping validation (requested by Gevor 2026-10-21; STATE.md #39, ADR 0012)
- [x] `FStageReportPdfComposer`: flowing A4 report layout (title block and "Page n of m" on every page, headings kept with their table, header rows repeated after page breaks); `FStagePdfDocument::SetCurrentPage`; tests
- [x] Bill of materials as PDF + CSV (both or neither, `StageReportFiles::WritePdfAndCsv`); BOM panel EXPORT PDF, File > Production; tests
- [x] Cable schedule and power plan: `StageCableSchedule` (balanced phases and circuits, overloads, power home-runs, DMX chains with stock lengths, warnings), `UStagePowerDistributionSettings` (Project Settings), `UStageCableScheduleSubsystem`, File > Production, `StageCraft.Report.ExportCables`; tests
- [x] Fixture benchmark `StageCraft.Bench.Fixtures` (Development only) + `Scripts/Bench/RunFixtureBench.ps1`; `StageFrameStats` tested; the user's show is restored afterwards
- [x] Measured and fixed: light function only while the beam is shaped, batched light rebuild for moving heads, no navigation updates, one pivot update, only driven outputs, fades write only changing attributes; world tests Lighting.BeamShapingOnDemand / PanTiltTransform / FadeChangedOnly
- [x] Builds: Editor, Game Shipping (0 warnings); 63/63 automation; Shipping and Development packages (cook 0 warnings, Sky Creator 259 assets, dev commands absent from Shipping, Shipping starts and closes cleanly); exports run in the packaged Development build
- [ ] Manual verification (Gevor): File > Production > Export Bill of Materials / Export Cable Schedule & Power, BOM panel EXPORT PDF, print both PDFs; watch a crossfade of moving heads for flicker (lights are rebuilt while moving); gobo/iris/blade looks still project
- [ ] 500 fixtures crossfading at once is render-thread bound (27–33 ms): fewer light updates per frame (DMX-rate updates for distant fixtures) or engine changes
- [ ] Batch the per-attribute `OnParameterChanged` broadcasts during fades (about 2 ms at 200 fixtures)
- [ ] Startup model re-import blocks the game thread for tens of seconds (audit R2); VSM "One Pass Projection max lights overflow" from about 50 overlapping spot lights
- [ ] Cable schedule: saved circuit assignment (scene v4), power cable lengths once the distro has a position; patch sheet onto the composer

## Phase 17 — Preferences and key bindings, audit risks R2/R6/R8 (requested by Gevor 2026-10-21; STATE.md #40, ADR 0013)
- [x] Key map model `FStageKeyBindings` (24 commands, two slots, exact chords, conflict rules, fly keys may share a command key); saved as overrides in GameUserSettings.ini; tests
- [x] `UStageInputPreferencesSubsystem` (first ULocalPlayerSubsystem): key map, look sensitivity, invert look; single writer, OnInputPreferencesChanged
- [x] Controller: keyboard commands looked up on key press (viewport key state for modifiers), fly mapping rebuilt from the key map, look preferences applied; per-shortcut input actions and chord machinery removed
- [x] Menus and status bar hints name the user's keys; Edit > Preferences...; `UStagePreferencesPanel` + `DA_Panel_Preferences` (camera, viewport, audio, shortcuts with capture/clear/reset)
- [x] R2: unplaced items kept and saved back, partial load stays unsaved, damaged-entry backup (.bak), loads refused while imports run (ImportsPending)
- [x] R6: restored state sanitized (fixture attributes/patch/ID, audio gain/delay/splay, label, span path), repairs counted; no package loads from saved state
- [x] Found by the R6 test: the DMX patch was never saved (FStageDMXPatch fields not SaveGame) — fixed
- [x] R8: damaged Imports.json moved to .bak, unreadable list never overwritten; `StageAtomicFile` flushes before renaming (all saves, reports, renders)
- [x] Builds: Editor, Game Shipping (0 warnings); 69/69 automation; scripted runs R40_RunA–D
- [ ] Manual verification (Gevor): Preferences panel by mouse (click a shortcut, press keys, CLEAR, RESET, RESET ALL, refusal messages, look speed/invert while flying); Edit menu labels after a rebind; real keyboard Ctrl+Z/Ctrl+Shift+Z; File > Open of a scene with a missing imported model
- [ ] Unplaced items: show them somewhere (Outliner group) and allow discarding them; Clear Stage keeps them today
- [ ] Mouse buttons are not remappable (viewport capture depends on them)

## Phase 18 — Shopping & cable assembly list (requested by Gevor 2026-10-21; STATE.md #41, ADR 0014)
- [x] Pure model `StageShoppingList`: rules sanitizing, route = horizontal + vertical, stock assembly with safety margin (joined runs), rigging classification, clamps by weight, bonds by rating; tests
- [x] Cable schedule: every power and DMX run measured from the distros / DMX node (automatic centre on the floor, or fixed in Project Settings); circuits assigned to distros by outputs and feed; the shopping list built with the plan
- [x] `UStageCablingSettings` (Project Settings › StageCraft Cabling & Rigging): margin, stock lengths, cable names, positions, distro outputs/feed, rigging height, kg per clamp, bond ratings
- [x] "Shopping & assembly list" and "Distros" sections in the cable schedule PDF and CSV; menu entry renamed
- [x] Builds: Editor, Game Shipping (0 warnings); 71/71 automation; scripted export of "R38 Cues"
- [ ] Manual verification (Gevor): File > Production > Export Cable Schedule, Power & Shopping List on a rigged stage; Project Settings page; quantities against a real rental pick list
- [ ] Placeable distro / DMX node items to replace the automatic positions; per-distro placement near its loads
- [ ] Not modelled yet: TRUE1 daisy-chains, truss/speaker rigging hardware, mains feed cables, spares

## Phase 19 — Sketch to Stage: 2D drawing window and 3D generation (requested by Gevor 2026-10-21; STATE.md #42, ADR 0015)
- [x] Pure models: `StageSketchMath` (stabiliser, RDP simplification, grid snap, closing, stroke/settings sanitizing), `StageDeckMath` (simple polygons, ear clipping, extruded deck mesh with engine-checked winding, panel count), `StageSketchGenerator::BuildPlan` (decks, truss snapped to whole sections, fixtures hung / on decks / on the floor, warnings); tests
- [x] `UStageDeckData` + `AStageDeckActor` (procedural deck/riser of any simple outline; SaveGame outline + height, sanitized on restore; Height an undoable shape parameter; quantity = rental panels); `DA_Deck_Riser`, `M_DeckSurface`, `M_DeckSkirt`
- [x] `UStageSketchSubsystem` (world): sketch document, settings, chosen catalog items, plan, one generation in flight with streamed item bundles
- [x] `StageSketchBuilder::Execute` (all or nothing through the spawn system) + `AModularPlayerController::RequestGenerateFromSketch` + `UStageEditHistoryComponent::RecordPlacements` (one undo step)
- [x] Sketch window `UStageSketchCanvasWidget` + canvas `UStageSketchSurfaceWidget` (freehand, stage shape, truss line, fixture, erase; undo stroke, clear, frame; heights, grid, snap, smoothing, item choice; live plan summary); `DA_Panel_Sketch`; Edit › Sketch to Stage..., Window menu, toolbar SKETCH
- [x] Builds: Editor, Game Development, Game Shipping (0 warnings in project code); 75/75 automation; scripted runs R42
- [ ] Manual verification (Gevor): draw with the real mouse (freehand drag, shape clicks, double-click/Enter, Backspace/Esc, erase, wheel zoom, right-drag pan), GENERATE 3D, Ctrl+Z / Ctrl+Shift+Z of a generation, deck Height in the inspector, placing DA_Deck_Riser from the Library, saving and loading a scene with decks
- [x] Sketch saved with scenes (format v13: strokes, settings, chosen items; STATE.md #113, ADR 0015 §5)
- [ ] No 3D preview of the plan; truss legs level at one height, no towers / motors / ground supports generated
- [ ] Deck outline cannot be edited after generating (redraw it); no deck legs / stairs / handrails

## Phase 20 — AI Assistant: chat panel and natural-language commands (requested by Gevor 2026-10-21; STATE.md #43, ADR 0016)
- [x] Command model `FStageAICommand` (closed set of intents) + local grammar `StageAICommandParser` (questions, fixtures, cues, weather, time, sky, exports, undo/redo; destructive operations explained, not run); fixture matching and row layout; tests
- [x] Trust boundary `StageAICommandSchema`: validation of every command, the strict `stage_command` tool, Messages API body and response parsing; tests
- [x] Optional online model `UStageClaudeAssistantBackend` (raw HTTP, key from ANTHROPIC_API_KEY, off by default in Project Settings › StageCraft AI Assistant; falls back to the local parser)
- [x] `UStageAICommandSubsystem` (world): conversation, one prompt in flight, read-only answers (CaptureScene), asset streaming for added fixtures
- [x] `StageAICommandRunner` + controller `RequestAssistantPrompt`, `RequestBuildPlan` (shared with the Sketch window), `RequestSetEnvironment` + `FStageEnvironmentCommand` (assistant weather/time/sky changes are undoable), `RunCapturingRejections`
- [x] Panel `UStageAIAssistantWidget` + `DA_Panel_Assistant` (pop-up 560 × 720); Edit › Assistant › AI Assistant..., Window menu, toolbar ASSIST
- [ ] Manual verification (Gevor): type in the panel (Enter, SEND, chips, CLEAR), add fixtures and Ctrl+Z them, store/play cues, weather and time with Ctrl+Z, exports, the online model with a real API key
- [ ] Follow-ups: export completion reported in the chat (done in #115); several commands in one prompt (done in H4, #75); hanging added fixtures on truss (done in #117); Environment panel edits undoable (done in #116); conversation saved with scenes (done in #120); more languages

## Phase 21 — Armenian & English assistant, voice prompts, photo / scan import for Sketch to Stage (requested by Gevor 2026-10-22; STATE.md #44, ADR 0017)
Decisions (Gevor, 2026-10-22): voice via OpenAI transcription (off by default, OPENAI_API_KEY); an offline Armenian grammar plus Armenian replies; photo import = a local edge pipeline, with an optional Claude vision reading, landing as editable strokes in the Sketch canvas.
- [x] Language: `EStageAILanguage` + script detection; every reply (answers, runner, subsystem) in the prompt's language; the command carries its reply language
- [x] Offline Armenian: `StageAIArmenian` lexicon (stems → the English grammar's words, numbers, «» labels, question marks) feeding `StageAICommandParser::Parse`; tests with real Armenian phrases
- [x] Online: system prompt + `reply_language` tool field, so Claude handles free Armenian, English and transliterated Armenian
- [x] Font: Noto Sans Armenian (OFL) as an Armenian sub-font of the UI's composite font (`StageCraftWidgetStyle::MakeFont`), staged with RuntimeDependencies
- [x] Voice: `UStageVoiceInputComponent` on the controller (Idle / Recording / Transcribing; mic through AudioCaptureCore; max-length timer; no tick) + `UStageSpeechToTextBackend` / `UStageOpenAITranscriptionBackend` (multipart WAV, 16 kHz mono); pure WAV/resample/multipart/response code with tests; MIC button in the assistant panel; transcript fills the prompt field
- [x] Photo import: `StageSketchImageTrace` (decode PNG/JPEG, downscale, adaptive threshold, speckle removal, enclosed regions → deck outlines, Zhang–Suen skeleton → truss polylines, blobs → fixtures, pixel → plan cm), run off the game thread; `UStageSketchSubsystem::ImportImage` + reference photo under the canvas; optional Claude vision reading (strict `sketch_plan` tool); IMPORT PHOTO / photo width / SHOW PHOTO in the Sketch window; tests on synthetic images
- [x] Builds: Editor, Game Development, Game Shipping (0 warnings); all automation; scripted runs
- [ ] Manual verification (Gevor): Armenian typing and replies; MIC with a real microphone and key; importing a real photo of a hand drawing
- [ ] Not verified on this machine: the online model with a real key (Armenian through Claude, photo reading by Claude), a real recording through OpenAI
- [ ] Follow-ups: EXIF rotation of phone photos, perspective correction, re-scaling an import after the fact, Armenian in PDF exports (WinAnsi only), Armenian names in the catalog

## Phase 22 — UE viewport navigation, frame-time budget, collapsible toolbar, assistant edits (delete / move / replace), procedural shapes (requested by Gevor 2026-10-22; STATE.md #45, ADR 0018)
Decisions (Gevor, 2026-10-22): close the 500-fixture crossfade gap with a fixture shadow budget (the most important N fixtures cast shadows, set in Project Settings) plus CPU fixes, measured with the benchmark; curved truss as a procedural arc truss item (real curve, chords and bracing generated); stairs as a procedural stairs item.
- [x] Toolbar: collapse / expand toggle on the viewport toolbar, remembered in the user settings
- [x] Camera: Unreal Editor mouse controls (LMB drag fly/yaw, LMB+RMB pan/up-down, MMB pan, Alt+LMB orbit, Alt+RMB dolly, Alt+MMB pan, wheel dolly, RMB+wheel speed, F focus; one continuous camera speed as in UE 5.8, not the old 1-8 levels), Q/E down/up; pawn ticks only while moving; gizmo no longer ticks
- [x] Performance: fixture shadow budget (Project Settings › StageCraft Performance, default 64), event-driven re-ranking
- [ ] Performance: benchmark 50/200/500 before and after (needs the KMidden editor closed; the first baseline was invalid)
- [ ] Performance: fewer per-frame broadcasts during fades (not done in #45; only after the benchmark shows it matters)
- [x] Procedural: circular / arc risers (deck outline), `AStageStairsActor` + `UStageStairsData`, `AStageArcTrussActor` + `UStageArcTrussData`; content assets (`DA_Stairs_Stage`, `DA_Truss_Arc_F34`); tests
- [x] Assistant: delete / move / replace of selected or named items (fixtures, decks, truss), build shapes (round riser, stairs, truss arc) in English and Armenian, offline and through Claude (tool fields; online path untested live); undoable; tests
- [x] Builds: Editor, Game Development, Game Shipping (0 warnings); all automation (96/96); scripted run R45_Run1
- [ ] Manual verification (Gevor): mouse feel of every drag, F, toolbar collapse, stairs / curved truss in the inspector, the assistant edits by mouse selection

## Phase 23 — DMX patch subsystem, Art-Net / sACN input (requested by Gevor 2026-10-26; STATE.md #46, ADR 0019)
Decisions (Gevor, 2026-10-26): our own small Art-Net + sACN receiver on the engine's sockets (no DMX Engine plugin); StageCraft universe 1 = Art-Net port-address 0 (0:0:0) and sACN universe 1, offsets in the settings; network input off until switched on, remembered per PC; answer ArtPoll so consoles discover StageCraft.
- [x] Pure patch math `StageDMXPatching` (fit, first free range, conflict sweep, consecutive plan, conflict repair plan); tests
- [x] `UStageDMXPatchSubsystem` (world): patch registry and per-universe index, auto-patch of new fixtures, conflicts, universe usage, patch plans; patch functions moved out of `UShowControlSubsystem`
- [x] Controller `RequestPatchFixtures` (all-or-nothing through the rules, one undo step); single patch edits undoable; GameMode refuses an address the fixture does not fit
- [x] Pure protocol `StageDMXNet` (ArtDmx / ArtPoll / ArtPollReply, E1.31 data packets, multicast groups) + source arbitration (sACN priority, 2.5 s timeout, sequence, stream terminated); tests
- [x] Receiver: `FStageDMXNetworkReceiver` (FUdpSocketReceiver threads, coalesced hand-off to the game thread, no tick), `UStageNetworkDMXBridge`, `UStageDMXNetworkSubsystem` (state, status, sACN multicast joins follow the patch); settings in the user settings; loopback test
- [x] `UShowControlSubsystem::ReceiveDMXUniverse` decodes only fixtures of that universe whose channels changed
- [x] Patch panel: DMX IN switch + status, universe usage, AUTO PATCH, FIX CONFLICTS, PATCH SELECTION AT U.AAA
- [x] Console: `StageCraft.DMX.Input`, `StageCraft.DMX.Settings`, `StageCraft.DMX.AutoPatch`, `StageCraft.DMX.FixConflicts`, `StageCraft.DMX.SendTest` (dev only)
- [x] Builds: Editor, Game Development, Game Shipping (0 warnings); all automation (108/108); scripted runs R46_Run1-4 with loopback Art-Net and sACN
- [ ] Manual verification (Gevor): a real console or a visualiser sending Art-Net / sACN on the LAN, the Windows firewall prompt, ArtPoll discovery

## Phase 24 — Viewport camera parity with the UE editor (requested by Gevor 2026-10-27; STATE.md #47, ADR 0018 §2.6)
- [x] Measure with a real Slate drag (`StageCraft.View.MouseDrag`): every drag ran at 7 % (Mouse2D sensitivity 0.07); Y direction already the editor default
- [x] Mouse2D / MouseX / MouseY sensitivity 1 in `Config/DefaultInput.ini` + guard test `StageCraft.Camera.InputConfig`
- [x] Alt+RMB dolly as in the editor (X − Y: up = away)
- [x] Pawn: look, drags, wheel and orbit applied at once (no easing); control rotation the single source; the editor's flight integrator; tick only while flying or gliding
- [x] Builds: Editor, Game Development, Game Shipping (0 warnings); all automation (109/109); scripted runs R47_Drag1-3, R47_Fly
- [ ] Manual verification (Gevor): mouse feel of every drag and of WASDQE flight; name any gesture that still feels inverted

## Phase 25 — Thin-geometry crawl and shadow budget stability (requested by Gevor 2026-10-30; STATE.md #48)
Decisions (Gevor, 2026-10-30): the symptom is thin geometry crawling during camera moves; fix the causes at a measured cost; rendering first, assistant second (#49).
- [x] Baseline in-engine: `StageCraft.View.MeasureStability` (rendered resolution, AA settings, GPU ms, per-pixel luma deviation + heat map); no Python on this PC, so no `MeasureCrawl.py`
- [x] Root cause found: the 1-pixel line-batch reference grid toggled under TSR jitter (7.0 % unstable pixels; 0.24 % without it)
- [x] Grid rebuilt as one translucent quad with `M_StageGrid` (analytic anti-aliased lines, density fade, exposure-independent colour): 0.14-0.30 %
- [x] Dropped after measuring: `r.TSR.ThinGeometryDetection` (no effect), native screen percentage and its preference (no stability gain, +25 % GPU), AA pin (already 3)
- [x] Shadow budget minimum hold (1 s) + `StageCraft.Show.ShadowBudgetHold` test
- [x] Fixture bench 50/200/500 (Kmidden open: regression check only); builds Editor/Game/Shipping 0 warnings; automation 110/110
- [ ] Manual verification (Gevor): truss / stairs / cables while orbiting and flying

## Phase 26 — Offline-first assistant: knowledge base, multi-step, memory (requested by Gevor 2026-10-30; next free STATE.md entry, ADR 0022)
Decisions (Gevor, 2026-10-30): the free offline engine is the full default; Claude (ANTHROPIC_API_KEY) only extends it.
Gevor's fixture-suite request took #49 (Phase 27) and the marketplace took #50 / ADR 0021 (Phase 28); this phase follows them unchanged.
- [x] Feature knowledge base (DataTable + CSV, English and Armenian), `StageAIFeatureSearch`, `how_to` / `where_is` / `open_panel` (superseded and built in H1, STATE.md #72: StageKnowledge index from the code's tables and help articles; box found stale in #102)
- [x] Reply action buttons; open and flash panels (SHOW ME / OPEN PANEL and the anchor pulse, H1, STATE.md #72; box found stale in #102)
- [x] Multi-step prompts (splitter, queued plan, stop on first refusal) — Phase H4, STATE.md #75
- [x] Conversation memory (last affected items, repeat with replaced slots) — Phase H4, STATE.md #75
- [x] New actions: selection, cue update/delete, BOM answers, export completion in chat (fixture parameters: done in #49 as set_fixture; cue update/delete in #74, selection in #75; BOM answers in #114 (bill_of_materials, rental units in counts); export completion in chat in #115)
- [ ] Claude schema: new intents + steps; knowledge base in the system prompt
- [ ] Tests (corpus EN/HY); builds 0 warnings; scripted runs
- [ ] Manual verification (Gevor)

## Phase 27 — Professional fixture suite (requested by Gevor 2026-10-30; STATE.md #49, ADR 0020)
Decisions (Gevor, 2026-10-30): per-cell pixel bars (cues and DMX); catalog dimensions per model (per-placement: beam and accessories); assistant fixture commands now.
- [x] Data model: new kinds, RGBA/RGBWA, emitters, CTO, colour wheel, static gobo wheel, gobo spin, prisms, frost, field angle, barndoors (`EStageBeamShaper`, migrated), cells, body, dimensions
- [x] Cell attributes as registered tags (`StageFixtureCells`), DMX blocks per cell
- [x] `StageColorScience` (additive, subtractive, CTO, filters, brightest match) and photometric field angle / frost / prism
- [x] Gel library: CSV → `DT_StageGels`, `FStageGelLibrary` lookup, `UStageLightingSettings`
- [x] Actor: beam mix and intensity, cones, frost, prism, spin clocks, lens / cell glow, body sizes, gel picker, cell rows, Fixture section
- [x] Light function v2, emitter material, eleven library fixtures (`Scripts/Content/create_fixture_library_content.py`)
- [x] Assistant `set_fixture` (EN/HY, Claude schema), runner through RequestParameterChange
- [x] Tests (117/117); Editor / Game / Shipping builds; scripted visual run; fixture bench
- [ ] Manual verification (Gevor): library, inspector rows, gel picker, cells, prism/gobo spin, assistant fixture commands

## Phase 28 — Community marketplace and cloud showcase (requested by Gevor 2026-11-01; STATE.md #50, ADR 0021)
Decisions (Gevor, 2026-11-01): backend seam + local community-folder backend (HTTP backend once a server API exists); credits only, real money modelled but refused without an authoritative server; phased A/B/C.
### Phase A — package format, backend, subsystem, listing purchases (STATE.md #50)
- [x] ADR 0021
- [x] `.stage` container (`StagePackage`): MNFT/SCEN/THMB sections, zlib, SHA-1, caps, untrusted-input checks
- [x] `StageMarketplaceRules`: query filter/sort/page, ownership, listing-purchase validation, import scene names
- [x] `UStageMarketplaceBackend` seam + `UStageLocalMarketplaceBackend` (`FStageLocalMarketplaceStore`, one pipe, downloads.json)
- [x] `UStageMarketplaceSubsystem`: query, acquire (buy -> download -> verify -> scene), publish a saved scene
- [x] Economy: `RequestListingPurchase` (offer snapshot, `ServerRequired`), profile `OwnedListings` (old saves hash unchanged)
- [x] `StageCraft.Marketplace.*` dev console commands
- [x] Tests; Editor / Game / Shipping builds; scripted runtime run
- [ ] Manual verification (Gevor)
### Phase B — Marketplace panel and read-only 3D preview (STATE.md #51, ADR 0021 §12)
- [x] ADR 0021 §12 addendum (UMG panel, render-target preview, ratings deferred, paid listings previewable)
- [x] Controller requests `RequestMarketplaceAcquire` / `RequestMarketplacePublish` (refusals on `OnRequestRejected`)
- [x] Floating Marketplace panel: search, kind and price chips, category, sort, 24 cards per page, details, Get/Buy/Open (discard confirm)
- [x] Publish page: saved scene, title, description, tags, kind, category, credit price
- [x] Read-only preview: `FPreviewScene` (GamePreview) + scene capture, render on change only; `RequestPreview` verified like an import
- [x] Tests (PreviewIsolation); Editor / Game / Shipping builds; scripted runs with screenshots
- [ ] Manual verification (Gevor): orbit/zoom, typing, publish page, OPEN IN STAGE + discard confirm
- [ ] Follow-ups: preview grain (cause unknown), card thumbnails captured at publish, cue preview
### Phase C — Assistant marketplace navigator (STATE.md #52, ADR 0021 §13)
- [x] ADR 0021 §13 addendum (references resolved by the conversation, local confirmation, async waits, panel follows the answered query; no `OpenImported`)
- [x] Intents `SearchMarketplace`, `ListingDetails`, `PreviewListing`, `AcquireListing` (EN/HY grammar + Claude schema)
- [x] Explicit confirmation turn before any purchase, read locally (`ParseConfirmation`), never by the online model
- [x] `FStageMarketplaceQuery::MaxCredits` and the shared `BrowsePageSize`; panel adopts the marketplace's answered query
- [x] Tests (Marketplace.Grammar / Confirmation / References / Schema / Answers, Query max credits); Editor / Game / Shipping builds; scripted run
- [ ] Manual verification (Gevor): the chat in the Assistant window, the online model's marketplace calls (needs an API key)
- [ ] Follow-ups: "show more" paging from the chat, publishing from the chat
### Follow-ups
- [ ] Merge import of LightingRig / CueList packages (fixture-id remapping)
- [ ] Embed imported models in packages (lift `NotPortable`)
- [ ] HTTP backend + server-side validation, signatures, payouts; real-money listings

## Phase 29 — DCC bridge (requested by Gevor 2026-11-01; STATE.md #53, ADR 0022)
Gevor's brief had four parts: buy-and-send screen, DCC bridge, AI 3D generation, bilingual semantic search. He chose the bridge first; only his own scenes may leave the app; providers pluggable, offline first.
- [x] ADR 0022 (formats, own-stages rule, protocol, trust, ownership, roadmap D2-D5)
- [x] Scene format v4: originListingId set on marketplace import, kept through Save/Save As/autosave; export and publish refuse it
- [x] GLB export of saved scenes in an isolated world (engine GLTFExporter; procedural parts converted to transient static meshes; owned items only)
- [x] Localhost TCP bridge: token in a per-user session file, handshake on the socket thread, outbox + SHA-1, one send at a time
- [x] Controller requests, Send to 3D App panel (File menu), StageFileDialog::SaveFile, dev commands
- [x] Add-ons: Blender (verified headless 4.3), Cinema 4D, 3ds Max, Maya (connect only)
- [x] Tests 135/135; Editor/Game/Shipping builds; scripted run with Blender (R53)
- [ ] Manual verification (Gevor): the panel, Save as .glb, the Blender add-on in a normal Blender session
- [ ] Manual verification (Gevor or a tester with the apps): Cinema 4D, 3ds Max, Maya add-ons
- [ ] D2: USD (.usda) writer + Maya import; export off the game thread for large scenes
- [x] D3: buy-and-send screen (credits, confirmation, target picker) — Phase 30, STATE.md #54
- [ ] D4: bilingual search provider seam, offline synonym/tag expansion first
- [ ] D5: AI generation provider seam + mesh post-processing (needs a provider choice and key)

## Phase 30 — Acquire & Send (D3) and the AI tool seam (requested by Gevor 2026-11-02; STATE.md #54, ADR 0022 §11, ADR 0023)
Gevor's choices: a publisher "allow export" flag (amends ADR 0022 §4); D3 plus an AI tool seam (interface, key vault, offline mock); top-up as a seam with a ServerRequired refusal; no live AI provider yet.
- [x] Manifest v2 `allowExport`; export rights from the library package; exporter asks instead of refusing; republish still refused
- [x] Credential vault (DPAPI per user), UStageAIToolProvider / UStageAIToolSubsystem / mock provider, dev commands
- [x] Top-up seam: commerce backend CanSellCredits / ProcessCreditTopUp, economy RequestCreditTopUp + StageTopUpRules
- [x] UStageAcquireDispatchSubsystem + StageDispatchRules; controller requests
- [x] Acquire dialog over the Marketplace panel (no more one-click buying); publish-page export choice; Services & Keys panel (Window menu)
- [x] Tests 141/141; scripted run with Blender 5.2.2 (R54); Editor/Game/Shipping builds
- [ ] Manual verification (Gevor): the acquire dialog (all rows, GET CREDITS, Esc), the publish choice, Services & Keys key entry
- [ ] Follow-up: getting an owned listing again should reuse the existing scene copy (needs an origin index of saved scenes)
- [ ] Follow-up: a live AI provider (D5); move the assistant's keys into the vault

## Phase 31 — Acquire & Send hardening (D3.1): audit, timeouts, integration tests, game-thread work (requested by Gevor 2026-11-02; STATE.md #55, ADR 0021 §14, ADR 0022 §12, Docs/Audits/2026-11-02-acquire-send-audit.md)
Gevor's choices: automation tests on a harness game instance (not AFunctionalTest); after a backend timeout a late approval is honoured, a late refusal dropped.
- [x] M1 audit fixes: CHECK/top-up status order, LOCTEXT key clash, key wiping (SecureZeroMemory, no typed-key cache), vault size race, order-target progress text, whole-price check, dialog without disk access, close-timer handle, bridge teardown/drain, exporter comments
- [x] M2 timeouts: economy (late approval honoured), marketplace fetch, AI tools, bridge send (config), dispatcher order
- [x] M3 harness (FStageTestGameInstance, StageCraftPaths data root, test commerce backend, test AI tool, event recorder, shared bridge client) + 8 integration tests; Scripts/Tests/RunAutomation.ps1 checks counts and that user data is untouched
- [x] M4 measured: StageCraft.Bench.Export; FStageSceneExportJob (worker IO + hashing, spawn/bake over frames, lean export world); requester-only export callbacks; delivery off the broadcast; preview capture once per frame
- [x] Tests 149/149 with and without a renderer; Editor/Game/Shipping builds
- [ ] Manual verification (Gevor): export from Send to 3D App on a large stage (the panel keeps drawing, "Exporting..." shows), the acquire dialog during a .glb order, Services & Keys SAVE/CHECK
- [ ] Follow-up: GameMode consultation for the marketplace/dispatch/key requests (audit #19; its own ADR)
- [ ] Follow-up: world creation and glTF stay single-frame steps; a reusable export world would remove the first (memory cost while idle)
- [x] #56: StageCraft.Marketplace.FetchTimeout + UStageTestMarketplaceBackend; Editor/Game/Shipping 0 warnings; 150/150 with and without -NullRHI

## Phase 32 - Export completeness, Ctrl+S, Duplicate, marketplace removal (STATE.md #57)
- [x] M1 export: hidden items left out, fixture lights exported, every left-out item counted and named; StageCraft.Bridge.ExportCompleteness
- [x] M2 Save: Ctrl+S / Ctrl+D commands, focus-independent shortcut preprocessor, quick save with name prompt, unsaved mark; StageCraft.Input.ShortcutRouting, StageCraft.Scene.SaveFlow
- [x] M3 Duplicate: DuplicateItem + PrepareAsDuplicate, one undo step; StageCraft.History.Duplicate
- [x] M4 Marketplace: Unpublish (local publish record) and Remove from Library; StageCraft.Marketplace.UnpublishFlow
- [x] Tests 155/155 with and without a renderer; Editor/Game/Shipping 0 warnings
- [ ] Manual verification (Gevor): shortcuts from each kind of panel and in text fields, untitled Ctrl+S prompt, unsaved mark, UNPUBLISH / REMOVE FROM LIBRARY, lights in Blender

## Phase 33 - Branded startup, atmospheres, starter stages (STATE.md #58, ADR 0024)
- [x] M1 startup: SStageBrandedLoader as the engine's loading screen and as the in-app overlay; UStageStartupSubsystem with real catalog progress, failure and timeout; workspace waits for the loading screen (F12); StageCraft.Startup.Readiness
- [x] M2 atmospheres: EStageLightingSource, FStageEnvironmentLook, studio rig with HDRI and flat fallback, blended transitions, four preset assets, Environment panel cards and look sliders, scene format v5; StageCraft.Environment.AtmosphereBlend / AtmospherePresets / StudioWorld
- [x] M3 starter stages: four templates built through Sketch to Stage, LoadTemplate (untitled, fresh ids), camera glide, File > New from Template, welcome screen; StageCraft.Scene.Templates
- [x] M4 measured: StageCraft.Bench.AtmosphereBlend (blend 8.4 ms vs rest 7.6 ms a frame)
- [x] Tests 160/160 with and without a renderer; Editor/Game/Shipping builds
- [ ] Manual verification (Gevor): cold start in a packaged build (loader), welcome cards and Show at startup, atmosphere cards and look sliders by mouse, studio look, beams under Cyberpunk Night
- [ ] Find the existing test that saves GameUserSettings during the suite (its bytes only changed because #58 added a setting)

## Phase 34 - Professional lighting-console layer (requested by Gevor 2026-11-03; STATE.md #59-#63; plan: gap analysis against grandMA3 / MagicQ / Titan / Daslight)
- [x] F1 programmer and mix layer (ADR 0025): UStageProgrammerSubsystem, StageShowMix (home look, cue, programmer, highlight), multi-fixture editing with Fan, groups pool, programmer undo, keys, scene format v6 (STATE.md #59)
- [ ] F1 manual verification (Gevor): Groups panel, FAN and HIGHLIGHT by mouse, a fader drag over several fixtures as one undo step, Go / Back / Clear / Highlight keys from a docked panel
- [x] F2 palettes (ADR 0028): global and per-fixture, references in the programmer and cues, palette pools panel, starter palettes, colour-wheel fixtures by nearest slot, scene format v7 (STATE.md #60)
- [ ] F2 manual verification (Gevor): Palettes panel by mouse (kind tabs, RECORD, RECORD PER FIXTURE, tile apply, rename, UPDATE, DELETE with the "used by" note), Undo after each
- [x] F3a cue timing (delay, In/Out, feature times, Follow/Wait, S-curve) and tracking (Track, Cue Only, Look, Block), Cues panel, format v8 (ADR 0026, STATE.md #61)
- [ ] F3a manual verification (Gevor): Cues panel by mouse (time fields, trigger cycle, BLK, detail line, store modes)
- [x] F3b 10 playbacks (own tracking lists, GO, FLASH, REC, REL), HTP/LTP, Grand Master and Blackout, Playback panel, Lighting Desk layout (ADR 0026, STATE.md #62)
- [ ] F3b manual verification (Gevor): Playback panel by mouse (fader drag, FLASH hold, REC/REL/CLR, GM, BLACKOUT), Ctrl+Shift+B, Layout > Lighting Desk
- [x] F4a effects engine (ADR 0027, STATE.md #63): waveforms (sine, cosine, square, ramps, triangle, random, circle, figure 8) for intensity, position, colour and beam; phase, spread, wings, blocks, direction and size fan; effect layer of the mix; effects in the programmer (undo, Clear, format v9); Effects panel with quick effects, live preview, TAP; Bench.Fixtures Effects=1|2
- [ ] F4a manual verification (Gevor): Effects panel by mouse (quick effect on a selection, slider drags as one undo step each, TAP, STOP / STOP ALL), Window > Effects..., Lighting Desk's Effects tab
- [x] F4b effects in cues and playbacks (ADR 0027 §5, STATE.md #64): effects and stops in cues and playback cues, tracked (Track, Cue Only, Look, Block); fade in and out with the cue timing, morph between cue settings; programmer STOP and EDIT over cue effects; playback effects scaled by the fader; FX column and sources in the panels; scene format v10; Bench.Fixtures Effects=3
- [ ] F4b manual verification (Gevor): Effects panel EDIT and STOP on a cue effect (then Ctrl+Z), STOP ALL over cue effects, the Cues panel FX column and its tooltip, the playback FX marker
- [x] F5 DMX output (Art-Net / sACN), per-fixture invert / swap pan and tilt, fixture schedule CSV import (ADR 0019 §9 §10, STATE.md #65 #66)
  - [x] F5a output settings (per PC, sanitized) and FStageDMXNetworkSender (own thread, newest-frame mailbox, 1 s keep-alive, sACN termination)
  - [x] F5a bridge and network subsystem own input and output; show control renders only dirty universes (no idle tick)
  - [x] F5a RequestSetDMXOutput / settings, Patch panel DMX OUT line, dev console, Bench DMXOut=1
  - [x] F5a tests (OutputSettings, Output loopback, OutputShow), builds, scripted runs R65a/b, benchmark A/B
  - [x] F5b patch options (invert pan / tilt, swap) wire-only, Bool patch parameters with undo, Patch panel toggles, CSV columns
  - [x] F5b schedule import (pure Parse and Plan, import bar, one undo step), tests, runs R66a-d
- [ ] F5 manual verification (Gevor): a visualiser or node receiving DMX OUT (broadcast, multicast, unicast); the DMX OUT line by mouse (mode cycling, IP, PRI, HZ, mute chips); IMPORT CSV through the picker with APPLY / CANCEL and Ctrl+Z; -P / -T / SW toggles with Ctrl+Z
- [ ] DMX follow-ups: ArtPoll discovery of output targets, ArtSync, DMX IN to OUT passthrough / merge, per-universe destinations, schedule rows that create fixtures (mode / type columns), GDTF / MVR import

## Phase 35 - Audio-reactive lighting, assistant v2, realistic stages and crowds (requested by Gevor 2026-11-05; roadmap `Docs/Roadmap/2026-11-05-realism-audio-assistant.md`; STATE.md #67; ADR 0029, ADR 0030 proposed)
- [x] Roadmap and proposed ADRs 0029 (audio analysis, audio-reactive effects) and 0030 (assistant knowledge, live context, diagnostics, tools) (STATE.md #67)
- [ ] Gevor's decisions: approve ADR 0029; approve ADR 0030 (default online model, key policy for a shipped product); crowd and band art source (MetaHuman / Fab / commissioned); performance target (no-regression gate or a named reference scene and GPU)
- [x] G0 spike: WmfMedia MP3/WAV/FLAC in Shipping through a tapped submix; WASAPI loopback prototype; source latencies; AudioSynesthesia onset comparison (STATE.md #68: done in Development and Shipping; results in ADR 0029 §2.1)
- [x] G1 audio sources and analyser: tap ring buffer, analyser thread, pure bands / onsets / tempo / beat phase, UStageAudioReactiveSubsystem, per-PC settings, requests, dev commands, tests (STATE.md #69: done; dev commands are StageCraft.Music.*; packaged-Shipping runtime check and real-music manual check deferred to G2 with the Audio panel)
- [x] G2 audio in effects: FStageEffectAudio (Sync, Modulate, Trigger), scene format v11, Effects panel AUDIO row, audio quick effects, Audio panel, Bench.Fixtures Audio=1 (STATE.md #70: done; panel mouse check, real music and packaged Shipping run by Gevor)
  - [x] G2a FStageEffectAudio data, rules, pure maths (sync target, modulation, trigger step, response smoothing)
  - [x] G2b runner Sync / Modulate / Trigger fed one features snapshot per show tick, only while an effect uses audio
  - [x] G2c scene format v11 (effect "audio" object, written only when not Off)
  - [x] G2d Effects panel AUDIO rows, six audio quick effects, audio markers in running list, Cues and Playback panels
  - [x] G2e Audio panel (source, device, gain, meters, BPM and beat lamp, transport, background toggle)
  - [x] G2f Bench.Fixtures Audio=1, file heard-delay measurement, tests, builds, A/B against a85475f, STATE #70
- [x] G3 flash limiter (3 Hz default), AUDIO master and KILL, Listening indicator, latency offset (STATE.md #71: done; mouse check, real music on every source and packaged Shipping run by Gevor)
  - [x] G3a pure flash gate (rise from below 20 % to above 80 % of the range at most N per second; a refused rise holds the last value; idempotent within a frame) and the strobe cap (shutter limited to N Hz); FlashLimitHz per PC (1-10, default 3)
  - [x] G3b runner: gate composed effect values of audio-driven intensity and shutter attributes per fixture; AUDIO master scales Modulate towards no signal, 0 or KILL makes every audio effect fall back as without music
  - [x] G3c show: AudioMaster and AudioKill (session only, reset per stage), RequestSetAudioMaster / RequestSetAudioKill through the Masters gate, limit pushed from the audio settings
  - [x] G3d analyser heard delay changeable live (no restart on a latency change); Audio panel latency offset per source, flash limit slider with a warning above 3, LISTENING indicator; status bar LISTENING
  - [x] G3e AUDIO fader and KILL in the Playback panel and the Effects panel
  - [x] G3f tests, Bench.Fixtures Audio=1 A/B against 9acfa3c, builds, Shipping scan, scripted run, ADR 0029 §15, STATE #71
- [x] H0 spike: HTTP streaming, prompt-cache hit, latency and cost per model (STATE.md #72: streaming confirmed on the engine's HTTP module against a local mock; SSE parser; the paid per-model run is StageCraft.Assistant.Spike Model=all for Gevor, no key on the build PC)
- [ ] H0 paid measurement (Gevor): set ANTHROPIC_API_KEY, run StageCraft.Assistant.Spike Model=all Runs=2 in a development build (well under $0.10), send Saved/Profiling/AssistantSpike.csv; then pick the default model (ADR 0030 section 8)
- [x] H1 knowledge index from code (UI anchors, key map, parameters, panels), help articles EN/HY, offline BM25 search, SHOW ME (Phase 26) (STATE.md #72)
  - [x] H1a FStageKnowledgeIndex and StageKnowledge::Build (commands, panels, anchors, attributes with catalog ranges, articles), digest for the cached prompt
  - [x] H1b UI anchor tables on Playback, Cues, Effects, Audio, Patch, Groups, Palettes (labels and tooltips from one table), IStageAnchoredPanel
  - [x] H1c 18 help articles in English and Armenian, staged as UFS
  - [x] H1d BM25 search EN/HY, how-to routing (an action asked how never runs), knowledge replies in the assistant
  - [x] H1e SHOW ME / OPEN PANEL (open, scroll, pulse), assistant docked right in Default and Lighting Desk
  - [x] H1f tests (Sse, Knowledge, Search, Routing, HowTo), builds, Shipping scan, scripted runs H1a/H1b, ADR 0030 sections 13-14, STATE #72
- [ ] H1 manual verification (Gevor): ask how-to questions in English and Armenian in the docked assistant, click SHOW ME and OPEN PANEL, float and re-dock the assistant tab; a packaged build answers from the help articles
- [x] H2 StageShowDiagnostics, StageFixtureExplain, Problems list (STATE.md #73, ADR 0030 section 15)
  - [x] H2a StageShowMix::ExplainAttribute (layer, playback, effect, masters) and the show's BuildLayers shared with the mix; FindSettingCue (tracked from)
  - [x] H2b StageShowDiagnostics::Run (18 codes, worst first), EN/HY sentences, places mapped to panel anchors
  - [x] H2c StageFixtureExplain (first dark cause along the chain, and what keeps a real fixture from following), EN/HY
  - [x] H2d UStageShowDiagnosticsSubsystem (push, once a frame, only while listened to) and the Problems panel (GO TO selects and shows the fix)
  - [x] H2e assistant intents explain_fixture / list_problems (grammar EN/HY, online tool), SHOW ME at the cause; help articles why-dark and problems
  - [x] H2f tests (Show.Explain, Show.Diagnostics, Assistant.Diagnostics), builds, Shipping scan, scripted run H2
- [ ] H2 manual verification (Gevor): open Window > Problems, click a problem (fixtures selected, the fixing control shown); ask "why is fixture N dark?" and "any problems?" in English and Armenian and click SHOW ME
- [x] H3 tool catalogue, proposal cards, one-undo-step plans with rollback (STATE.md #74, ADR 0030 section 16)
  - [x] H3a StageAIToolCatalogue (one entry per intent: wire name, effect, undoable, plannable; never-exposed list); schema names from it
  - [x] H3b new tools patch_fixtures, update_cue, delete_cue (runner, schema, grammar EN/HY)
  - [x] H3c history groups (BeginGroup / EndGroup / AbortGroup), undo refused while a plan applies
  - [x] H3d FStageAIPlan, proposal cards with APPLY / CANCEL and typed yes / no, ASK FIRST per PC, rollback on the first refused step, pending steps
  - [x] H3e several online tool calls as one plan; fixed the online path losing the player's executor
  - [x] H3f tests (Assistant.ToolCatalogue, Assistant.PlanGrammar, History.Group, Assistant.Plan, Assistant.OnlinePlan), builds, Shipping scan, scripted run H3
- [ ] H3 manual verification (Gevor): with ASK FIRST on, ask "store cue 5" and press APPLY, then Ctrl+Z; StageCraft.Assistant.Plan "store cue 2 | patch fixtures 1 to 4 at 2.001" then APPLY and one Ctrl+Z
- [ ] H3b bounded online loop (read tools, 8 turns / 24 calls), append-only history replay with thinking blocks, cached prefix in the live backend, key in the credential vault, cancel from the panel
- [x] H4 offline multi-step, conversation memory, palette / group / effect tools (STATE.md #75, ADR 0030 section 17)
  - [x] H4a StageAICommandParser::ParsePlan: split at and / then / , ; . (Armenian և ու հետո ապա իսկ ։), never inside quotes; parts that are no change join a neighbour, untargeted controls join the control before; plans of the local grammar shown as H3 cards
  - [x] H4b fixture targets by ID ("fixtures 1 to 4", «1-4 սարքերը») and by group, "them" (Recent) resolved when the step runs, ResolveName for pools
  - [x] H4c conversation memory (fixtures the last change acted on, selection after it, the last change; restored on rollback, emptied with the conversation), "again" / "do it again on group 2" (local only)
  - [x] H4d tools select_fixtures, apply_palette, record_palette, delete_palette, record_group, delete_group, start_effect, update_effect, stop_effect (catalogue, schema, runner through the panels' requests, grammar EN/HY, help)
  - [x] H4e tests (Assistant.MultiStep, Assistant.ToolGrammar, Assistant.ToolSchema, Assistant.Memory), builds, Shipping scan, scripted run H4
- [ ] H4 manual verification (Gevor): type "add 4 pars and make them blue", APPLY, one Ctrl+Z; "select fixtures 1 to 2 and record a group called Front"; "start a circle effect on group front", "effect speed 1 hz", "stop all effects"; "do it again on group front" after a colour; the same in Armenian
- [ ] H4 follow-ups: add or remove fixtures of an existing group, rename palettes and groups, per-fixture palettes, effect settings beyond rate and size (Phase 26; BOM answers done in #114, export completion in chat in #115)
- [x] UI overrides (Gevor 2026-11-06, STATE.md #76): no interface sounds (feedback cues, their table, SFX assets, Effects volume removed); a starter stage opens with the welcome screen and every floating panel closed, nothing opened
- [x] I0 ADR 0031 (STATE.md #76): procedural stand-in people on a bone-animation-texture contract (art source still open for Gevor: real art drops into the same contract), crowd budget measured with Bench.Fixtures Crowd=N; OverCrowd not used
  - [x] I0a StageFigureRig: 11-bone rigid humanoid, 3 LODs (348 / 168 / 72 triangles), 10 clips (crowd idle / bounce / cheer / clap, drummer, guitarist, vocalist, keyboardist, desk operator, stagehand), baked 22 x 320 RGBA32F texture
  - [x] I0b UStageFigureAssetSubsystem (engine subsystem: runtime mesh, texture, material instances), M_StageFigure (WPO from the texture, turned normals, region colours from per-instance data)
- [x] I1 Audience area item (width, depth, density, mood; deterministic fill, undoable, sanitized on load), HISM crowd without shadows, floor pick box on the item channel only, Bench.Fixtures Crowd=N (STATE.md #76)
- [x] I2 band members (drummer with kit, guitarist, bassist, vocalist, keyboardist), crew (FOH lighting and sound positions, monitor desk, stagehand), backline amp stack, LED wall backdrop, crowd barrier span (STATE.md #76)
- [ ] Phase I manual verification (Gevor): open the Concert starter stage from the welcome screen (no floating windows, no sounds); click the crowd (selects the area), change Width / Density / Mood in the inspector and Ctrl+Z; place a drummer and a FOH desk from the Library (People category); orbit the camera over the crowd
- [ ] Phase I follow-ups: crowd energy and band tempo from the music (ADR 0029 features), audience polygon outlines, capacity in reports and the bill of materials, a placement ghost for prop and audience items, real character art through the ADR 0031 §3.4 contract
- [ ] I3 haze machine item; starter stages v2 (Arena, Festival, Club, Theatre, Conference) with mixed fixtures
- [ ] I4 packaged Shipping validation per template
- [x] J0 ADR 0032 (STATE.md #77): real-money marketplace on StageCraft Cloud (Stripe Checkout, separate charges and transfers, 15 / 85 split, double-entry ledger, webhook-only settlement), device sign-in, support, Vision Inspector; D1-D8 open for Gevor (US/UK selling entity: Stripe Global Payouts reach Armenia only from a US or UK platform; tax; fee bearer; hold period; identity provider; AWS; refund policy)
- [x] J1 StageCraft Cloud service (Services/StageCraftCloud, Node 22 + TypeScript, pg only): ledger, orders, webhooks, payouts (Stripe transfers + manual batches), listings with server re-validation of .stage packages and moderation, device + OIDC sign-in, support tickets, admin endpoints with audit log; Dockerfile, k8s manifests, runbook; 71 tests on SQLite and Postgres
- [x] J2 client: UStageCloudSubsystem (vault-bound session), cloud marketplace and commerce backends (one-click hosted checkout, long poll, cancel, already-owned restore), marketplace account bar, settlement timeout and cancel seams in the commerce backend contract
- [x] J3 Vision Inspector: stage_inventory tool, validated BOM, catalog matching, truss / LED / deck specs, CSV, Build in Scene as one undo step (sketch generator + items)
- [x] J4 Support & Bug Report panel: redaction (keys, tokens, session, e-mail, user name), opt-in log tail and screenshot, cloud ticket with idempotent client id, offline folder
- [x] J5 end-to-end: Scripts/Tests/RunCloudEndToEnd.ps1 (real game against the real dev server: sign-in, $15 purchase, webhook, download, 85 / 15 books)
- [ ] Phase J decisions (Gevor): D1-D8 in ADR 0032 section 2; then Stripe test-mode keys, a staging deployment (docs/RUNBOOK.md) and a test-card purchase before live keys
- [ ] Phase J manual verification (Gevor): with the dev server running (npm start in Services/StageCraftCloud, BaseUrl=http://127.0.0.1:8080), sign in from the Marketplace header, buy a listing with the fake checkout, cancel one payment; open Vision Inspector with ANTHROPIC_API_KEY set and read a real stage photo (paid API run); send a support report online and offline
- [ ] Phase J follow-ups: Global Payouts adapter (Armenia, AMD) once the account has access; card fees in the ledger; admin web UI; selling credits through the same checkout; server-signed packages; ratings and reviews; seller onboarding and sales in the app (today: API only); merging a bought rig into the open scene; drag-and-drop of photos onto the Vision Inspector

## Phase 36 - Measured performance pass (requested by Gevor 2026-11-09; STATE.md #78)
- [x] Audit ticks, timers, async work, GC, caps on growth, AI context size (nothing unbounded or leaking found)
- [x] CPU trace of the 500-fixture bench; native parameter delegate for C++ listeners; ResolveFixture scratch reuse (show tick about 35 % lower)
- [x] Support screenshot PNG encode on a worker; StageCraft.Support.Screenshot test
- [ ] UI: DisableNativeTick / invalidation for panels with no per-frame work (A/B each; Slate is about 6.5 ms a frame at 500 fixtures) (STATE.md #105: the Outliner, a widget per item, was 2 ms of it at 500 items and is now a virtualized list; Slate is about 2.7 ms a frame idle at 500 fixtures, prepass 1.2 ms; other panels not yet measured one by one)
- [x] Fixture moving-part physics bodies (SetBodyTransform about 1.5 ms per show tick at 500) (STATE.md #106: measured, 1 ms of show tick, 1-2 ms game thread; the frame is render-thread bound and the bodies make moving heads clickable, so kept)
- [x] Fixture ID index (O(n^2) registration on load) (STATE.md #104: FixturesById map, registration 7.2 -> 2.2 us per fixture at 512)
- [x] Decide: in-app graphics quality settings (scalability, screen percentage, frame cap) (requested 2026-11-26: built in STATE.md #111, Phase 61)
- [ ] Gevor: tick INCLUDE SCREENSHOT at 4K; Patch panel live channel values while a show plays

## Phase 37 - GDTF fixture import and device library (requested by Gevor 2026-11-09; STATE.md #79; ADR 0033 accepted)
- [x] ADR 0033 written and accepted (G1-G4 as recommended)
- [ ] Gevor: G5, a local corpus of about 20 real GDTF files (spot, wash, beam, hybrid, LED par, bar, blinder, strobe, profile; several manufacturers)
- [x] GD0 spike on self-authored files: ZIP/deflate via FCompression, own XML reader (engine parsers unfit), probe command (STATE.md #80)
- [ ] GD0 on the real corpus: run StageCraft.Fixtures.GdtfProbe, confirm GeometryReference/Break and Position, fill in ADR §14 timings
- [x] GD1 parser, mapping, units, import report, 5 tests on self-authored files (STATE.md #80); corpus run pending
- [x] GD2 runtime fixture types, UStageFixtureLibrarySubsystem, stable paths, scene v12, missing types, 64 cells (bench A/B) (STATE.md #81)
- [ ] GD2 follow-ups: a world-level load test of the missing-type message; per-cell cost of 64-cell rigs (500 bars crossfade 19.9 ms show tick) for the pixel-mapping phase
- [x] GD3 DMX channel functions and default values in DMX OUT/IN, built-ins byte-identical, DMXOut bench A/B (STATE.md #82)
- [ ] Gevor: check an imported fixture's DMX OUT on a visualiser (Capture or grandMA3 onPC 3D) or a real fixture
- [x] GD4 UI: import and drop, report dialog, undoable mode swap (modes of one type), Replace and Remove of a type, Library cards, help article EN/HY (STATE.md #83)
- [ ] GD4 follow-ups: Gevor clicks through import / report / swap / replace / remove in a -game run; Patch panel Mode column; Library card places the last mode used; UI localization target for Armenian tooltips
- [ ] GD5 (optional) glTF meshes, gobo images
- [x] ADR 0034 MVR and tiers written (STATE.md #86): tiers accepted, MVR design proposed

## Phase 38 - Four fixes and Step 2 MVR (requested by Gevor 2026-11-10; STATE.md #86; ADR 0034)
- [x] D1-D8 locked (Free: 1 universe DMX OUT, GDTF import, design; Pro: unlimited universes, DMX IN, MIDI/OSC, Web Remote, MVR export); MVR moved to Step 2
- [ ] Gevor: restate the exact wording of D3-D8 (pricing, enforcement/offline, payment provider/entity, fixture sources, protocol security) for the record
- [ ] Gevor: answer ADR 0034 M1-M4 (recommended: import Free, glb meshes, export Truss/SceneObject with glb, no MVR-xchange in v1)
- [x] Photo guard in the Sketch photo import (refuse photographs, TRACE ANYWAY, USE COLOURS colour look on selected fixtures)
- [x] Audio: FOLLOW MUSIC (bass intensity, mids colour, highs strobe), music strobe open in silence
- [x] AI chat: COPY on every finished assistant reply
- [ ] Ctrl+Click in the viewport: not reproducible (real OS clicks in -game Top/Perspective and the packaged Development build all multi-select); Gevor to give exact steps
- [ ] MV0 spike on real .mvr files (corpus needed: Vectorworks, grandMA3, GDTF-Share samples); probe command StageCraft.Mvr.Probe ready (STATE.md #87)
- [x] MV1 parser: StageMvr::Parse (archive rules, caps, matrices, addresses, UUIDs, layers, groups, focus, symdefs, report), StageMvrUnits, XML reader keeps element text (STATE.md #87)
- [x] MV2 import: review, GDTF types through the library (AddEmbeddedFile), fixtures (type, ID, patch, focus aim, label, MVR UUID) and trusses (runs from geometry bounds) placed a slice per frame, all or nothing, ONE undo step with a fixture group per layer (STATE.md #88)
- [x] MV3 UI: File > Import MVR Scene..., drag and drop, the review dialog with progress, status bar outcome, help article EN/HY (STATE.md #88)
- [ ] MV2 follow-ups: set pieces / supports / video screens (needs M2: .glb through the runtime model import), upright truss towers, Geometry3D's own Matrix, GDTF revision check on reuse
- [x] MV4 export (Pro gate), MV5 re-import (update by MVR UUID, preserved nodes) (STATE.md #90, #93, #99; box found stale in #102)

## Phase 38b - UX and quality pass before MV2 (requested by Gevor 2026-11-10; STATE.md #87)
- [x] FOLLOW MUSIC starts the SYSTEM source (WASAPI loopback: YouTube, any player) when no source is listening (RequestFollowMusic)
- [x] AI chat: reply text selectable (mouse selection, Ctrl+C, context menu), COPY kept
- [x] Viewport toolbar: SNAP / ANGLE / MOVE-ROTATE-SCALE / SKETCH-ASSIST segments folded into Snap, Transform and Tools dropdowns (View menu pattern)
- [x] Sketch import accuracy: Regularize squares near-rectilinear decks and straightens near-axis truss (both readers); Claude reports a written dimension (scale) that sets the plan's real width
- [x] Other crowded panels (Sketch window toolbar, Audio panel) for the same dropdown treatment (STATE.md #100, Phase 50)
- [x] Entitlement tags StageCraft.Entitlement.Pro.* and GameMode gates (Step 6, STATE.md #93)

## Phase 38c - MV2-MV3 with performance and memory work (requested by Gevor 2026-11-10; STATE.md #88)
- [x] MVR read on a worker: archive released before the game thread, scene XML bytes freed before the XML tree, only truss geometry extracted, GDTF bytes moved into the library
- [x] Frame-sliced placement (8 ms per frame), all or nothing, rolled back on refusal or a closed stage
- [x] System audio loopback: poll at half the device period instead of every 2 ms; thread CPU logged when it stops (StageCraft.Audio.LoopbackPollMs to compare)
- [x] UI: menu-button labels skip identical text; assistant panel reuses unchanged message rows; MVR review redraws only when its notes change
- [ ] Gevor: a real .mvr corpus (Saved/MVRCorpus) to check glTF axis/units and fixture orientation against Vectorworks / grandMA3 exports
- [ ] Gevor: manual check of File > Import MVR Scene... with a real plot

## Phase 39 - Step 3 MIDI and OSC remote control, MR1 (requested by Gevor 2026-11-10; STATE.md #89; ADR 0035)
- [x] Engine MIDIDevice and OSC plugins; pure StageRemote layer (OSC address space, MIDI resolve and learn, frame queue, settings sanitize)
- [x] UStageRemoteControlSubsystem (world): OSC server, OSC feedback to the last sender, MIDI input by name, coalesced per-frame dispatch
- [x] Request bridge: AModularPlayerController::RequestRemoteCommand / RequestSetRemoteControl / RequestMidiLearn; GameMode EvaluateRemoteControl; SessionRules.bAllowRemoteControl
- [x] Preferences > REMOTE CONTROL (OSC Off / This PC / Network, MIDI input, status line); help article remote-control EN/HY; dev console StageCraft.Remote.*
- [x] "This PC" enforced by the OSC allow-list (the engine server cannot bind loopback; ADR 0035 §4)
- [ ] Gevor: D7 - is an unauthenticated opt-in OSC listener on the LAN acceptable, or should Network require an allow-list of tablets?
- [ ] Gevor: confirm the default MIDI map (Korg nanoKONTROL2) or name your controller; check with real hardware
- [x] MR2: MIDI mapping editor with LEARN in Preferences; MIDI output feedback (motor faders, LEDs) (STATE.md #96, ADR 0035 sections 11-12)
- [x] MR3 (Step 6): Pro entitlement StageCraft.Entitlement.Pro.MidiOsc in EvaluateRemoteControl (STATE.md #93)

## Phase 40 - Step 2 MV4: MVR export (requested by Gevor 2026-11-11; STATE.md #90; ADR 0034 section 16)
- [x] StageZip::FWriter (stored / raw deflate, UTF-8 names, deterministic) checked against the reader
- [x] StageMvrExport::Write (pure): layers, fixtures (pose, GDTF file and mode, patch, IDs), trusses per leg and other items as box .glb; StageMvrGeometry::WriteBoxGlb
- [x] StageMvrExportGather (stage to plain values, ids from MvrId or instance id, layers from fixture groups) and UStageMvrExportSubsystem (worker, atomic write)
- [x] Request bridge: RequestExportMvr / RequestBrowseMvrExport, GameMode EvaluateMvrExport, SessionRules.bAllowMvrExport; File > 3D Apps > Export MVR Scene...; status bar; StageCraft.Mvr.Export; help mvr-export EN/HY
- [x] Round-trip tests (writer read back by the import; a stage exported through the subsystem read back item by item)
- [ ] Gevor: open an exported .mvr in Vectorworks, grandMA3 or an MVR viewer (ADR 0034 section 10)
- [ ] Real meshes for trusses and set pieces instead of boxes (DCC bridge exporter per item; M3 follow-up)
- [x] Step 6: Pro entitlement StageCraft.Entitlement.Pro.MvrExport in EvaluateMvrExport (STATE.md #93)
- [x] MV5: re-import differences, preserved unknown nodes (STATE.md #99; box found stale in #102)

## Phase 41 - Step 4: GDTF Share downloads, download manager, package FIXT section (requested by Gevor 2026-11-11; STATE.md #91; ADR 0033 section 18)
- [x] GDTF Share API terms checked (per-user accounts, 2 h session, 120 min list refresh, 24 h cache, uploader shown, attribution); ADR 0033 section 18.1
- [x] StageGdtfShare protocol (pure): login body, result flag, capped list parsing, cookies, search, GDTF Share file names
- [x] UStageGdtfShareSubsystem: sign-in (https only, password never kept), list cache, download manager (4 at once, progress, cancel), bytes into the fixture import review
- [x] UStageFixtureLibrarySubsystem::RequestImportBytes and CanAddParsedFile
- [x] Request bridge: RequestGdtfShareSignIn/SignOut/Refresh/Download/CancelDownload; GameMode EvaluateOnlineFixtureSource; SessionRules.bAllowOnlineFixtureSources
- [x] GDTF Share panel (DA_Panel_GdtfShare), File > Get Fixtures from GDTF Share..., help gdtf-share EN/HY, Powered by GDTF
- [x] Package manifest v3 and FIXT section (ADR 0033 section 9): write, read, publish with the sharing confirmation, acquire adds the types; publish form GDTF FIXTURE FILES
- [x] Cloud server: FIXT section and caps; scene format 12 accepted (it refused every current package before)
- [ ] Gevor: sign in with a real GDTF Share account and download a few fixtures (no real account was used in tests)
- [ ] GDTF logo next to Powered by GDTF (required by the API terms before release)
- [ ] Remember the GDTF Share user name between runs (password never); optional sync server (BaseUrl)
- [ ] Decide whether marketplace packages may carry GDTF files at all (publisher confirmation is built; terms do not address redistribution)

## Phase 42 - Step 5: Web Remote WR1 (requested by Gevor 2026-11-11; STATE.md #92; ADR 0036)
- [x] ADR 0036: own HTTP/WebSocket server, routes, pairing, limits, D7 questions
- [x] StageWebRemote protocol (pure): capped HTTP reader, routes, Host/Origin checks, WebSocket handshake and frames, UTF-8, JSON messages, PIN pairing with lockout, settings sanitize
- [x] FStageWebRemoteServer: worker thread, 16 connections, 8 WebSockets, hello within 5 s, ping/idle, state and cue list pushed by version
- [x] UStageWebRemoteSubsystem: settings in UStageCraftUserSettings, commands through StageRemote::ParseOsc and the frame queue, state pushed at most 30 Hz, refusals sent once per reason
- [x] Request bridge: RequestSetWebRemote, RequestWebRemoteNewPin, RequestWebRemoteUnpairAll; RequestRemoteCommand judges web commands with GameMode EvaluateWebRemote; SessionRules.bAllowWebRemote
- [x] The page (Resources/WebRemote/index.html, staged with the module): pairing, cues, playbacks, masters
- [x] Preferences WEB REMOTE section, dev console StageCraft.WebRemote.*, help web-remote EN/HY
- [ ] Gevor: open the page on a real phone over Wi-Fi (scope Network) and run a show
- [ ] D7: plain HTTP with PIN pairing on the LAN acceptable? (Pairings across restarts: requested 2026-11-16, built in #95; confirm 30 days unused / 90 days from pairing, default On)
- [x] WR2: QR code with address and PIN, remembered devices (STATE.md #95, ADR 0036 section 11)
- [x] WR4: page layout options (STATE.md #97, ADR 0036 section 12)
- [x] WR3: Pro gate StageCraft.Entitlement.Pro.WebRemote in EvaluateWebRemote (Step 6, STATE.md #93)

## Phase 43 - Step 6: StageCraft Pro subscription and licence (requested by Gevor 2026-11-16; STATE.md #93; ADR 0034 section 17)
- [x] D3-D5 restated by Gevor and recorded (subscription, Ed25519 token with 14 days offline, same Stripe and cloud)
- [x] Server: migration 0002, subscription checkout (mode=subscription), Billing Portal, webhook-only subscription state with out-of-order and same-second guards, licence issue and release with a 3-machine limit, long poll, dev fake checkout and portal, key script, config and docs
- [x] Client: StageLicenceToken (OpenSSL Ed25519, compiled-in keys, dev key outside Shipping), UStageLicenceSubsystem (file, refresh, offline, expiry, checkout, portal, release), DevAssumePro cvar
- [x] Gates: EvaluateMvrExport, EvaluateRemoteControl, EvaluateWebRemote, EvaluateDmxInput, GetDmxOutputUniverseLimit; DMX limits pushed by the controller; restore waits for the limits
- [x] Preferences STAGECRAFT PRO, Patch panel held universes, help pro-licence EN/HY and Pro lines in five articles
- [ ] Gevor: generate the production key pair (scripts/make-licence-key.ts), store the private key, paste the public key into StageLicenceToken.cpp
- [ ] Gevor: create the Pro Prices and configure the Customer Portal in Stripe; subscribe the webhook to customer.subscription.*
- [x] End-to-end with the dev cloud server, automated: Scripts/Tests/RunLicenceEndToEnd.ps1 (STATE.md #94)

## Phase 44 - Pro end to end (requested by Gevor 2026-11-16; STATE.md #94)
- [x] Dev-only StageCraft.Licence.Status/Refresh/Subscribe/Manage/Release console commands (compiled out of Shipping)
- [x] Scripts/Tests/RunLicenceEndToEnd.ps1: online subscribe, offline restart, portal cancel and refresh, DMX IN and OUT limits live, server records, no tokens in logs
- [ ] Gevor: look at Preferences STAGECRAFT PRO and the Patch panel held-universe line in a -game run
- [ ] Gevor: real Stripe test-mode subscription once the Prices and portal exist

## Phase 45 - Web Remote WR2 (requested by Gevor 2026-11-16; STATE.md #95; ADR 0036 section 11)
- [x] StageQrCode encoder (byte mode, level M, v1-10), checked against node-qrcode + jsQR reference symbols
- [x] Preferences QR code of the address and PIN (fragment), OTHER ADDRESS, LAN address ordering; page pairs from #pin= once and strips it
- [x] Remembered devices: SHA-256 of tokens only, WebRemoteDevices.json (atomic, deleted when empty or off), 30 days unused / 90 days from pairing, FORGET, POST /api/unpair, Remember devices setting
- [x] Subagent review: 6 findings fixed; tests isolated from the user's files; help EN/HY
- [ ] Gevor: scan with a real phone, restart and reconnect without the PIN, Unpair on the phone and FORGET in Preferences

## Phase 46 - MIDI MR2 (requested by Gevor 2026-11-16; STATE.md #96; ADR 0035 sections 11-12)
- [x] Pure map operations: AssignLearned (one control per row, overlap rule), ClearTarget, NeedsVerdict / HasSameInputs (map edits reopen nothing and need no verdict)
- [x] Preferences MIDI MAP: LEARN / CLEAR per row, playback picker, RESET TO DEFAULT, CLEAR ALL; learn cancelled when Preferences closes
- [x] MIDI output feedback: levels and lights, changes only, 0.5 s hand hold and settle, echo drop, unbound controls go dark, unplugged device detected
- [x] Engine findings: output channels 0-15; device listings restart closed controllers (MarkAsGarbage)
- [x] Subagent review: 9 of 10 findings fixed; help EN/HY; tests 299/299; scripted runs MR2a/MR2b; Shipping scan clean
- [ ] Gevor: real controller check (LEARN, CLEAR, RESET; lights with LED Mode External; motor fader if available)
- [ ] Gevor: one control per row, or several (ADR 0035 section 9)?

## Phase 47 - Web Remote WR4 (requested by Gevor 2026-11-16; STATE.md #97; ADR 0036 section 12)
- [x] Per-device page layout in the browser: sections shown, playbacks 1-10 / All / Hide empty, Large controls, Lock (2-second unlock), Reset; no server change
- [x] Pure layout block tested by node Scripts/Tests/WebRemotePageTests.mjs (18/18) with static page checks
- [x] Real browser check: Scripts/Tests/RunWebRemotePageCheck.ps1 (headless Edge against StageCraft, 16/16, PASS twice); help EN/HY
- [ ] Gevor: real phone (thumb sizes, touch unlock) and a tablet with a section hidden

## Phase 48 - Remote servers close on a lapsed licence (requested by Gevor 2026-11-16; STATE.md #98; ADR 0035 section 13, ADR 0036 section 13)
- [x] SetCapabilityAllowed on UStageRemoteControlSubsystem and UStageWebRemoteSubsystem: refused closes OSC / MIDI / the HTTP server and shows the reason, the saved settings stay and reopen when allowed again
- [x] Saved settings open only after the controller's first verdict (no port bound on Free, not even before BeginPlay); ApplyLicenceLimits pushes EvaluateRemoteControl / EvaluateWebRemote with the DMX limits
- [x] Tests StageCraft.Remote.Capability and StageCraft.WebRemote.Capability; full suite 301/301; help EN/HY (remote-control, web-remote, pro-licence)
- [x] Scripts/Tests/RunRemoteLapseCheck.ps1: -game run, the Pro override lapses and returns, ports watched from outside the game (PASS)
- [ ] Gevor: in Preferences, let a real licence lapse (or DevAssumePro 0) with OSC and the Web Remote on, and read the warning lines

## Phase 49 - MVR MV5: re-import and preserved data (requested by Gevor 2026-11-17; STATE.md #99; ADR 0034 section 18)
- [x] FStageMvrItemOrigin on every imported item (layer, file, per-field fingerprints, preserved XML; SaveGame, no scene format bump); duplicates drop it
- [x] Pure re-import: StageMvrImport::Diff / Build apply only fields the file changed (user edits kept), keep instance and fixture IDs, re-aim on aim change, locked items keep place and aim, trusses keep their type, pre-MV5 items updated once to record their origin
- [x] Items of the same plot (by layer) the file no longer has: removed or kept (review toggle); removed IDs free for new fixtures; new fixtures join the layer's existing group
- [x] FStageMvrPlacementJob: removals, updates through snapshot restore, all or nothing with rollback; one undo step (RecordReplacement + groups)
- [x] Review: new / changed / unchanged / missing / preserved counts, UPDATE, REMOVE/KEEP toggle; StageCraft.Mvr.Confirm [KeepMissing]
- [x] StageMvrPreserved: unknown attributes and elements kept as canonical XML, references that would dangle left out and reported, re-read as untrusted on export
- [x] Tests StageCraft.Mvr.Preserved, .Diff, .Reimport (+ .Plan, .Review); Scripts/Tests/RunMvrReimportCheck.ps1 (-game, PASS); help EN/HY (mvr-import, mvr-export); subagent review fixes
- [ ] Preserve objects StageCraft does not place (scene objects, supports, video screens, projectors, focus points) and AUXData with their files (needs scene-level storage: a scene format bump)
- [ ] Gevor: re-import a real plot that changed in Vectorworks / grandMA3 and check what the review shows

## Phase 50 - Toolbar dropdowns for the Sketch window and the Audio panel (requested by Gevor 2026-11-17; STATE.md #100; ADR 0008, 0015, 0029 amendments)
- [x] FStageMenu: toolbar dropdowns described as data (sections; action, radio, toggle, submenu entries), UStageMenuButton builds the themed popup; viewport View / Snap / Transform / Tools converted unchanged
- [x] Sketch to Stage: one tool row (FREEHAND ... ERASE) + Edit / Snap / Items / Photo dropdowns, DECK / TRUSS / PHOTO WIDTH sliders in one row; Items lists every candidate (no click-to-cycle); TRACE ANYWAY / USE COLOURS shown only after a refused photo
- [x] Audio: SOURCE dropdown (Off, File..., Input, System Audio, Test Beat + Keep Playing in the Background) replaces the five buttons and the background row; anchors point at it
- [x] Tests StageCraft.UI.MenuModel, .SketchMenus, .AudioMenu; StageCraft.Workspace.Menu (dev) + Scripts/Tests/RunToolbarMenuCheck.ps1 (-game); help EN/HY (audio); subagent review fixes
- [ ] Gevor: look at the Sketch window and the Audio panel and click through the dropdowns
- [x] Assistant "show me" for a source now pulses the closed SOURCE dropdown; answers could say "SOURCE > Off" (STATE.md #101, Phase 51)
- [x] Items submenu for a large fixture library: the engine search does reach submenu entries, but typing never reached it (focus); fixed, and long lists group by fixture type (STATE.md #102, Phase 52)

## Phase 51 - SHOW ME and answers for dropdown entries (requested by Gevor 2026-11-17; STATE.md #101; ADR 0030 section 18)
- [x] FStageUIAnchor::Menu (the dropdown an anchored control is an entry of) + StageUIAnchors::DescribePath; the Audio SOURCE entries and background playback set it, the row caption reads it
- [x] Knowledge: dropdown entries titled and answered by path ("Audio > SOURCE > Off", "open SOURCE and pick Off"); the digest sent to Claude carries the path
- [x] SHOW ME (and the Problems panel's go-there) opens the dropdown after pulsing it, once it is laid out; UStageMenuButton::OpenMenu reports whether it opened
- [x] Tests StageCraft.UI.AudioMenu (anchors with a Menu == SOURCE entries, paths) and StageCraft.Assistant.Knowledge checks; Scripts/Tests/RunShowMeDropdownCheck.ps1 (-game) PASS; RunToolbarMenuCheck PASS
- [ ] Gevor: ask the assistant "how do I turn the music off", press SHOW ME and check the SOURCE dropdown opens

## Phase 52 - Typing searches the toolbar dropdowns; Items grouped for a large library (requested by Gevor 2026-11-17; STATE.md #102)
- [x] Finding: the engine's "Start typing to search" already searches inside submenus (FMenuBuilder recursive search), but no typed key ever reached it: a click left focus outside the menu (non-focusable button), OpenMenu focused the menu stack's wrapper above it
- [x] UStageMenuButton focuses the menu widget on open (click: SComboButton widget-to-focus; OpenMenu: explicit) and gives focus back one tick after it closes when nothing else took it; the button stays non-focusable
- [x] Items: past StageSketchMenus::MaxUngroupedItems (20) candidates with more than one kind, one submenu per fixture type (name order, "Other" for no kind); picks keep the candidate's index
- [x] Dev: StageCraft.Workspace.Type (text, {Escape} {Enter} {Down} {Up}, {Focus}) and Menu <Dropdown> Click (synthetic left click); Scripts/Tests/RunMenuSearchCheck.ps1 (-game) PASS; StageCraft.UI.SketchMenus grouping cases
- [x] todo review: four stale boxes ticked (knowledge base and reply buttons, #72; MV4/MV5, #90/#99); the open code follow-ups are listed in STATE.md #102
- [ ] Gevor: click Items in the Sketch window, type "led", Escape twice, then press a viewport shortcut (focus should be back)
- [ ] Search results are headed by the submenu's label, which includes the current item ("Fixture: Beam 280 (Moving Head)"): readable as a path, but could suggest the results belong to it

## Phase 53 - Audit R2/R6/R8 re-check; damaged-file safety for the newer files (requested by Gevor 2026-11-24; STATE.md #103)
- [x] R2, R6, R8 were built in #40 (Phase 17); the three Phase 13 boxes were stale and are ticked. Re-checked against the code added since
- [x] StageAtomicFile::ReadOrSetAside: one shared read for files the app rewrites (Missing / Read / Damaged moved to .bak / Unreadable never written); the import list uses it
- [x] Fixture library index (Fixtures.json: kind corrections, import names): damaged kept as .bak, unreadable not written that session; a save asked for during the start-up restore waits for it (it wrote an index without the restored types)
- [x] Marketplace publish record (Published.json: which listings this install may unpublish): damaged kept as .bak, unreadable not written that session
- [x] Tests: StageCraft.Fixtures.LibraryIndexFile, StageCraft.Marketplace.PublishRecordFile (both shown to fail with the guards removed)
- [ ] Not done (left as is, by choice): a damaged Web Remote devices file is ignored and rewritten (devices pair again, as #95 decided); the local marketplace stand-in's download counts; scene loads during imports stay refused, not queued (ADR 0013 §3.1)

## Phase 54 - Fixture ID index (requested by Gevor 2026-11-25; STATE.md #104)
- [x] Baseline measured first (new test on the old code): registration 3.09 us per fixture at 64, 7.16 us at 512 (3.67 ms); one FindFixture about 2 us at 512 (a scan of the rig)
- [x] UShowControlSubsystem::FixturesById (TMap<int32, TWeakObjectPtr>) replaces the fixture array as the only registry; SetFixtureId re-keys a registered fixture (HandleFixtureIdChanged) before its change notification; FindFixture ensures the key matches the fixture's ID
- [x] Test StageCraft.Show.FixtureRegistry: assignment, renumbering, refused taken ID, duplicate on arrival, removal, re-register, sorted GetFixtures, lookup cost flat with rig size; both mutations (scan lookup, no re-key) fail it
- [x] Still O(n) per registration, not changed: GetNextFreeFixtureId (only for fixtures without a usable ID), RefreshPlaybackReferences while a cue with palette references plays (GetCueState per fixture), DMX auto-patch FindNextFreePatch (MakeSlots per fixture); measure with a scene load before changing (STATE.md #105: measured on 128/512/1024-fixture loads, together under 0.5 % of load time; left as they are)

## Phase 55 - Large-rig scene load measured; virtualized Outliner (requested by Gevor 2026-11-25; STATE.md #105)
- [x] Scene load measured first (BenchRig scenes of 128 / 512 / 1024 Beam fixtures, all on one fixture ID and patch, then saved with unique ones; Insights trace with new CPU scopes): linear, about 0.53 ms per fixture (1024 in 534-554 ms); about 80 % is the engine spawning the actor; GetNextFreeFixtureId 4.3 ms over 1,663 calls, FindNextFreePatch 2 calls, RefreshPlaybackReferences never runs on load (the cue is restored after the items); nothing changed there
- [x] Permanent CPU trace scopes on the load path (StageScene_ApplyDocument, SpawnSystem_SpawnValidated, ShowControl_*, DMXPatch_*); the scene load / starter stage / autosave log lines carry their time ("in N ms")
- [x] Crossfade trace at 500 fixtures and an Outliner open / closed A/B: the Outliner (a widget per placed item in a scroll box) cost 2.0 ms of Slate a frame at 500 items, idle or not
- [x] UStageOutlinerList: a virtualized SListView with pooled UStageOutlinerRow rows (UListView refuses a native entry class in editor builds); lines are UStageOutlinerEntry data, reused across rebuilds; StageOutliner::BuildListing (pure) decides the lines; Slate 4.99 -> 2.75 ms a frame idle at 500 fixtures (prepass 3.41 -> 1.21 ms), the same as with the panel closed
- [x] Test StageCraft.Outliner.Listing (collapse, filter opens groups, counts, 500 items = 501 lines; mutation fails it); -game checks: screenshots of groups, selection, scroll to end, clipping; real OS clicks on a group eye, a group name and item names
- [ ] Gevor: click through the Outliner on a large stage (scroll, collapse, filter, eye / lock on items and groups, Ctrl+Click)
- [x] Next measured costs at 500 fixtures crossfading: moving-head pivot transforms and deferred render updates measured in STATE.md #106 (the moving crossfade is render-thread bound; nothing changed); Slate prepass 1.2 ms still open
- [ ] Slate prepass 1.2 ms a frame: not measured panel by panel

## Phase 56 - Moving-head crossfade cost measured (requested by Gevor 2026-11-25; STATE.md #106)
- [x] Trace scopes ShowControl_Tick, LightingFixture_ApplyOutputs, LightingFixture_MovePivots; bench option Move=0 (pan/tilt fixed)
- [x] 500-fixture crossfade: 20.2 ms a frame with pan/tilt fading, 13.7 ms with it fixed; zoom fades cost nothing measurable; the render thread is the bound (20.0 vs 13.7 ms; light and primitive scene updates 4.5 vs 0.5 ms, dynamic shadow setup 2.0 vs 0.6 ms)
- [x] A/B: without the light rebuild workaround 111 ms a frame (kept); without collision on yoke and head the game thread drops 1-2 ms but the frame does not (20.5 -> 20.8 ms), and moving heads could no longer be clicked (kept)
- [ ] If a game-thread-bound case shows up (weaker CPU): pivot propagation 3.5 ms, deferred render updates 2.4 ms, part bodies 1-2 ms; the bodies need a picking design first
- [x] Render-thread levers, each its own decision and A/B: fewer moved primitives per head, shorter beam attenuation, fewer shadow-casting moving lights (STATE.md #107: measured)

## Phase 57 - Render-thread levers on the 500-fixture moving crossfade (requested by Gevor 2026-11-25; STATE.md #107)
- [x] A/B with temporary switches (reverted): shadow budget 64 -> 32 / 16 / 0 gives 19.6-19.9 -> 18.3 / 17.5 / 17.2 ms a frame (dropped frames 397 -> 57 at 16); beam reach x0.5 no change, x0.25 about -1.4 ms (changes the look a lot); no lens mesh about -2 ms (changes the look); idle frames unchanged
- [x] Nothing changed: each lever changes what the user sees
- [x] Gevor: decide the default MaxShadowedFixtures (64 now; 16 measured best for moving rigs), or a separate smaller budget for moving fixtures (an ADR 0018 §4 amendment) (decided 2026-11-25: a moving limit; done in STATE.md #108)

## Phase 58 - Moving-caster shadow limit (requested by Gevor 2026-11-25; STATE.md #108; ADR 0018 §4.1)
- [x] FStageShadowLimits { Total, Moving }: a moving candidate over its limit is passed over and its place goes to the next one; both limits hard under the hold; MaxShadowedMovingFixtures 16 (64 still), MovingSeconds 1 s
- [x] Fixtures record their last pivot move after BeginPlay and mark the ranking dirty on a still-to-moving change; the ranking arms a re-ranking for when a movement ends
- [x] Timer fix: retries armed from inside UpdateShadowBudget were dropped (an executing timer reads as active), including the STATE #48 hold retry; ArmShadowBudgetTimer brings a later re-ranking forward
- [x] Tests: StageCraft.Show.ShadowBudgetMoving (pure; two mutations fail it), StageCraft.Show.ShadowBudgetWorld (world + timers; fails without the timer fix); ShadowBudget / ShadowBudgetHold moved to the limits struct
- [x] -game A/B at 500 fixtures: moving crossfade 20.0 / 20.3 -> 18.2 / 19.0 ms, over-budget frames 358 / 249 -> 92 / 101; still looks keep 64 casters (idle and Move=0 crossfade)
- [ ] Gevor: watch a moving cue on a large rig: beams beyond the 16 brightest moving lose shadows while moving and get them back about a second after stopping; say if that switch is visible enough to matter
- [x] The frame is near game-thread bound now (game 16-18 ms): the #106 game-thread items are next if a measurement asks for them (STATE.md #109: measured; the render thread is still the bound, idle and crossfade)

## Phase 59 - Where the frame goes after #108; MegaLights measured (requested by Gevor 2026-11-25; STATE.md #109; ADR 0037 proposed)
- [x] Trace at 500 fixtures: idle render-thread bound (RT 12.7 ms, game thread waits 7.4 ms); moving crossfade render-thread bound (RT ~18 ms, game thread ~14.4 ms of its own work, waits 3.8 ms); Slate and the fixture game-thread items cannot shorten these frames on this machine
- [x] Largest RT item idle or not: deferred lights 3.7-4.2 ms (BatchedLights 3.0 ms, ~490 unshadowed spots one pass each)
- [x] A/B: clustered deferred shading crashes the game (fatal shader compile; deprecated path); MegaLights at runtime does nothing; MegaLights for the project: idle 13.2 -> 8.0 ms (GPU 9.7 -> 6.3), moving crossfade 17.3-18.6 -> 14.0-14.7 ms (then game-thread bound); with the shadow budget off 8.1 / 23.2 ms (the budget still matters)
- [x] ADR 0037 pre-accept checks (STATE.md #110): the close look fails, because MegaLights drops the fixtures' light functions (gobo, iris, blades); the hardware and scalability questions are answered; see Phase 60
- [x] Gevor: ADR 0037 §7.3 — keep MegaLights off, the hybrid (only light-function-free beams use MegaLights), or an atlas-compatible beam material (decided 2026-11-26: keep off; ADR 0037 rejected, STATE.md #111)
- [x] If accepted: packaged-build bench, scalability fallback, then the game-thread items (not accepted; nothing to do)
- [ ] With 16 or fewer shadowed fixtures the moving crossfade becomes game-thread bound (game 16.8 ms ≈ frame 17.5 ms): the #106 game-thread items (pivot propagation 3.5 ms, deferred render updates 2.4 ms, part bodies 1-2 ms) then matter

## Phase 60 - ADR 0037 pre-accept checks: MegaLights drops the fixtures' light functions (requested by Gevor 2026-11-26; STATE.md #110)
- [x] Close-up A/B, starter Spots tilted onto the floor (gobo 2, iris 0.6), with and without MegaLights: with it the star gobo and the iris pool are gone; each beam lights its full cone, brighter
- [x] Cause in the UE 5.8 source: MegaLights reads light functions only from the light function atlas; M_StageBeamLightFunction feeds a TextureCoordinate into its Custom node, so it is not atlas-compatible and gets no slot; the atlas also holds 16 instances by default (256 at most), one per fixture here, at 128 texels a slot
- [x] Hardware: the project is already SM6-only; without ray tracing data MegaLights turns itself off per view (normal deferred path); r.MegaLights.Allowed is a scalability variable (a DefaultScalability.ini fallback is possible); MegaLights is still "Experimental" in 5.8
- [x] Nothing applied; no packaged bench (pointless until the light functions survive); ADR 0037 §7 written
- [x] Gevor: choose ADR 0037 §7.3 option 1 (keep off, recommended now), 2 (hybrid: bAllowMegaLights off while a light function is attached; measure with gobos first) or 3 (atlas-compatible material, larger atlas, shared instances) (decided 2026-11-26: option 1; ADR 0037 rejected)

## Phase 61 - Graphics preferences (requested by Gevor 2026-11-26; STATE.md #111; ADR 0001 §10)
- [x] Measured first: 500 fixtures at scalability Epic / High / Medium / Low: GPU 9.7 / 6.0 / 4.0 / 2.4 ms, frame idle 12.8 / 12.4 / 11.3 / 8.4 ms, crossfade 17.4 / 17.5 / 17.5 / 15.8 ms (render-thread bound on this PC; quality matters on slower graphics cards)
- [x] StageGraphics (pure: presets, Sanitize, FromGroupLevels) + UStageGraphicsSubsystem (only writer: UGameUserSettings, applied at once, saved); Preferences GRAPHICS section: Quality, Resolution, Frame cap, VSync; dev command StageCraft.Graphics; help EN/HY (graphics)
- [x] Test StageCraft.Settings.Graphics (two mutations fail it); suite 314/314; -game: applied (r.ScreenPercentage 50, t.MaxFPS 30, frames at 33.33 ms), saved and read back by the next launch, panel screenshot
- [ ] Gevor: click through Preferences › Graphics (Low and back to Epic, a frame cap, VSync on a 60 Hz display)
- [ ] Optional: first-run quality from the engine's hardware benchmark; dynamic resolution

## Phase 62 - Undo for every item parameter edit (requested by Gevor 2026-11-26; STATE.md #112; ADR 0003 §7)
- [x] Found: only transforms, shape and patch edits, the Type swap and fixture looks were undo steps; label, visibility, lock, audio settings (gain, delay, mute, polarity, splay), DMX mode and span fit / legs were not
- [x] StageCraftTags::IsUndoableItemParameter (everything but transform, type and look, which have their own paths); the controller records through it; the Outliner's eye / lock on several items is one step
- [x] Test StageCraft.History.ItemParameters (classifier; label, lock, group hide undo / redo through the session; the old rule fails it on 6 parameters); suite 315/315; -game: rename, lock and group hide undone and redone through the real controller
- [ ] Gevor: rename an item, change a speaker's gain with the slider, hide a group in the Outliner; Ctrl+Z after each

## Phase 63 - Sketch saved with scenes (requested by Gevor 2026-11-26; STATE.md #113; ADR 0015 §5)
- [x] Measured first (-game Sketch113Before): sketch edits left the stage "clean", the v12 file had no sketch, clear + load gave 0 strokes and the session's truss height
- [x] Scene format v13 "sketch" (settings, chosen items, strokes), written only when not empty; ReadSketch validates (catalog paths, SanitizeSavedStroke, MaxStrokes, InvalidSketchEntries); v1-v12 read as an empty sketch
- [x] UStageSketchSubsystem CaptureSceneState / RestoreSceneState (one event, cancels the photo import, items only while still candidates); UStageSceneComponent captures and applies it; sketch edits are unsaved changes (UStageSessionSubsystem)
- [x] Marketplace: a sketch repair refuses a package like other repairs; cloud server accepts scene v13 (sceneCheck.ts, test)
- [x] Tests StageCraft.Scene.Sketch and StageCraft.Sketch.SceneState (two mutations fail them); suite 317/317; server 84/84; -game: unsaved after drawing, v13 file, clear + load and a fresh launch restore 3 strokes and truss 750 cm (Sketch window screenshot)
- [ ] Gevor: draw in the Sketch window, Save, close the app, reopen the scene; check the drawing, the heights and the chosen Items
- [ ] Optional: keep the reference photo with the scene (copy the image next to the scene file)

## Phase 64 - Assistant answers about the bill of materials (requested by Gevor 2026-11-26; STATE.md #114; ADR 0016 §6)
- [x] Measured first (-game Bom114Before, Concert): BOM 15 lines / 92 units / 3,519 kg / 16.4 kW, but "what is on the bill of materials" and "նյութերի ցուցակը" got the panel's help article, "what do I need to rent" and "show me the BOM" were not understood, "list the equipment" got the cue list article, "how many truss sections do I need" matched nothing ("truss need")
- [x] Question bill_of_materials (local grammar EN/HY and the online tool): totals and each discipline's lines in rental units, four per discipline, the export named; the scene view copies UStageBillOfMaterialsSubsystem's report
- [x] Count answers add rental units where they differ from placements ("In rental units: 16 × F34 Truss Run (2 m sections)"); count prompts drop need / rent / hire / panels / segments
- [x] Test StageCraft.AI.BillOfMaterials (two mutations fail it, 17 checks); AI.Armenian counts the new help example; suite 318/318; -game Bom114After: every answer matches the report
- [ ] Gevor: ask the AI Assistant panel "what do I need to rent" and "how many truss sections do I need" on your own stage
- [x] Export completion in the chat (done in #115, Phase 65)
- [ ] Armenian discipline labels in the answer (the report's labels are English)

## Phase 65 - Export completion reported in the assistant's chat (requested by Gevor 2026-11-26; STATE.md #115; ADR 0016 §7)
- [x] Measured first (-game Export115Before, Concert): "export the bill of materials" and "export all reports" wrote their PDF + CSV pairs 157-375 ms later, but the 4-line transcript only said "the status bar shows when each file is written"
- [x] FStageAIActionOutcome::StartedExports (filled by the runner's Export); UStageAICommandSubsystem remembers each started report with the prompt's language and binds the three report subsystems' OnExportFinished; one line per file pair ("The bill of materials is written: X.pdf and X.csv in Saved/StageCraft/Reports."), or where it could not write; exports from the panels or menu are left to the status bar
- [x] Assistant bubbles break words wider than the panel (file names were clipped at the bubble's edge in the docked panel)
- [x] Test StageCraft.Assistant.ExportCompletion (both mutations fail it); suite 319/319; -game Export115After: every export reported once with the files on disk, Armenian in Armenian
- [ ] Gevor: in the AI Assistant panel, ask "export all reports" and check the three lines that follow

## Phase 66 - Environment panel edits are undo steps (requested by Gevor 2026-11-26; STATE.md #116; ADR 0009 §9)
- [x] Measured first (-game Env116Before, Concert, real Slate drags via the new dev command StageCraft.Environment.DragSlider): Time of day 22:30 to 19:43 and Clouds 35% to 93%, Rain preset and Studio lighting left 0 undo steps; Ctrl+Z answered NothingToDo (the panel wrote UStageEnvironmentSubsystem::SetSettings directly)
- [x] Panel writes through AModularPlayerController::RequestSetEnvironment: "Lighting: Studio", "Weather: Rain"; a slider drag is one step named by the slider (UStageValueSlider OnGrabbed / OnReleased bracket the controller's edit transaction; closing the panel mid-drag ends it)
- [x] UStageEditHistoryComponent: an environment change inside an open transaction is collected (first before, latest after) and recorded once when it ends; a drag back to the start is no step
- [x] Dev StageCraft.Environment.Set / Preset write through the controller too
- [x] Tests StageCraft.History.EnvironmentDrag (new), History.Environment (transaction case), UI.ValueSlider (one grab, one release); two mutations fail them; suite 320/320; -game Env116After: each drag one step, four Ctrl+Z restore 22:30 / 35% / 20% / Outdoor, Ctrl+Y re-applies 19:43
- [ ] Gevor: in the Environment panel drag Time of day, click Rain and Studio; Ctrl+Z three times, then Ctrl+Y

## Phase 67 - Assistant hangs added fixtures on the truss (requested by Gevor 2026-11-26; STATE.md #117; ADR 0016 §8)
- [x] Measured first (-game Hang117Before, Concert): "hang 4 pars on the truss" and "add 2 moving head spots to the truss" were plain adds, placed on the floor at X -2300 / -2500 behind FOH, reply "in a row on the floor"
- [x] FStageAICommand::Mount (Floor / Truss / FrontTruss / BackTruss): local grammar (truss words, hang / fly without floor; front / back / upstage / downstage), online tool field mount, proposal card wording EN / HY
- [x] StageAICommandParser::FindFreeTrussSpots (a spot every 50 cm, 60 cm clear of hung fixtures) and SpreadOverSpots; runner gathers straight and curved truss runs front first, picks the run, places one plan through RequestBuildPlan (upside down, one undo step), refuses with the number that fits
- [x] Test StageCraft.AI.TrussHang (two mutations fail it, 13 checks); -game Hang117After: pars at Y -700 / -200 / 200 / 700 between the Beams, back truss at ±400, Armenian on the front truss, "hang 20" refused with "room for 4 more", Ctrl+Z removes one add
- [ ] Gevor: on a stage with truss, ask the AI Assistant "hang 4 pars on the truss", then "add 2 spots on the back truss"; check where they hang, then Ctrl+Z
- [x] Aim the hung fixtures (STATE.md #119): fixed lights (par, profile, fresnel; no pan / tilt) focused at the deck area 150 cm above its top, Y kept within its width; moving heads, blinders, strobes, bars hang straight; measured before: all straight down (front pars lit the thrust floor under the truss); after -game Aim119: front pars 42.9° upstage, back pars 54.4° downstage onto X -200, Z 270; TrussHang +10 checks, two mutations caught
- [x] Sketch window hangs fixed lights focused on the drawn deck (STATE.md #121): shared StageRigFocus (moved out of the assistant parser); measured before: Sketch pars straight down while the assistant focused them; Sketch.HungFocus, two mutations caught; -game SketchFocus121 P 42.93 / -54.37 like the assistant
- [x] Runs named by place or number (STATE.md #122): "middle truss" (centre of an odd count; refused naming both of an even count), "truss 2" / "truss run 3" / "second truss" / «երկրորդ ֆերմայից», online mount middle_truss / truss_run with truss_run; measured before: all went to the default run with "middle" / "2" in the fixture query, "truss run 3" took 3 as the count; TrussNamedRun, three mutations caught
- [x] Sketch focus on decks already on the stage (STATE.md #123): UStageSessionSubsystem::GetPerformanceArea shared by the assistant and FStageSketchBuildRules::StageArea, joined with drawn decks; measured before: truss + pars sketched in front of the Concert deck hung straight down; after -game Sketch123After 70.3° onto X -200, Z 270 like the assistant; HungFocus +5, new Sketch.StageArea, two mutations caught
- [x] Blinders face the audience (STATE.md #124): StageRigFocus::IsAimedAtAudience / FindAudiencePoint (10 m downstage of the deck front edge, eye height 170) / FocusHungFixture with the aim for the reply, assistant and Sketch alike; measured before: Concert front-truss blinders beamed straight down onto the thrust; after -game Blind124After front 23.8° and back 13.5° below level onto X -1800, reply "facing the audience" (EN / HY); TrussBlinders, HungFocus, three mutations caught
- [x] Build from Photo hangs lights like the rest (STATE.md #125): StageVisionBom::MakeBuildInput turns flown lights with StageRigFocus::HungRotation over the photo deck joined with the decks on the stage (subsystem passes GetPerformanceArea); measured before: Vision.HungFocus failed only its three aim checks (plain roll 180); Vision.HungFocus + world Vision.HungFocusOnStage, two mutations caught; no -game run (needs the online vision model)
- [x] Moving heads hung with a home aim (STATE.md #127): plain hang, home pan / tilt from the pivots onto the same focus as a par (StageRigFocus::FocusHungFixture HomePanTilt; SolvePanTilt / BeamDirection moved from StageMvrImport); carried by the Sketch / Vision plans, set before play by ALightingFixtureActor::PrepareHomePanTilt in StageSketchBuilder, so the assistant, the Sketch window and Build from Photo agree; measured before: -game Home127Before Concert front-truss Beams at Pan 0 / Tilt 0 (straight down); after -game Home127After Tilt -45.43, kept through save / load; Sketch.HungFocus, Vision.HungFocus, new world Sketch.MovingHeadHome (undo / redo), three mutations caught
- [x] Re-aim moving heads already placed (STATE.md #129): "focus / aim / point ... at the stage" (EN / HY) is set_fixture focus_stage, StageRigFocus::SolveStageAim from each fixture's own position and turn, written as the new Home Pan / Home Tilt item parameters (undoable, saved, kept after CLEAR); measured before: all three phrasings answered from the knowledge, Concert Beams stayed 0 / 0; after: front −45.433, back +56.708
- [x] Turn fixed lights already placed onto the stage, blinders already placed at the audience (STATE.md #130): StageRigFocus::AimPlacedFixture / TurnBeamTowards (smallest turn, keeps the body's turn about the beam); focus_stage turns pars / profiles / fresnels (from the floor too), new focus_audience (audience / crowd / fans, հանդիսատես-) turns any fixed fixture and homes moving heads; a rotation edit through RequestParameterChange in the same undo step; measured before: Aim130Before pars refused, blinders answered from the knowledge, all R(0); after Aim130After pars P -82.67 onto X -200 Z 270, blinders P 80.35 onto X -3500 Z 170, undo one step; AI.FocusPlaced, three mutations caught
- [ ] Manual check (Gevor): add pars and blinders, "focus the pars on the stage" and "point the blinders at the audience"; look from the side, then Ctrl+Z (STATE.md #130)
- [x] Say when a cue or the programmer holds pan / tilt over a new home aim (STATE.md #131): the reply adds "The programmer holds their pan / tilt, so they move there after CLEAR." / "A cue or playback holds their pan / tilt, so they move there once it lets go." (EN / HY), read from the output mix after the writes; measured before: Hold131Before / Hold131BeforeP replies said only "aimed at ... (their home position, kept after CLEAR)" while Pan 30 / Tilt −45.433 stayed; AI.HomeAimHold, three mutations caught
- [ ] Manual check (Gevor): set a moving head's pan in the programmer, ask "focus the moving heads on the stage", read the reply, press CLEAR and watch them move (STATE.md #131)
- [ ] Follow-ups: a playback fader under a programmer value is not named in that note; strobes, bars and blinders are never turned to the stage (as when hung), so "point the blinders at the stage" is refused as "cannot do that"
- [ ] Manual check (Gevor): on the Concert stage ask "focus the moving heads on the stage", look from the side, CLEAR, Ctrl+Z; the Inspector's Home Pan / Home Tilt rows by mouse (STATE.md #129)
- [x] Armenian run words (STATE.md #118): measured «կախիր 2 լույս հետևի ֆերմայից» → front-most run, query "light հետևի"; lexicon առջև- / առաջի → front, հետևի / հետևից / հետին → back (whole words; հետևեն = follow stays out); TrussHang +7 checks, stem mutation caught

## Phase 68 - Assistant conversation saved with the scene (requested by Gevor 2026-11-26; STATE.md #120; ADR 0016 §9)
- [x] Measured first (-game Chat120Before, Concert): the v13 file had no conversation; New from Template kept the old chat and "them" (make them blue reached for the old stage's fixture IDs); Load showed the previous chat
- [x] Scene format v14 "conversation" (role, text, knowledge reference), read as untrusted (InvalidChatEntries, 8000-character text, panel tags only, newest 200 lines); restored on every load, with the card, offer and memory of the stage before forgotten; not an unsaved change
- [x] Never published: StagePackage::Write leaves it out, Read refuses a package with one, cloud sceneCheck accepts v14 and refuses a conversation
- [x] Tests Scene.Conversation, Assistant.SceneConversation, Marketplace.Package.RoundTrip (three mutations fail them), suite 323/323, server 85/85; -game Chat120After / Chat120Relaunch
- [ ] Gevor: talk to the assistant, save, open another stage, open the saved one again (and after a restart); the chat comes back with SHOW ME on answers
- [x] Restored lines set apart (STATE.md #126): GetRestoredMessageCount (set on restore, lowered as old lines drop past 200, 0 after CLEAR); the panel draws SAVED WITH THIS STAGE above them and THIS SESSION before newer lines; measured before: nothing recorded which lines came from the file (4 new checks failed on a stub); Assistant.SceneConversation +10 checks, two mutations caught
- [ ] Follow-up (decided against for now, ADR 0016 §9): CLEAR or opening another scene asking to save when the conversation is all that changed

## Phase 69 - Physical head motion and the Lighting AI layer (requested by Gevor 2026-12-03; STATE.md #141; ADR 0038)
- [x] L0: ADR 0038 accepted with Gevor's answers (slew follows DMX input, AI below the programmer, cues leave the AI out with an explicit Bake, free tier); 500-fixture baseline (RunFixtureBench.ps1 -Move 1/0)
- [x] L1: StageHeadMotion pure model (exact integration of the time-optimal profile: no overshoot from rest at any frame rate, reversal brakes, range end stops, dt spikes clamped, zero speed snaps) + UStageFixtureMotionSubsystem (registry keyed by owner actor, travelling set, out of the tick list at rest, teardown); tests StageCraft.Show.HeadMotion and StageCraft.Show.MotionSubsystem, mutations caught (STATE.md #142)
- [x] L2: fixtures on UStageFixtureMotionSubsystem (commanded attributes, physical pivots via a per-head callback, item-data apply snaps, live writes travel), four motor fields with kind defaults, GDTF RealFade/RealAcceleration (spec-checked); test StageCraft.Show.FixtureMotion (STATE.md #143)
- [x] L2b: MSpeed attribute (StageCraft.Attribute.MovementSpeed, 0 = full speed .. 1 = 50x slower, speeds x s and accel x s^2), bHasMovementSpeed + default channel after tilt, EFixtureOutputs::Motor -> SetHeadLimits, GDTF PositionMSpeed (approximated), Motion inspector section; tests Show.MovementSpeedScale and Show.FixtureMovementSpeed (STATE.md #146)
- [ ] L3: dimmer curve, incandescent lag, haze-driven beam scattering, moving-caster limit on physical motion
- [ ] L4: Lighting AI mix layer (below programmer), per-attribute takeover, release blend, weight, External refusal, recording without the AI, Bake AI
- [ ] L5: Track (stage item or point, SolvePanTilt, event-driven re-aim, target destroyed releases)
- [ ] L6: Moods (UStageLightingMood assets, deterministic role assigner), sweep and audio through the effects engine
  - [x] L6a: pure role assigner StageLightingRoles (Accent, overhead Wash, Back > 110 deg, soft Wash, Key/Fill by key side with a 15 deg centre band; sorted by ID, order-independent); test Show.LightingRoles (STATE.md #147)
- [ ] L7: remote actions (OSC/MIDI, Pro remote), Lighting AI panel, scene format bump
- [ ] L8: Shipping gate (PrepareEpicPlaytest.ps1)

### Phase 69 show generator (ADR 0038 §13, accepted 2026-12-04, STATE.md #145; order L2b -> L6a -> L9-L13 -> L3-L7)
- [x] Gevor: Q5-Q9 settled as recommended (order L2b -> L6a -> L9-L13 -> L3-L7; main cue list only; free; edited cues protected by default; 4/4 first)
- [ ] L9: song time - FStageCueOrigin on FShowCue (Id, Author, SectionId, GeneratedHash, bLocked; edit state from the hash), Timecode trigger + TimecodeSeconds, StageCueTimeline on song time, UStageShowTimelineSubsystem follower on the File transport (crossings fire in order, locate = GO TO + head snap, tick only while playing), FStageShowTimeline + FStageShowTimelineCommand, scene format 14 -> 15; follower <= 0.05 ms/frame
- [ ] L10: offline song analysis - IStageSongAnalyzer, FStageOfflineSongAnalyzer on a worker (tempo, beat grid, downbeats, bar energy, sections + labels, confidence), manual BPM/downbeat/tap; structured test signal (BPM 0.1, beats 10 ms, bounds 1 bar), Gevor's annotated tracks >= 80 % within 2 bars; 5 min in <= 4 s, <= 1 ms game-thread
- [ ] L11: arranger - UStageShowStyle assets (3), FStageRuleShowArranger (seeded, deterministic), rig snapshot, head-motion-aware position timing + lint (GetMoveSeconds, GetHeadLimits), flash safety, palettes/groups, apply as one undo step; arrange <= 250 ms worker, apply <= 50 ms, <= 2 MB, bench <= 19.3 ms
- [ ] L12: locks and partial regeneration - section/cue/track locks, edited protection, StageShowMerge (pure) + report, scope sections x groups x include edited; merge test matrix, one undo step, mutations
- [ ] L13: Show Timeline panel - UStageShowTimelinePanelBase (C++) + WBP layout, UStageTimelineCanvas (Slate paint), move/trim/split/delete/fade/curve/locks/sections, beat snap, transport, lint, generate dialog with merge report; one undo step per edit/drag, paint <= 2 ms at 1000 blocks
- [ ] L14 (optional): OSC/MIDI timeline play/locate (Pro), assistant tool that only builds generate requests
- [ ] L15: Shipping gate for the generator (PrepareEpicPlaytest.ps1)