# OpenBarnyard PSP port handoff

Updated: 2026-11-25

Repository: https://github.com/Lime228/OpenBarnyardPSP.git

Working branch: psp-port

Upstream source branch: InfiniteC0re/OpenBarnyard:new-modcore

## Product goal and honest runtime boundary

The target is the original Barnyard game on PSP: original startup flow, assets,
menus, game states, rooms and gameplay, with platform changes only where PSP
hardware or APIs require them. Synthetic bootstrap screens are regression tools,
not a substitute for the game.

There are now two runnable PSP packages:

- OpenBarnyardPSPBootstrap is the diagnostic regression EBOOT.
- OpenBarnyardPSPGame is the original-game EBOOT. It starts the original
  AApplication/ARootTask chain and reaches the original six-entry
  AFrontEndMainMenuState2 presentation with retail GUI sections, font atlas and
  localized strings. Options opens the original two-entry `AOptionsState`
  dialog. New Game opens the original four-slot chooser.

The original-game EBOOT has been visually confirmed in PPSSPP through:

1. the retail legal screen;
2. the retail Bink/logo screen;
3. the original localized six-entry main menu;
4. the original localized Audio/Controls options landing screen.

The same original menu is runtime-confirmed with D-pad focus movement and Cross
activation through the retail `DialogInputMap`.

The original frontend now also runs a measured 3D slice: all eleven meshes from
`Terrain/frontend/Barn_L0Mod0.trb`, all 94 meshes from `Barn_L0Mod1.trb`, all
six grass meshes from `Barn_L0Mod2.trb`, the shipping `camera_loop` sampled
from `EnvFrontEnd_Cam.trb`, and the two-mesh `barnsign` object placed from the
retail `loc_barnsign` transform. The three additive `Barn_L0Mod3` meshes are
also resident with their original barn/cone night-light profiles. The complete
VIS-selected high-detail `Barnnorth_L0Mod0` through `Barnnorth_L0Mod3` section
adds another 141 source meshes as 55 exact material/texture groups backed by 54
textures. The original farmhouse, neighbour, lodge, beady, barn, cone and
night-light profiles retain their retail time windows. The same initial retail
VIS row now supplies complete low-detail BGbarneast, BGbarnwest, Hillbase,
Hilltop and Meadowsouth sections. In total, all 448 terrain source meshes are
resident as 149 bounded PSP models with 144 texture resources. Batching occurs
only where the original material and texture are identical; no original
geometry or world placement is removed.

The type-1 instance inventory reads the original 80-entry frontend model list
and all 5,806 retail locators. The initial VIS row selects 640 instances across
37 model types. A complete batch now converts all 37/37 types before any family
is integrated. All 640 locators are baked with their exact retail quaternions,
positions and scales into 41 PSP draw groups across seven bounded packs. The
packs expose 24 texture resources; deduplication occurs only inside each
verified family, and every material, alpha-mask and wrap binding remains exact.

This is a real original-game frontend milestone, but it is not a playable game
yet. The menu currently uses a bounded PSP implementation of the original class:
the original button construction, locale IDs, panels, colours, transforms and
focus are retained, while the complete world/instance/music/save closure and
downstream state transitions still need work. Options and New Game open
their original screens. Load Game, Bonuses, Antics and Quit return to the
main menu after recording the selection.

Current estimates:

| Scope | Estimate | Current boundary |
| --- | ---: | --- |
| PSP toolchain, CI and packaging | 90% | Premake, branded PBP, host tools, PSPDEV build and artifacts work; hardware release packaging remains |
| Original startup plus main-menu milestone | 99% | Legal screens, original startup movies, main menu, Audio and Controls options, original UI cues and menu music, camera, complete initial terrain VIS row, barn sign and all 640 instances run. Remaining environment ownership and hardware validation remain. |
| Complete playable-game port | Approximately 45% | Original startup, frontend, SS01 and the story pause menu run. All 31 original EnvMain terrain rows and their colliders are staged. Grounded movement, camera wall checks and row changes have run on routes from Barn through xroad to Forest and to barnnorth. EnvMain also has the original trees and farm objects. Quest progression, most minigames and interiors, gameplay audio and saves remain. This is a rough estimate of playable systems and original content coverage. |

## Non-negotiable repository rules

- Work on psp-port unless another branch is explicitly requested.
- origin is Lime228/OpenBarnyardPSP; upstream is InfiniteC0re/OpenBarnyard.
- Use InfiniteC0re-style Conventional Commits and split logical subsystems:
  fix(engine), feat(frontend), build(psp), docs(psp), and so on.
- Premake owns all project generation and build graph changes. Do not add a
  parallel CMake project.
- This fork is PSP-only. Windows host exporters are allowed; a Windows game
  target is not required.
- Retail data and converted local output stay ignored. Never commit anything
  below Game/ or Runtime/.

## Coding conventions

- Prefer existing Toshi types such as TBOOL, TINT, TUINT32, TSIZE and TUINTPTR.
- If a platform-specific type is necessary, preserve the original name and add
  the _PSP suffix.
- Use file-local static data/functions, not anonymous namespaces.
- Keep logical TSTATICASSERT checks. Only confirmed MSVC class-layout checks use
  TSTATICASSERT_SIZE.
- Allegrex is 32-bit little-endian. Do not serialize host size_t, host pointers
  or MSVC-only layouts.
- Prefer bounded arrays, fixed-capacity caches, offline conversion and explicit
  release over STL-heavy runtime conversion.

## Build architecture

Ports/PSP/premake5.lua declares three projects:

### OpenBarnyardPSPBootstrap

The diagnostic EBOOT remains a CI smoke target for PSP system, GU, input, audio
and bounded asset regressions. Its rotating objects/checkerboard/probe screens
are not retail game content.

### OpenBarnyardPSPGameSlice

A static library with the original root task, state controller, loader, menu
classes and their growing dependency closure. It keeps portability failures
small and reviewable.

### OpenBarnyardPSPGame

The runnable original-game target. It links the slice with the portable Toshi
core and PSP implementations, writes a linker map, produces EBOOT_GAME.PBP, and
uses the branded ICON0.PNG/PIC1.PNG plus MEMSIZE=2.

Important PSP platform implementations include:

- AppBoot_PSP.cpp: original g_oTheApp, bounded 20 MiB Toshi heap and original
  task chain;
- ARenderer_PSP and AGUI2Renderer_PSP: GU display, resource budget and original
  GUI rendering;
- AInputHandler_PSP: PSP controller events through the game input layer;
- AMoviePlayer_PSP: streamed original movies using the PMVF decoder and PSP audio;
- ACollisionModel_PSP: platform collision interface without x86 Opcode;
- PSP file, allocator, time, sync, thread, input and texture implementations.

## Current original frontend path

AppBoot_PSP creates the original application/root task and opens:

- retail Data/GUI/fonts.trb;
- retail Data/GUI/texsec.trb;
- retail Data/Locale/eng-uk.trb;
- retail Data/Options/Controls_Win.trb;
- PSP-converted PTEX files resolved from the original GUI material names.
- all eleven converted meshes and textures from the original front-end `Barn_L0Mod0` cell;
- all 94 original `Barn_L0Mod1` meshes, losslessly grouped into 36 PSP material draws with 34 shared textures;
- all six original `Barn_L0Mod2` grass meshes, grouped into one draw because all six use the same `grassmain` material and texture;
- all three original `Barn_L0Mod3` additive meshes with explicit barn/cone light profiles and the retail dawn/night fade schedule;
- all 141 original `Barnnorth_L0Mod0`-`Mod3` meshes, losslessly grouped into 55 PSP material draws with 54 shared textures and seven retail light-profile identities;
- all 49 `BGbarneast_L1Mod0`-`Mod4` meshes as 7 exact material/texture groups;
- all 34 `BGbarnwest_L1Mod0`-`Mod4` meshes as 5 exact material/texture groups;
- all 41 `Hillbase_L1Mod0`-`Mod3` meshes as 7 exact material/texture groups, preserving its one blended material;
- all 21 `Hilltop_L1Mod0`-`Mod2` meshes as 9 exact material/texture groups;
- all 48 `Meadowsouth_L1Mod0`-`Mod2` meshes as 15 exact material/texture groups;
- all 126 initial-row `fncw01`/`fncw02`/`fncw03` instances as three exact
  geometry groups sharing one byte-identical `fencewhite` texture, preserving
  every locator transform;
- all 71 initial-row `fncp01`/`fncp02`/`fncp03` instances as three exact
  geometry groups sharing one byte-identical `fencepicket` texture, preserving
  every locator transform;
- all 40 resident border/pigpen/end-fence instances as seven exact geometry
  groups retaining three original material/texture bindings;
- all 176 resident flower/leafy-plant instances from eight source models as
  nine exact alpha-masked groups; both `flwrsbrown` meshes are retained;
- all 86 resident rock instances from five source models as five exact groups
  with four textures, including the terrain-owned rock textures;
- all 97 resident farm-prop instances from eight source models as nine exact
  groups with seven textures;
- all 44 resident tree instances from three source models as five exact groups
  with four textures; every multi-mesh tree component is retained;
- the bounded original `camera_loop` as `frontend_camera.pcam`;
- the original two-mesh barn sign baked at `loc_barnsign`.

T2Locale converts the validated retail UTF-16 table to PSP GCC's native 32-bit
TWCHAR storage. T2GUITextureSectionManager validates the TRB header, section
pointer and bounded section count before creating materials.
AGUI2Renderer_PSP owns a fixed 16-entry texture cache and maps the original
800x600 logical GUI root to 480x272.

The Rekord_Black_26 atlas must remain 512x512 because fonts.trb stores glyph
coordinates for that exact atlas. Other frontend textures retain the default
256-pixel conversion cap unless a measured manifest exception is added.

Measured original-menu runtime with the complete initial retail terrain VIS row,
all seven exact instance sets, corrected D3D/GU camera-up boundary and original
dawn light schedule (report v22, CI run `45125882212`):

    phase=frontend-menu-selection
    heap_free=6985188
    heap_largest_hole=6783828
    heap_used=13976912
    render_main_current=11139958
    render_main_peak=11139958
    render_main_budget=16777216
    frontend_terrain_loaded=1
    frontend_terrain_meshes=11
    frontend_terrain_draws=11726
    frontend_terrain_pack_loaded=1
    frontend_terrain_pack_models=36
    frontend_terrain_pack_textures=34
    frontend_terrain_pack_draws=38376
    frontend_grass_loaded=1
    frontend_grass_models=1
    frontend_grass_textures=1
    frontend_grass_draws=1066
    frontend_glow_loaded=1
    frontend_glow_models=3
    frontend_glow_textures=1
    frontend_glow_draws=0
    frontend_barnnorth_loaded=1
    frontend_barnnorth_models=55
    frontend_barnnorth_textures=54
    frontend_barnnorth_draws=56498
    frontend_bgbarneast_loaded=1
    frontend_bgbarneast_models=7
    frontend_bgbarneast_textures=7
    frontend_bgbarneast_draws=7462
    frontend_bgbarnwest_loaded=1
    frontend_bgbarnwest_models=5
    frontend_bgbarnwest_textures=5
    frontend_bgbarnwest_draws=5330
    frontend_hillbase_loaded=1
    frontend_hillbase_models=7
    frontend_hillbase_textures=7
    frontend_hillbase_draws=7462
    frontend_hilltop_loaded=1
    frontend_hilltop_models=9
    frontend_hilltop_textures=9
    frontend_hilltop_draws=9594
    frontend_meadowsouth_loaded=1
    frontend_meadowsouth_models=15
    frontend_meadowsouth_textures=15
    frontend_meadowsouth_draws=15990
    frontend_instances_loaded=1
    frontend_instance_packs=7
    frontend_instances=640
    frontend_instance_models=41
    frontend_instance_textures=24
    frontend_instance_draws=43706
    frontend_hour=6.000000
    frontend_barnsign_loaded=1
    frontend_barnsign_meshes=2
    frontend_barnsign_draws=2132
    frontend_camera_loaded=1
    frontend_camera_frames=10
    frontend_camera_sample_rate=30
    controller_observed_buttons=00004040
    controller_nonzero_button_samples=14
    menu_focus=1
    menu_command_down_count=1
    menu_command_ok_count=1
    menu_activated_button=1
    menu_activation_count=1
    menu_close_count=0

The controlled one-process run used hidden PID `26644`, captured the upright,
fully faded original scene with the complete instance row in
`OpenBarnyardPSP_20261123_094529_492.png`, then stopped the same PID. The
512x512 font atlas is therefore currently acceptable, but the
figures must also be checked on real 32/64 MiB hardware.

The next controlled run navigates to main-menu item `2` with two Down presses,
activates it with Cross and reaches `frontend-options-ready`. The visible
options menu reports state `5`, focus `0`, one activation and one completed main
menu close. Its original localized `Audio`/`Controls` layout is captured in
`OpenBarnyardPSP_20261123_095855_084.png`; the same operation stops hidden PID
`16984`.

The original Audio and Controls dialogs are available in PSP CI build
`45228400700`. Both run the shipping grid widgets and use the localized text
from the staged game data. `Controls_Win.trb` supplies the dialog actions.
On the current PSP controller mapping, Cross confirms and Triangle cancels.
The background test waits for a visible dialog before capturing it or sending
the next command:

```powershell
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OpenBarnyardPSPGame -Capture
```

The hidden PPSSPP run with PID `31128` changed all three Audio rows and
restored them on Cancel. It then kept the Effects change from 204 to 153 on
OK. Controls restored inversion and sensitivity on Cancel, then applied both
on OK with sensitivity moving from 0.5 to 0.6. The run returned to the
original main menu. The Audio and Controls framebuffer captures are
`OpenBarnyardPSP_20261123_203556_334.png` and
`OpenBarnyardPSP_20261123_203626_710.png` respectively.

PSP CI build `45232500884` loads seven original UI cues from six retail mono
samples in `Data/Sound/Menu/ui.pbnk`. The source bank is `UI.fsb`. The
resident files contain 392,784 bytes of PPCM at 44.1 kHz. Main menu movement
and selection use the original harp samples. Options uses the original layered
confirmation, click, back and Speech slider cues. The mixer applies the
`Ingame` and `VO` category gains and submits 1,024-frame stereo blocks.

```powershell
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OpenBarnyardPSPGame -RequireMenuAudio
```

The hidden options run checked six original cue IDs, mixed 681 non-silent
blocks and returned from Audio and Controls to the main menu. A separate full
startup run on the same EBOOT completed NickMovs, THQ, BTE and Attract with
zero PCM underruns and reached the main menu. All four movies played the full
queued PCM length. NickMovs presented 150 of 151 frames and the other three
presented every frame.
The bootstrap built from the same commit passed the stereo, ADPCM, GUI,
managed cue and stream checks with zero stream underruns.
The frontend heap reported about 6.25 MiB free. PPSSPP game volume stayed at
zero, so sound quality and the reported crackle still need a listening check.

The game now streams the original `MUSIC_START_SCREEN` cue from
`Data/Sound/Menu/start_screen.padp`. The cue starts when the original main
menu is inserted and uses the retail loop while Options is open. The live
Music slider controls the stream through the original Music category.
The mixer keeps two 4,096-frame PCM pages and distinguishes a pending
prefetch from a failed read.

```powershell
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OpenBarnyardPSPGame -RequireMenuAudio -RequireMenuMusic
```

CI run `45235089627` supplied the EBOOT used for this check. The muted PPSSPP
session followed the track through Audio and Controls back to the main menu.
The Music slider changed the gain from 502 to 702 per mille and Cancel
restored 502. The track crossed its 56.89-second loop boundary with
`menu_music_loops=1` and `menu_music_underruns=0`. The diagnostic artifact
from the same run also passed its PCM, ADPCM and stream checks.

CI run `45353245888` supplied the New Game EBOOT. The main menu pushes the
shared original `AFrontEndNewGameSelectState` with four empty slots, its
retail layout, labels and button sounds. The New Game check moves through all
four slots, selects the fourth, checks that the shared sequence reader opens
all 21 tracks in the original `SS01_start.tso`, then returns on Triangle.
The chooser remains available until the scene and actor controller can play
the sequence. This check writes no save data.

```powershell
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OpenBarnyardPSPGame -CheckNewGame -RequireMenuAudio -Capture
```

The original New Game loader selects `Data/ScriptedSequence/SS01_start.trb`
and its TSO, streams the `ss01` terrain from `Dummy`, and uses
`SS01_cameraB` plus `SS01_actorB` for the camera and actor controls. The
offline batch converted all 49 terrain files from the initial VIS row.
These retain 1,652 source meshes as 420 groups and total about 13.4 MiB before
sharing textures across packs. The same-name, byte-identical texture audit
found 149 distinct textures across the 403 emitted texture files. The
animation cache already has all 100 clips from the SS01 camera, actor rig,
Farmer, Freddy, Otis and pig.

`inventory_retail_sequence.py` derives the resource list from the sequence
TRB, TSO and packed symbols. `SS01_start` declares 21 script tracks, 19
model types, 21 key libraries and 22 material libraries. The manifest-driven
model batch converted all 19 types from `lib_ss01.trb`. It produced 18
skinned models with skeletons, the barn door with its two original meshes,
and 20 shared textures. The runtime files for this batch occupy about 2.46 MiB
on disk. The packed Otis and barn door geometry dumps match their standalone
exports. Header and bone-count checks passed for 148 cached model clips.
`ConvertRetailSS01.ps1` regenerates the sequence manifest, models and terrain
in one pass. The original TSO specifies two voice lines for actor 15. FMOD
substream indices 1 and 2 map to entries 2 and 3 in the offline FSB report.
The same command packages both original PADP streams under `SS01/Voice`
when the FSB encode report is available.
Scene loading, script dispatch through the original `ASSeq` and input for
the transition from the New Game chooser still need implementation.
The PSP renderer exposes front-end world load and unload independently of the
display lifecycle. The unload frees the terrain, instances and sign between
frames and refreshes the memory counters. The `-SS01TerrainDirectory` staging
option enables a residency check from the slot chooser. It releases the
menu world, loads the entire `Dummy` terrain and restores the menu. Run
`TestOriginalOptions.ps1 -CheckNewGameTerrain` to verify counts and memory
release. PPSSPP build `63bbb2fd` loaded 420 mesh groups and 148 shared
textures. The terrain used 6,771,798 bytes of the render budget and left
9,057,436 bytes free on the game heap. All terrain render allocations were
released before the menu was reloaded. The chooser still owns the transition
until the sequence state is ready.

Actor 14 binds `CH_Cam` and `CH_CamT`, sets FOV to 50 and near clip to 0.8,
selects the `Barn` VIS row and calls `SS01_shot01a_cam01a` for the first shot.
The sequence inventory records these commands and all 30 referenced camera
clips. All 30 are present in the local `SS01_cameraB` animation cache.
`ConvertRetailSS01.ps1` prepares both camera VIS rows in addition to `Dummy`.

The optional opening build stages `SS01/Opening` with the original `Barn`
row. The chooser releases the menu world and loads 382 terrain meshes and
130 shared textures. The first two original camera clips contain 63 and 61
sampled poses. The master track cuts at 4.4 seconds and ends the second shot
four seconds later. The preview follows the `SS01a` stream's playback clock,
stops it at the end of this span and holds the last pose. Triangle releases
the opening resources and returns to the main menu. PPSSPP build `6d9065ad`
cut at 4,411 ms and stopped the narration at 8,405 ms with no stream
underruns. The first two rendered opening frames and settings round trip
were checked using an isolated muted emulator configuration.

The sky uses the original normal-weather `morning` profile from
`GameTimeFXSettings.trb` and a PSP-sized copy of
`sky_sunny_16.tga`. The PSP renderer draws both layers before the terrain
using camera orientation with zero translation. The original cloud rotation
speed comes from the same profile. Full sequence dispatch, the remaining
weather effects and the rest of scene audio still need runtime integration.
Save data remains untouched.

The original `SS01_actorB` root track binds both birds, Farmer and Bull to
their named `CH_Actor_*` bones before the first cut. `SS_Sbird1` and
`SS_Sbird2` have animations in both opening shots. `SS01_Farmer` and
`SS_Bull` start their selected animations in `SS01_shot01b_cam01b`.
The sequence inventory records all 16 initial bindings and the pause
preceding each animation. All ten opening animation files for the rig,
camera and four actors matched the local PANM headers.

`ConvertRetailSS01.ps1` derives the opening actor set from the script's track
IDs and socket commands. It reads geometry and material textures from
`lib_ss01.trb`, then samples the original model and key libraries. It checks
the full bone names and hierarchy before pairing animation with mesh data.
`StageOriginalGame.ps1` copies the 23 generated actor files, 510,364 bytes
at the default texture size. The renderer samples the root rig and actor
poses using the same shot progress as the camera. It uses two bird meshes
in the first shot and five meshes in the second shot, with a shared bird
texture. The 4,755 resident animated vertices fit the existing 8,192 vertex
budget. The clips fit the existing 2 MiB animation sample budget. The
count limits now allow a second bull mesh and ten rig, bind and pose
instances for the opening.

PPSSPP validated build `efe9cfa0` from GitHub Actions run `45599722924`.
The report recorded 2 and 5 submitted skin meshes at the two shots, the
voice cut at 4,411 ms, and zero stream underruns. The two birds are visible
in captures from both shots. The build returned to the original menu after
Triangle and passed the options round trip. PSP hardware performance and
matching the retail skin lighting remain unverified.

The original `Install` remains the input for processing. The runtime reads
the retail TSO directly for the New Game sequence. Some asset containers,
including the packed Direct3D meshes, need conversion to PSP buffers before
staging. Other game resources are integrated as the PSP runtime gains the
corresponding loaders and game systems.

The opening now reaches `SS01_shot01c_cam01c`, from 8.4 through 13.03
seconds. It keeps the `Barn` visibility row, sets the near clip to 0.5
and animates the rig, Bull and `ss_quadcow`. The PSP actor cache releases
models and textures outside the next shot and reuses Bull's geometry across
the second cut. The birds' original tracks end with `Hide` at this cut.
PPSSPP verified skin draws of 2, 5 and 4 in the three shots on build
`cbdf5500` from Actions run `45603085574`. The third shot starts at 8,405
ms on the voice clock and the last pose holds at 13,049 ms with no stream
underruns. The earlier two-shot package still runs with the same EBOOT.
The third-shot capture is in `Runtime/OriginalSS01ThirdShotValidation`.

`ConvertRetailSS01.ps1` exports all 30 camera clips in `SS01/CameraSequence`
alongside the first three runtime clips. The 17th clip is a loop
(`SS01_GUI_idle`) while the original `UI Player_select` command waits
for gender, skin and name. The master then resets its voice clock using
flag 4. The final shot switches to `BeadyIntDay`; the previous 29 cameras
use `Barn`.

The opening package now has the 16 timed shots before that UI gate.
Six resident actor slots cover the 13 models used across the shots.
The fourth shot peaks at 11 skin meshes and 10,652 animated vertices.
The PSP skinning path computes the current-pose and inverse-bind matrix
product once per bone and reuses it in both vertex influences. Its limits
are 11 resident skins, 12,288 animated vertices and 2 MiB of decoded
animation samples. The original `ss_quadcow` `pose_01` loops on its
own clock in shot four. The runtime checker reads the actor index and
matches draw counts across all shots, including the short cuts.
PPSSPP build `eda4dea4` from Actions run `45607190132` drew all 16
expected actor sets and held at 50,456 ms on the original `SS01a`
clock with zero underruns. The screenshot and EBOOT are in
`Runtime/OriginalSS01PreUIValidation`. The checker confirmed that live
animated vertices and animation sample bytes return to zero on menu
entry. The separate bootstrap from run `45607354346` passed its skinning
and animation-budget checks. Hardware frame time and retail skin lighting
still need verification.

`ConvertRetailSS01.ps1` also exports the original character creation hide
atlases into `SS01/CharacterSetup`. The 14 sections use their original
coordinates from `Data/GUI/texsec.trb`. The male atlas comes from
`lib_ss01.trb::gui_by_ssequi_TTL` and the female atlas from
`lib_startup.trb::gui_hud_TTL`. Both stay at 256 by 128. Staging with
`-SS01CharacterSetupDirectory` enables the original native `ASSeqUI`
after the first narration. It uses the original `SS01_GUI_idle` camera,
localized gender, hide and name pages, and the three original VOs from
`SS.fsb` (substreams 47 through 49). The confirmation retains the gender,
costume and name in memory for the next phase.

PPSSPP build `857604c6` from Actions run `45653038789` verified all three
pages, gender 1, the original costume cycle from 2 to 5, a localized name
edited to one letter, and confirmation through the original grid. The
three voice substreams started and the test returned to the menu. The
captures and the tested EBOOT are in
`Runtime/OriginalSS01PlayerSetupValidation`.

The character creation background retains the last animated poses from
shot 16 while the original idle camera runs. All ten idle actor clips
and the female actor-18 replacement clip exported successfully in the
host preflight. The complete idle cast totals 22,641 animated vertices.
The in-menu preview still uses the frozen cast to fit the 12,288-vertex
budget.
`CharacterSetup/Costumes/player_costumes.json` records the original
`Skins.Tex` entries for both actor-18 models. Fourteen PSP texture files
retain their retail indices and material targets, with lighting profile
names preserved for the renderer.

Confirming `Player_select` with the continuation staged resumes the
sequence at retail shot 18. The pack contains all 13 timed cameras and
the `SS01b` voice stream. The runtime follows the voice clock while it
plays, then advances the final fraction of a second with the game clock.
It uses `Barn` for shots 18–29 and swaps to `BeadyIntDay` at shot 30.
The interior has 54 meshes and 46 shared textures. The final shot stays
visible until Cancel while the transition through `AGameLoader` is ported.

The two cast packs use the original male and female actor-18 models and
their animation clips. They take about 5.1 MiB together on the Memory
Stick. The runtime loads one pack, keeps the cast for the current shot
resident and binds the chosen original costume texture to the player
material. The exporter measured up to 8 meshes and 10,574 male or
11,183 female animated vertices in a shot. The retail costume lighting
profile names are available in the manifest for later renderer work.

PPSSPP build `c561c2e1` from Actions run `45657467131` reached all 13
continuation shots with each player model, costume index 5 and a name
edited in the original UI. Both runs reported zero voice underruns and
released all animation vertices and clip samples on return to the menu.
The tested EBOOT, runtime data, screenshots and both validation logs are
in `Runtime/OriginalSS01ContinuationValidation`.

Build `4187fa2a` fixes the 3D texture scale and uses bilinear sampling.
The before and after captures in `Runtime/OriginalSS01TextureValidation`
used the same 979 staged inputs, verified by SHA-256. The roof, walls and
slopes lost the dense stripes and speckles that came from overscaled UVs.
The PSP terrain textures still contain one level per texture and some fine
details remain aliased at a distance. Use `-OpeningOnly` for an SS01
graphics check and the return to the menu.

```powershell
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalSS01OpeningValidation -SS01OpeningDirectory Game/BarnyardPC/Workspace/SS01/Opening
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalSS01OpeningValidation -CheckNewGameOpening -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -Capture
```

```powershell
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalSS01PlayerSetupValidation -SS01OpeningDirectory Game/BarnyardPC/Workspace/SS01/Opening -SS01CharacterSetupDirectory Game/BarnyardPC/Workspace/SS01/CharacterSetup
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalSS01PlayerSetupValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -Capture
```

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalSS01ContinuationValidation -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup"
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalSS01ContinuationValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -Capture
```

Repeat with `-PlayerGender 0` to exercise the original male model.

### Main game entry

After SS01, `AGameLoader::LeaveScriptedSequence` returns to the sim by
loading `lib_maingame`, `EnvMain` and the profile's player unit through
`LoadMainGameImpl`. The original new-game goal `park2_goals_playerstart`
comes from the `INetwork` symbol in `Data/Networks/park2.trb`.
`inventory_retail_sim_start.py` verified that goal in area 105 and the
initial `Barn` row from `EnvMain.trb` (six high LODs and 15 low LODs across
the 54 terrain sections). The report keeps the stored source coordinates
and facing. The engine resolves the final Y against gameplay collision.
`ConvertRetailMainGameTerrain.ps1` drives the inventory and converts all
62 row model files from the original install. The initial packed map in
`EnvMain/TerrainPack_Barn` has 388 dawn-visible mesh groups and 128 shared
textures totaling 5,216,526 bytes. The original row contributes 394 groups
before applying the initial light visibility.
The terrain VIS export also reads each section's original collision file.
With host tools from build `23c28f12`, `sim_start.json` lists 31 original
collision TRBs. The host symbol check found the original `Collision` and
`CollisionTree` in all 31. The six high-LOD sections in the initial
`Barn` row reference 332,144 bytes of source TRBs. The desktop loader
queues these colliders when it enters the corresponding high LOD.
`SpawnSimPlayer` spawns the `player` unit and applies the saved gender and
costume.
`APlayerSteer::PlaceAtNamedGoal` resolves the original goal and uses
collision for placement in Toshi's Y-down world.

The optional EnvMain start package stages the original `park2.trb` and
six original collision TRBs byte for byte. Its generated `initial.pscl`
lists the collision files for the initial `Barn` row. At the end of SS01,
the PSP engine reads `INetwork` and the six `Collision` symbols directly
through `TTRB`. It reads the spawn and facing from the original goal and
checks the ground at that point using the area's short terrain ray. The
static query covers 5,559 original triangles and uses the +90° X
rotation applied by `ATerrainInterface::CreateModelInstance`. With only
the start package staged, the final SS01 shot remains visible after the
ground check.

Build `d4aa9a92` from Actions run `45664043946` passed the complete SS01
walkthrough in PPSSPP. The guest read area 105, the original position and
facing, and ground Y `-8.363581`. The host check independently resolved
the same Y against triangle 525 of `Barn_col.trb`. All seven staged TRBs
match their installed source files by SHA-256. The verified EBOOT and the
before and after reports are in `Runtime/OriginalEnvMainStartValidation`.

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalEnvMainStartValidation -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup" -MainGameDirectory Game/BarnyardPC/Workspace/EnvMain
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainStartValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart
```

`package_retail_sim_player.py` follows the original `lib_maingame`
player declarations. It prepares the standalone gameplay models
`americanM_anims` and `americanF_anims`, their two mesh groups per
gender, the seven original costume libraries for each model, and 98 male
plus 109 female base animation clips. The manifest keeps the original
animation names, sets and transitions. The existing PANM baker handles
the base clips. The ten overlay clips per gender still require support.
The same manifest reads the original `player` entry from
`Data/Units/AllUnitTypes.trz`. It keeps the `AUnitPlayer` class,
`AAlienSteer` data and control binding to `NormalBarnyard` for
`ASimState`. The runtime already stages the original
`Data/Options/Controls_Win.trb` with all 21 `NormalBarnyard` bindings.
The desktop sim targets the player proxy through
`AGTAStyleCameraHelper`.

```powershell
python Ports/PSP/Tools/package_retail_sim_player.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Player
```

Adding `-MainGameScene` stages the first rendered EnvMain scene. After
SS01, the PSP controller replaces the slot chooser with
`ASimState_PSP`. The state releases the SS01 resources before loading the
original `Barn` terrain, dawn sky, initial terrain collision and selected
gameplay player model. The player uses the selected costume and the
original `Idle`, `Walk` and `Run` loops. New `PSPL` version 2 packs
carry the unladen steering traits from `AllUnitTypes.trz`. Version 1
packs still load with their idle loop.

`NormalBarnyard` routes the left stick to the original camera-relative
input thresholds. The PSP grounded path uses the original acceleration,
braking, turning rates and measured-speed animation thresholds. It
samples the two foot contacts against the resident terrain collision
TRBs. For walls it sweeps the lower and upper player spheres from
`APlayerSteer::SweepAndSlide`, tests the original triangles with
`TMath::SweptSphereVsTriangle` and uses `TMath::SlideAlongPlane` for
the remaining horizontal movement. Mesh and 32-triangle block bounds
serve both the wall sweeps and the foot rays. The bounded index uses
about 17 KiB for its blocks and keeps the vertices and indices in their
original TRBs. The camera retains the original follow position, height
offset, pitch and FOV. It keeps the free orbit for steering and shortens
the rendered orbit against the resident terrain. The obstruction query
uses the 0.43 m and 0.2 m spheres and ignored terrain groups from
`AGTAStyleCameraHelper`. Airborne motion, the retail pitch response,
colliders owned by movable objects, animation blending and the pause
menu remain.

The EnvMain terrain batch also exports the original instance locators.
`envmain-instances.json` uses the type-0 table from `AGameLoader` and
includes the always-visible `undefined` cell. It identifies 1,239 static
instances from 45 models in the initial VIS row. The original regrowth
manager owns the locators that this table excludes. The batch bakes the
static instances from their source transforms and shares their original
textures. `-MainGameInstances` stages the combined pack with 445 mesh
groups and 152 shared textures. Both EnvMain variants begin at 06:00 and
omit the six light-cone meshes that retail turns off by 05:30. The
source terrain manifests keep those materials for later time-of-day work.

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalEnvMainInstancesValidation -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup" -MainGameDirectory Game/BarnyardPC/Workspace/EnvMain -MainGameScene -MainGameInstances
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainInstancesValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -Capture
```

Add `-CheckMainGameMovement` with a v2 player pack to drive a half-tilt
walk and a full-tilt run through PPSSPP. The check reads the avatar and
camera positions, verifies the two original movement loops and confirms
that releasing the stick returns the avatar to idle at the new position.
`-CheckMainGameCollision` holds the stick towards the original wall
behind the spawn, checks that the player stays outside its plane under
continued input, then uses diagonal input to check sliding along it.
`-CheckMainGameCamera` also checks which side of the wall the render
camera occupies and its return to five metres in the open yard.

Build `a33be3b3` from Actions run `45710259331` passed two upright
terrain-only walks through SS01, one for each original player model.
The combined dawn pack with 1,239 instances drew 200 terrain and
instance groups, two sky draws and two player meshes from the start
camera. The full run peaked at 13,764,048 bytes out of the 16,777,216-byte
renderer budget, returned on Start and released the player's animation
buffers. The full scene screenshot `envmain-barn.png`, runtime and
validation log are in `Runtime/OriginalEnvMainInstancesValidation`.

Movement build `c60b0e88` passed Actions run `45713697448`. In the
combined dawn scene, the female model walked 0.57 m, ran another 1.20 m
and stopped at `(19.065813, -8.425559, -34.109749)`. The male walkthrough
used the current two-second test holds and recorded 0.92 m walking and
2.13 m running to `(19.050138, -8.431163, -32.826515)`. In both runs the
camera moved with the actor, the report recorded all three motion loops
and peak renderer use across both runs was 13,764,048 bytes out of
16,777,216. Start returned to the original menu and live animated vertices
dropped to zero. The EBOOT, screenshots and reports are in
`Runtime/OriginalEnvMainMovementValidation`.

Player collision build `32899e66` passed Actions run `45716936993`.
The combined walkthrough still walked and ran in the original yard,
stopped at Z −40.41 while pushing toward the wall, and travelled
0.69 m along it on diagonal input. After sliding, the report recorded
97 contact steps and a peak of 13,764,048 renderer bytes. The first test
also exposed the old camera clipping into the roof. The screenshot and
logs are in `Runtime/OriginalEnvMainCollisionValidation`.

Camera build `5c248f3b` passed Actions run `45717938105` and the same
complete walkthrough in PPSSPP. The player stopped at Z −40.41 and slid
0.68 m along the wall. The camera retracted to 1.00 m, stayed in front of
the wall, then recovered to 5.00 m as the player ran back into the yard.
Peak render use was 13,764,048 out of 16,777,216 bytes. Start still
returned to the original menu and released the animation vertices.
The EBOOT, captures and logs are in `Runtime/OriginalEnvMainCameraValidation`.

```powershell
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainCameraValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -CheckMainGameMovement -CheckMainGameCollision -CheckMainGameCamera -Capture
```

### Initial EnvMain visibility transitions

The original `ATerrainInterface::GetSectionPlayerIsIn` keeps the current
visibility section while its collision still intersects a downward ray from
the camera, then checks the resident sections in VIS order. The PSP uses
the same 100 m query against the original collision TRBs. The optional
`rows.psvs` describes which visual rows are staged and lists the exact
high-LOD colliders for each row. A version 2 `initial.pscl` adds a
catalogue of the collider files with their original VIS ordering. Each
transition keeps the shared files, unloads outgoing files and loads the
remaining files required by the new row. Version 1 keeps the original set
resident and changes its active mask. Runtime directories without
`rows.psvs` still use Barn.

The row exporter uses the original high- and low-LOD tables, material
libraries and static instance locators for each row. Barn, barnnorth and
xroad use 445, 358 and 387 draw groups respectively with the combined
instance packs. The renderer releases the old pack before loading its
replacement in the same heap. A failed collider load restores the
previous collision set before the renderer changes rows. A failed visual
load restores both the previous collision and visual sets. Row swaps
load synchronously during the gameplay update. The same renderer and
collider catalogue support the full batch of gameplay rows below.

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\Tools\ConvertRetailMainGameTerrain.ps1 -VisibilityRows xroad,barnnorth
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalEnvMainVISValidation -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup" -MainGameDirectory Game/BarnyardPC/Workspace/EnvMain -MainGameScene -MainGameInstances -MainGameVisibilityRows xroad,barnnorth
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainVISValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -CheckMainGameRegions -Capture
```

Run the same walkthrough with `-CheckMainGameCrossroads` in place of
`-CheckMainGameRegions` to follow the original road from Barn to xroad.

Build `fdc733f1` passed PSP Actions run `45798259183`. The hidden PPSSPP
walkthrough reached barnnorth with mask `03`, returned to Barn with
`3f` and recorded two completed swaps. A second walkthrough reached
xroad on foot at `(53.519112, -0.782771, -47.110336)` and enabled its
five high colliders with mask `3d`. It loaded 387 draw groups and 125
textures. Both runs reported zero swap failures and a peak of 13,764,048
out of 16,777,216 renderer bytes. Start returned to the original menu
and released the active animation vertices. The EBOOT, screenshots and
logs are in `Runtime/OriginalEnvMainVISValidation`.

### Streamed collision cells

`xroad` uses five original collider files. `xroadeast` keeps those five
and adds `Forest_col.trb`, which occupies 24,256 bytes of decoded TRB
sections. The original VIS and collision audit covered all 31 rows with
collider files. The source maximum is seven active files, and the
heaviest row is Beady with 273,504 bytes of TRB sections and 5,729
triangles. These figures exclude allocator bookkeeping and the bounds
index. The runtime caps the resident slots at seven and rebuilds its
bounded index after a swap.

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\Tools\ConvertRetailMainGameTerrain.ps1 -VisibilityRows xroad,barnnorth,xroadeast
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalEnvMainStreamingValidation -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup" -MainGameDirectory Game/BarnyardPC/Workspace/EnvMain -MainGameScene -MainGameInstances -MainGameVisibilityRows xroad,barnnorth,xroadeast
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainStreamingValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -CheckMainGameCrossroads -CheckMainGameCollisionStreaming -Capture
```

Build `4073d80a` passed Actions run `45801545163`. The hidden PPSSPP
walkthrough went from Barn through xroad into xroadeast and back to
xroad. The payload rose from 164,544 to 188,800 bytes on entry to
xroadeast, then returned to 164,544 bytes. The peak was 267,360 bytes
at Barn, and the render heap peaked at 13,764,048 out of 16,777,216
bytes. The runtime reported three completed swaps and zero failures.
The EBOOT and logs are under `Runtime/OriginalEnvMainStreamingValidation`.
The xroadeast screenshot also shows that foliage from a static instance
can obscure the follow camera.

### Complete EnvMain asset batch

`ConvertRetailMainGameTerrain.ps1 -AllVisibilityRows` builds all 31
original terrain rows with colliders. It shares a terrain model conversion
only when its source and material library agree, and bakes the selected
original instance placements separately for each row. The instance
batch exports each source model and texture once per invocation.
`-ReuseConvertedModels` can seed the batch from existing same-width
EnvMain conversions from this install. Run without it to rebuild source
models after changing the install or the terrain conversion.

All 31 rows passed host packaging and fit the runtime tables. Barn has
the largest mesh and texture counts at 445 and 152. Pondjunk contains
the largest combined PMES/PTEX payload at 11,663,964 bytes on disk.
`-MainGameAllVisibilityRows` stages the full catalogue and its original
colliders. It activates only the six initial files on entry to Barn.

```powershell
$ss01 = 'Game/BarnyardPC/Workspace/SS01'
.\Ports\PSP\Tools\ConvertRetailMainGameTerrain.ps1 -AllVisibilityRows
.\Ports\PSP\StageOriginalGame.ps1 -SkipConversion -BuildDirectory <CI-artifact> -RuntimeDirectory Runtime/OriginalEnvMainAllRows -SS01OpeningDirectory "$ss01/Opening" -SS01CharacterSetupDirectory "$ss01/CharacterSetup" -SS01AfterCharacterSetupDirectory "$ss01/AfterCharacterSetup" -MainGameDirectory Game/BarnyardPC/Workspace/EnvMain -MainGameScene -MainGameInstances -MainGameAllVisibilityRows
.\Ports\PSP\Tools\TestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalEnvMainAllRows -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -CheckMainGameCrossroads -CheckMainGameCollisionStreaming -CheckMainGameForest -Capture
```

The full staged runtime occupies 409,081,253 bytes before test logs and
captures. Verification matched all 31 staged collider files byte for byte
against the install and every active collision mask against the original
VIS. The PPSSPP walkthrough reached Forest through Barn, xroad and
xroadeast. It loaded 304 draw groups, 105 textures and 180,704 decoded
bytes across the four resident colliders. It reported three swaps and no
load failures, with peak renderer use of 13,764,048 bytes out of 16,777,216.
On the pre-pause build, Start returned to the original menu and released the
animation vertices.
The capture `envmain-forest.png` and both logs sit beside the EBOOT in
`Runtime/OriginalEnvMainAllRows`.

### Original story pause

Start pushes the original `AStartMenuState` while EnvMain is active. The world
draws behind the original menu without advancing the player, camera or sky.
Resume and Start return control to the player. Options pushes the same
original Audio and Controls states that the frontend uses. Quit opens the
original `AMessagePopupState` with No selected. A Yes response returns to the
frontend and releases the gameplay animation buffers.

```powershell
.PortsPSPToolsTestOriginalOptions.ps1 -RuntimeDirectory Runtime/OriginalGameplayPauseValidation -CheckNewGameOpening -OpeningOnly -RequireOpeningSky -RequireOpeningVoice -RequireOpeningActors -CheckCharacterSetup -CheckContinuation -CheckMainGameStart -CheckMainGameScene -CheckMainGameInstances -CheckMainGameMovement -Capture
```

The pause check uses the single background PPSSPP runner. It checks that
`sim_updates`, the player and camera positions, and the terrain row stay
fixed across the stick input while rendered frames advance. It exercises
both resume paths, Options, the default No response and the confirmed exit.
Build `7df718b5` passed the original startup, SS01, character creation,
walking and the pause flow in PPSSPP. The frontend returned with zero live
animation vertices and zero animation sample bytes. The renderer peaked at
13,764,048 of 16,777,216 bytes. The all-row runtime and its captures
`envmain-pause.png` and `envmain-quit.png` are in
`Runtime/OriginalGameplayPauseValidation`. The build is from
[PSP run 45963666268](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/45963666268).

### Original story population inventory

`inventory_retail_sim_population.py` reads all 109 base animal spawns and 150
quest-tier overrides from the original `AnimalSpawn.trb`. It follows the
TRB pointers and resolves names through the original string tables. The output
records network goals, time-of-day flags, behaviour, animation and quest markers.

```powershell
python Ports/PSP/Tools/inventory_retail_sim_population.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Runtime/TestTemp/OriginalSimPopulation
```

`AGameLoader` populates the initial daytime world and selects Act 1, Tier 1.
The PC tier data names `Miles Welcome` as its only quest. The original spawn
record references the `park2` goal `miles_intro` and behaviour
`milesidlesnap_a1t01`. `AAnimalPopulationManager::PlaceUnit` gives the
active quest locator precedence, so the PSP reads `ql_a1t01_miles` directly
from `envmain_skel.trb` and applies the original Z-up-to-world transform.
The network goal remains the fallback.

`ModelTypes/miles.trb` selects `sim_miles`. The batch exports the two original
material meshes, a 46-bone skeleton, two textures from `barnsim_common.ttl`
and seven base clips. The PSP stage uses the original default `idle_lp`
binding, which points to `listen`. `-MainGameAnimals` stages this pack and the
two unmodified source TRBs with the normal EnvMain runtime.

```powershell
python Ports/PSP/Tools/package_retail_sim_animals.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Animals
```

`inventory_retail_interactions.py` resolves 555 original interactions and
2,068 shared activities. `Miles Welcome` uses source record 561, with 27
activity references from the player trigger through the quest completion.
The data contains ten speech activities, original actor staging, fades,
camera and bubble controls, and three loading-picture unlocks. Its first speech
references `QuestVO.fsb` substream 846. The existing PCM batch already
contains `Data/Sound/FSB/QuestVO.fsb/000846-00-0.padp`.

```powershell
python Ports/PSP/Tools/inventory_retail_interactions.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/interactions.json
```

The PSP world now accepts the original Interact input within the retail
2.5 m target radius around Miles. It stops player movement and shows the
ten localized dialogue lines in the original speech dialog. The first
line plays QuestVO 846. Interact or OK advances the lines. The scene uses
`ql_a1t01_conv_miles` and the original `ConvPoint_01` rig. Its speaker
bones position the player and Miles and select the authored shots as they
speak. The converter reads the four one-second fades from the original
activities. The PSP uses the game-state overlay and swaps the camera and
both actor transforms at full black. The first reply begins after the
opening fade in. Interaction and movement resume after the last fade in.
The actor speaking animations and bubble transitions are future work.

```powershell
python Ports/PSP/Tools/package_retail_miles_welcome.py --tmdl <TMDL.exe> --install Game/BarnyardPC/Install --locators Game/BarnyardPC/Workspace/EnvMain/envmain-locators.json --quests Game/BarnyardPC/Workspace/Quests/story-quests.json Game/BarnyardPC/Workspace/EnvMain/interactions.json Game/BarnyardPC/Workspace/AudioBanks/Encoded Game/BarnyardPC/Workspace/EnvMain/MilesWelcome
python Ports/PSP/Tools/package_retail_sim_animals.py --tmdl <TMDL.exe> --tier 2 Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/AnimalsTier2
```

`StageOriginalGame.ps1 -MainGameAnimals` picks up the dialogue catalog and
voice from that workspace. Use `sim_miles_welcome_line` to identify the
active line in the runtime log. The reported camera and actor coordinates
follow the staged scene. Earlier dialogue catalogs still open in the
roaming camera. Catalog version 2 retains camera staging with immediate
transitions. Version 3 appends the four original fade durations. Both
staged versions require TMDL static rig bones through `-psp-animation-info`.

The dialogue report now lists Missions, Text Messages and Inventory from the
original `enableinstructionscreen` activities in script order. These unlock
pictures for later simulation loads. `package_retail_instruction_pictures.py`
converts the entire original loading table, including these three pictures
in all six languages. The 468 PTEX tiles are in the local workspace. The
game build with the conversation fades passed PSP CI at `b1de7481` and was
staged in `Runtime/OriginalMilesFades` with its version 3 dialogue catalog.

`inventory_retail_quests.py` exports the quest definitions and progression
order to `Workspace/Quests/story-quests.json`. The PC `Miles Welcome` quest
occupies Act 1 tier 1 by itself. Tier 2 contains `Ben Welcome`, `Pig Apple Pie`
and `Duke Farmer Alert` in that source order. Pass the catalogue with
`--quests` to bake a version 4 dialogue pack with this transition and the three
loading picture flags. Bake all three actors with `package_retail_sim_animals.py
--tier 2`, targeting `Workspace/EnvMain/AnimalsTier2`. `StageOriginalGame.ps1`
copies their models, marker and idle clips when the dialogue requires them.

At full black before the final fade in, the first quest despawns quest Miles
and enables Ben, Pig and Duke at the original `ql_a1t02_*` locators. The
three actors reuse the distance-gated pose updates, original markers and
ground shadows. The runtime report records `sim_story_tier=2`,
`sim_loading_pictures=0f` and `sim_quest_animals=3` after the transition.
The loader still needs to select from the unlocked pictures on later game loads.

Run the same conversation baker with `--introductions-tier 2`, `--quests`
and the rig inputs, targeting `Workspace/EnvMain/Tier2Introductions`. It
resolves the three player-triggered offers and their original conversation
locators, then exports 8 lines for Ben, 9 for Pig and 11 for Duke along with
their original QuestVO cues. Catalog version 5 carries localized speaker
names and the script points for quest assignment and completion. The
shared PSP conversation state loads the offers from `Data/Interactions/Tier2`.
Ben and Duke complete at their original dialogue cues. Pig's introduction
assigns the apple pie quest.

`inventory_retail_quest_bindings.py` joins `story-quests.json` with
`interactions.json`. It records the activity indices in script order and
resolves named requirements and quest triggers. The retail copy has 555
interactions and 79 of its 84 quest definitions have direct bindings.
The remaining five definitions stay in the catalogue for review with the
original quest scripts. All named requirement references resolve.

The second-tier offer build passed PSP CI at `0c9ab588`. Its local runtime
is staged in `Runtime/OriginalTierTwoQuests`.

`--followups-of 'Pig Apple Pie'` on the dialogue baker extracts all eight
player-triggered follow-ups, records their original conditions and action
indices, and retains their camera rig and speech cues. The separate cooking
inventory exports all 32 recipes and 16 ingredients. The original apple pie
uses two apples and one flour, with the quest reference and original dish ID
in the catalogue.

`package_retail_recipe_rocks.py` takes the EnvMain locator dump, the cooking
catalogue and the exported apple pie conversations. The original growth
table selects `readrock.trb` and the `readrock_*` prefix. The pack contains
32 authored placements, the rock and recipe page textures, the original
interaction range and the first recipe's locale IDs. Staging also installs
the two original replies for the rock requirement.

After interacting with a rock, the PSP shows the original recipe page
texture and ingredient names. The first collection unlocks apple pie and
removes the selected rock. When the player returns to Pig, original scene
428 acknowledges the recipe and completes the first quest element after
its last line. Scene 429 is the original reminder before collecting it.
The rock carry and drop animations, ingredient models inside the book
and subsequent recipe pages still need runtime integration.

`inventory_retail_regrowth.py` reads the original growth and crate tables
and resolves fruit slots through the EnvMain tree skeletons.
`package_retail_apple_pie_items.py` exports the two apple trees, 15 flour
sacks, original models and four HUD sections. Three sacks always contain
flour. The other 12 retain the source weights for flour and coins. The
inventory also carries the original tree and sack interaction IDs.
The actor manifest binds the original kick, pickup, stow and rock drop
clips for both player models, including their authored breakpoints.

The PSP uses the original wooden counter and crop for the current item.
It shows 0/1 before collecting a recipe and 1/1 after reading it. Pig's
acknowledgement changes the objective to two apples. Kicking a fruit tree
releases apples from its original fruit slots. Kicking a sack uses its
original flour chance. Use Interact near a landed ingredient to pick it up.
After collecting each required ingredient, return to Pig to advance the
objective. The six remaining original replies and their QuestVO cues
ship with the rock replies.

`ConvertRetailApplePie.ps1` runs the whole conversion from a prepared
EnvMain and encoded QuestVO cache. It reads the cooking polygon from
`park2.trb`, takes the authored camera from the kitchen terrain, and
converts 17 kitchen meshes and 17 textures (473,294 bytes). Staging
installs all eight replies, both actors' player action clips, the
ingredients, and the kitchen. The table at `gameplay.papi` binds them.

Enter the kitchen after Pig confirms the flour. Use left/right to pick
an ingredient, confirm to add it and cancel to undo or leave. Confirm
again when the pan has three ingredients. Two apples and one flour
produce the pie regardless of insertion order. Exit the result and
talk to Pig to deliver it. The scene consumes the pie and marks the
quest complete at its original dialogue points. The report exposes
`sim_apples`, `sim_flour`, `sim_apple_pies`, `sim_sack_coins`,
`sim_kitchen` and `sim_pig_quest_element` for short checks.

The kitchen currently uses the original room, camera, localized labels
and pie model. Chef and pan animation, the original cooking HUD,
coin objects, and cookbook and cocktail rewards remain open.
The port uses simplified fruit fall and regrowth, and
quest state lasts for the current session. CI built the game at
`fd064ccd`. Its runtime is `Runtime/OriginalApplePieQuest`.
The executable reached the original legal picture in PPSSPP.

`package_retail_story_scenes.py` processes the full story catalogue in
one pass. It preserves 323 quest-to-interaction bindings across 84
definitions, including the original ordered activities and their
requirements. Of 297 speech bindings, 55 convert to the current
conversation format with their original voice cues. The catalogue at
`Workspace/EnvMain/StoryScenes/story-scenes.json` records the remaining
camera, staging or event dependencies alongside the source records.

### Pip Barnyard Secrets and roaming milk squirt

`ConvertRetailStoryTiers.ps1 -Tiers 3,4` bakes the original quest
givers and offers in one pass. Staging includes both tiers. The simulation
reads the next tier's actor table after all three Tier 2 quests complete
and then streams Pip's original one-mesh model and idle clip.

Scene 439 uses the `ql_a1t03_conv_pip` locator and its own
`ConvPoint_PipPost` rig. The source resolves the quest locator before
its fallback `pip_on_corner_post` goal. The baked actor positions
put Pip in the rig's first slot and the player in the second. The pack
carries 14 original lines, two QuestVO cues and the authored assignment,
reward, completion and launcher-enable points.

The sunglasses gift is recorded for the session, displays the original
localized item name in the PSP message popup, and unlocks loading picture 12.
Equipping the item and the full reward presentation still need runtime
support. The PSP's R trigger shoots using the original 0.3-second burst, player ammo and
recharge settings, four streams at `cb_udder` and five original drop
models. The PSP simulates one fifth of the original particle rate with a
48-particle pool. The report adds `sim_sunglasses`, `sim_squirt_enabled`,
`sim_milk_shots` and `sim_milk_draws`.

### Otis Pest Squirting

After Pip, the next tier streams Otis at his original Tier 4 spawn. The
17-line offer starts the task. The original `Animal_Squirted` counter
starts at 0/6 and counts each animal once. Reply 441 reminds the player
of the task. After six distinct hits, reply 442 completes it at its
original post-fade cue.

`package_retail_otis_squirt.py` retains the source requirement and
selects 12 named daytime farm animals from `AnimalSpawn.trb`. Actors use
stable points in their authored `park2` areas or their exact named goals.
Area placements snap to the streamed terrain. Three nearby animals can
be resident at a time. Hit identity uses the original roster entry, so
unloading and reloading a model preserves the counter. Milk tests a
swept capsule hit using the authored body dimensions and the roaming
projectile's original expanding radius. Terrain limits the sweep before
it tests an animal. The report exposes `sim_squirted_animals`,
`sim_squirt_required` and `sim_farm_animal_draws`.

The farm actors idle at the sampled positions. Roaming AI, animal reaction
animations, splashes, launcher sound, and Otis's payout animation still
need runtime support. The local package is `Runtime/OriginalOtisQuest`.
The [PSP workflow](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/47625429212)
built its executable at `9c381397`. Tier 5 has three converted quest givers.
The Pig and Miles offers end their speech by chaining into gameplay
activities, so they omit the usual exit fades.

### EnvMain character shadows, quest marker and fog

The shadow baker follows the `shadow` emitter in `pbarnyard.trb`. It exports
the original 0.85 m fixed sprite and `Particles\shadow.tga`. The PSP applies
the original character scale of 1.25 and the −0.1 m lift. It gets height
and slope from the nearest active terrain triangle. The draw tests depth
with depth writes disabled. The original 30 m camera range keeps it local.

The animal baker exports the original rigid `Exclamation.trb` mesh and its
texture from `MiscObj.ttl`. The original Miles collision height is 1.5 m.
The PSP retains the original distance scaling, 0.1 m bob and two-second
rotation. It takes the marker flag from the quest-tier spawn record.

The EnvMain sky baker also exports fog from the same dawn record in
`GameTimeFXSettings.trb`. The range is 40–150 m and the colour is
`#9E97C9`. The PSP uses the [GU distance fog](https://pspdev.github.io/pspsdk/group__GU.html)
for terrain and actors. It clears fog before drawing overlays or the sky.

```powershell
python Ports/PSP/Tools/package_retail_sim_shadows.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Shadows
python Ports/PSP/Tools/package_retail_opening_sky.py --tmdl <TMDL.exe> --phase dawn Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Sky
```

Stage the full EnvMain run with `-MainGameScene -MainGameInstances
-MainGameAnimals -MainGameShadows -MainGameAllVisibilityRows`. Use
`-CheckMainGameMiles -CheckMainGameShadows` with the normal gameplay smoke
test. The checks cover the actor position, two body meshes, idle advance,
the original marker, two projected shadows and, when staged, the fog profile.

The `57e5ec25` build draws Miles at
`(24.454769, -8.426369, -39.312126)` in PPSSPP. EnvMain rendered the
two character shadows and the original marker with a peak renderer allocation
of 14,018,544 of 16,777,216 bytes. Comparing the same initial camera with
`f34aec6d` showed the fog over the distant scenery. The sampled near-yard
patch stayed identical. The current all-row runtime and captures sit in
`Runtime/OriginalRenderValidation`. The EBOOT came from
[PSP run 46304799688](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46304799688).

### EnvMain character lighting

TMDL exports the original model normals. The EnvMain player and Miles bakers
store them as three signed bytes in the spare word of each 32-byte skinned
PMES vertex. Version 2 carries these normals. The PSP still reads version 1
models, including the staged SS01 actors.

The dawn sky baker writes `light.pslt` using the colours, scales and intensity
from `GameTimeFXSettings.trb`. As in `AGameTimeFXManager::LoadSettings`, the
normal-weather afternoon supplies the light direction. Each sampled pose
applies the basic skin shader's ambient and diffuse mix to the original
texture. The existing GU vertex buffers carry the output colours.

```powershell
python Ports/PSP/Tools/package_retail_sim_player.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Player
python Ports/PSP/Tools/package_retail_sim_animals.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Animals
python Ports/PSP/Tools/package_retail_opening_sky.py --tmdl <TMDL.exe> --phase dawn Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain/Sky
```

Use a rebuilt host TMDL for the gameplay model bakers. Stage the same full
EnvMain runtime and add `-CheckMainGameLighting` to the Miles and shadow
smoke test. The report exposes `sim_player_lighting` and
`sim_miles_lighting`. The asset check on the retail install found authored
normals on all 6,569 vertices of the six meshes. Clearing the packed word and
restoring the old format version reproduced the corresponding previous mesh
files byte for byte.

Build `96e77da2` from
[PSP run 46306540292](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46306540292)
runs in PPSSPP with the staged 31-row EnvMain catalog. The smoke test passes
the opening, character selection, continuation, player movement, Miles,
pause and return to the menu. With both lit actors and two shadows on screen,
peak renderer allocation is 14,018,544 of 16,777,216 bytes. At the initial
camera, a 6,000-pixel yard patch matched the previous build exactly and the
sampled player torso showed the dawn shading.
The package, captures and transcript are in `Runtime/OriginalLightingValidation`.

### EnvMain daylight skin maps

The baker reads the 14 retail `skinlight` profiles in `SkinLighting.trb` and
extracts the seven daylight pairs used by the player costumes, blue eyes
and Miles from `SkinLighttex.ttl`. Dawn uses the original zero night weight.
The two 32×32 textures in each pair are the retail RGB shadow and highlight.
The binding follows the material name and the selected costume's retail
profile override.
All 14 staged PTEX files decode to the same 32×32 RGBA pixels as the
original DDS maps.

```powershell
python Ports/PSP/Tools/package_retail_skin_lighting.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain Game/BarnyardPC/Workspace/EnvMain/SkinLighting
```

Stage the runtime as above. The stage script copies the shared texture set
and the per-actor `skin-light.pslm` bindings when the pack is present. Use
`-CheckMainGameSkinMaps` with the EnvMain lighting smoke test.

The game draws the opaque base texture, projects the skinned normals onto
the retail lighting directions with the PSP texture matrix, subtracts the
shadow and adds the highlight. Both extra draws keep the base mesh's depth
and reuse its index and vertex buffers. [PSPSDK GU reference](https://pspdev.github.io/pspsdk/group__GU.html)

When a model's animated bounds enter fog range, the basic shader keeps fog
applied to the complete actor colour.
The original night texture pairs and time-of-day interpolation remain open.

Build `bcd69874` from
[PSP run 46308473048](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46308473048)
draws the daylight maps on both selected player meshes and both Miles
meshes in PPSSPP. The smoke run used the female player with costume index 5.
At the same spawn camera, a 6,000-pixel terrain patch matched the previous
build exactly. Peak render memory was 14,154,200 of 16,777,216 bytes,
an increase of 135,656 bytes for the actor textures and skinned normals.
The EBOOT, captures and log are in `Runtime/OriginalSkinMapValidation`.

### EnvMain trees and terrain shadows

`ConvertRetailMainGameTerrain.ps1 -AllVisibilityRows` reads the original
`ATreeManager` mappings, trunk LODs, FOB attachment matrices and
`envmain_skel.trb` locators. It reads the same `lib_startup.trb` model
symbols as the retail manager. It emits one shared model and texture set and
one placement list for each terrain VIS row. The catalog covers all 986
tree and bush locators from eight families. Its 28 meshes and 11 textures
occupy 1,126,878 bytes on disk, plus the row lists.

The PSP loads the shared set once and replaces the active list along with
the terrain row. It uses the original 30 m trunk LOD switch, 110 m range
and 240-instance draw cap. The renderer sets the camera once for the tree
batch. Foliage uses alpha cutouts. Tree collision remains open.

The same batch applies the dawn shadow and ambient colours from
`GameTimeFXSettings.trb` to the original RGB weights in terrain vertices.
This reproduces the colour mix in `AWorldShader` during conversion.
Positions, indices, textures and terrain memory sizes are preserved.
The `world_lit_meshes` count is recorded for each of the 31 rows. The
actor shadows continue to use their original projected sprites.

The stage script copies the tree catalog when present. Add
`-CheckMainGameTrees` to the gameplay smoke test. It checks Barn and, with
`-CheckMainGameForest`, verifies the tree list after the Forest row swap.
In PPSSPP, build `758eb14d` from
[PSP run 46318305448](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46318305448)
draws 42 of the 413 resident Barn trees in the initial camera. Peak render
use is 15,280,142 out of 16,777,216 bytes. The walkthrough crosses
`xroad` and `xroadeast` with zero row-load failures. At the Forest entrance
it draws 51 of 341 resident trees and bushes. It returns to the original
main menu and releases the tree and animation data. The EBOOT, captures
and transcript are in `Runtime/OriginalWorldRenderValidation`. A host
comparison of the Barn and Forest packs changed the RGB data of 388 and
249 meshes respectively. Their texture and terrain index files matched
the previous build exactly.

### EnvMain prop lighting and tree fade

The static instance baker uses the original TMD normals, locator rotations
and dawn ambient and diffuse values. It writes the basic `ASkinShader`
colour mix into the existing vertex RGB channels before the GU modulates
the original material texture. All 31 EnvMain rows were rebuilt. A byte
comparison found RGB changes in 1,589 draw batches for 2,817 distinct
placements. Vertex positions, UVs, alpha, indices, textures, material
tables and draw counts matched the previous packs.

```powershell
python Ports/PSP/Tools/package_retail_main_game_instances.py --tmdl <TMDL.exe> --all-visibility-rows Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain
python Ports/PSP/Tools/package_retail_main_game_trees.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain
```

The tree pack now uses 20-byte textured vertices. It retains the previous
geometry and UVs and saves 18,996 bytes of vertex data. The GU applies
primitive opacity without allocating a second copy of the vertices.
Trees fade with the original 98–110 m view-depth band and draw from far
to near after the opaque trees. The alpha test reference follows the
opacity to retain the original foliage cutout. [PSPSDK GU reference](https://pspdev.github.io/pspsdk/group__GU.html)

The staged VIS runtime accepts `-CheckMainGameTrees -CheckMainGameTreeFade`
in the existing gameplay smoke test. The report exposes the peak per-frame
number of blended trees through `sim_tree_fades_peak`.

Build `06a55a4c` from
[PSP run 46420624421](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46420624421)
passed the opening and the Barn → barnnorth → Barn walkthrough in PPSSPP.
It recorded up to 14 fading trees per frame and peak render allocation of
15,261,146 out of 16,777,216 bytes. In the initial camera, sampled pixels
on the near trunk and open yard matched the previous build. The EBOOT,
captures and transcript are in `Runtime/OriginalSceneryLightValidation`.

### EnvMain tree and bush collision

The tree packer reads the signed locator `flags2` and applies the simple
capsule sizes used by the original `ATreeManager::CreateInstances`. The
retail EnvMain pack contains 237 standard trunks, 54 small trunks and 233
bushes with active collision. The other 462 placements retain their original
disabled flag. The packer writes a single 12,588-byte `tree-collision.pstc`
under `Terrain/EnvMain/Trees` for all 31 VIS rows.

The PSP player and camera sweeps reuse `TMath::SweptSphereVsCapsule`.
The runtime narrows each sweep to the nearby X range of the catalog, checks
the capsule bounds and resolves the closest contact together with terrain.
The map-wide catalog stays resident while VIS rows change. Earlier stages
without this catalog still load. The catalog is released when leaving EnvMain.

Run the tree walkthrough using `-CheckMainGameTrees -CheckMainGameTreeCollision`.
The test holds movement into original Barn locator 459, follows a path around
it and checks that the catalog is released on return to the menu. The report
records `sim_tree_capsules`, `sim_tree_contacts` and `sim_tree_last_locator`.

Build `3cd7ca1e` from
[PSP run 46921661011](https://github.com/Lime228/OpenBarnyardPSP/actions/runs/46921661011)
stopped the player 1.88 m from the tree axis in PPSSPP. Continued input
moved the player 0.003 m. The player then passed the tree on its east side.
The staged EBOOT and contact trace are in `Runtime/OriginalTreeCollisionValidation`.

### EnvMain farm objects

`AWindmillHelper_PSP` draws the two original windmill heads and their blades,
the weather vane, water wheel and Barn sign. The PSP helper uses the original
locator matrices, blade and pointer attachments, rotation axes and speeds.
The windmills retain their 80–100 m fade and the sign swings in the English
locales. This build uses the dawn lighting profile and the original starting
wind heading.

```powershell
python Ports/PSP/Tools/package_retail_main_game_farm_objects.py --tmdl <TMDL.exe> Game/BarnyardPC/Install Game/BarnyardPC/Workspace/EnvMain
```

The packer uses `envmain-locators.json` and `Sky/sky.json` from the existing
EnvMain conversions and writes the `FarmObjects` directory. The resulting
10 meshes, 8 shared textures and catalog occupy 648,036 bytes. The same
conversion writes 172 bytes of collision data for the vane base. Run
`StageOriginalGame.ps1 -MainGameScene` with the usual EnvMain workspace to
include them. The runtime reports `sim_farm_objects`, `sim_farm_draws`
and `sim_farm_collision_triangles`.

The base at `wvane_01` uses the retail model's root-level collision mesh,
with eight vertices and ten triangles in the `default` group. The packer
places it in the same coordinate system as the terrain colliders and
preserves the index order. The player and camera sweeps query it alongside
the terrain and trees. It stays resident across VIS rows. The original
weather-driven motion still needs its game state.

## Known limitations

- The complete initial terrain VIS row is loaded at its original LODs, together
  with the original camera loop, barn sign and all 640 original type-1 instances.
  The current instance sets use LOD0 and offline exact-transform batching;
  per-instance distance culling/LOD selection is not yet reproduced. The initial
  06:00 light state matches retail, but time-driven frontend re-entry and the
  remaining environment ownership are absent. The original frontend
  states create only the barn sign through `AWindmillHelper`; windmills, the
  weather vane and the water wheel belong to gameplay `ASimState`.
- Options opens the original Audio and Controls states with their localized
  labels and widgets. Settings are applied within the session. Memory Stick
  persistence, the music preview and the remaining gameplay actions still
  need integration.
  New Game displays the original slot chooser and starts `SS01_start`
  when its assets are staged. Save import and save writes still need
  integration.
- Startup images currently follow the original GUI presentation path. The 15
  PMVF v2 movies preserve all original frames at about 29.97 FPS. The game
  streams `NickMovs`, `THQ`, `BTE` and `Attract` with their original audio and
  reaches the visible main menu. Build `92112565` played all four tracks with
  zero PCM underruns in PPSSPP. Physical PSP playback performance still needs
  measurement.
- `ATerrainCollision_PSP` reads the six initial terrain colliders and
  resolves vertical rays, grounded player sweeps and camera obstruction
  from terrain, original tree and bush capsules, and the weather vane base.
  Step-up, airborne movement, dynamic colliders and the general
  `ACollisionModel_PSP` queries remain. Tree canopy collision, bush hit
  effects and tree reactions also need their gameplay systems.
- The PSP frontend plays its original resident UI cues and streamed music.
  Gameplay still needs the original cue, voice-over and multiplex playback paths.
- The texture cache holds at most 16 unique GUI textures. The current menu fits;
  future screens need measured lifetime/reuse or a larger justified budget.
- EnvMain player and Miles use the original daylight light maps at dawn.
  Night maps, lighting in scripted sequences, dynamic weather, scenery and
  general particles still need runtime integration.
- The original regrowth manager owns interactive flowers, props and tree
  fruit. The static instance export leaves its locators available for that
  manager. Its runtime objects and their state are pending.
- EnvMain terrain, static prop lighting and fog use the dawn profile.
  Their progression through the original day cycle remains open.
- The offline model animation batch resolves the retail model-to-library
  relation and has emitted 3,511 bounded PANM clips. Runtime state-to-clip
  mapping, overlay blending and particle animation still need to be integrated.
  Two rigs exceed the 64-bone limit. `beeSwarm2` needs bone-index binding
  that preserves its duplicated retail identifiers.
- Rekord26 and Rekord18 are staged for the original chooser and its date
  labels. Bremen25 has no current PSP frontend consumer.
- Memory Stick saves, most rooms, full actor population, the remaining
  player actions, and quest progression still need runtime integration.

## Retail data and repeatable staging

The user's complete PC installation is local and ignored at:

    D:\BARNYARDPSP\Game\BarnyardPC\Install\

Converted frontend workspace:

    Game/BarnyardPC/Workspace/Frontend/
    Game/BarnyardPC/Workspace/FrontendTerrain/
    Game/BarnyardPC/Workspace/FrontendTerrainPack/
    Game/BarnyardPC/Workspace/FrontendTerrainGrass/
    Game/BarnyardPC/Workspace/FrontendTerrainGlow/
    Game/BarnyardPC/Workspace/FrontendTerrainBarnnorth/
    Game/BarnyardPC/Workspace/FrontendTerrainBGbarneast/
    Game/BarnyardPC/Workspace/FrontendTerrainBGbarnwest/
    Game/BarnyardPC/Workspace/FrontendTerrainHillbase/
    Game/BarnyardPC/Workspace/FrontendTerrainHilltop/
    Game/BarnyardPC/Workspace/FrontendTerrainMeadowsouth/
    Game/BarnyardPC/Workspace/FrontendInstances/
    Game/BarnyardPC/Workspace/FrontendCamera/
    Game/BarnyardPC/Workspace/FrontendBarnSign/

Staged PSP runtime:

    Runtime/OpenBarnyardPSPGame/

Never hand-edit generated assets. Main entry points:

| Entry point | Purpose |
| --- | --- |
| ConvertRetailFrontend.ps1 | Extract retail GUI textures and convert them to bounded PTEX, including the 512 font exception |
| StageOriginalGame.ps1 | Assemble an ignored original-game runtime from a CI/local build and retail files |
| ConvertRetailPreview.ps1 | Manifest-driven retail model/skeleton/animation/texture preview |
| ConvertRetailTerrain.ps1 | Manifest-driven bounded terrain cell conversion |
| ConvertRetailFrontendDetail.ps1 | Complete original Barn_L0Mod1 conversion, material grouping and retail property finalization |
| ConvertRetailFrontendGrass.ps1 | Complete original Barn_L0Mod2 grass conversion through the shared exact-binding batch path |
| ConvertRetailFrontendGlow.ps1 | Complete original Barn_L0Mod3 conversion with additive modes and barn/cone light profiles |
| ConvertRetailFrontendBarnnorth.ps1 | Complete original Barnnorth_L0Mod0-Mod3 conversion with exact material grouping and all retail frontend light profiles |
| ConvertRetailFrontendBGbarneast.ps1 | Merge and convert every original BGbarneast low-LOD cell |
| ConvertRetailFrontendBGbarnwest.ps1 | Merge and convert every original BGbarnwest low-LOD cell |
| ConvertRetailFrontendHillbase.ps1 | Merge and convert every original Hillbase low-LOD cell |
| ConvertRetailFrontendHilltop.ps1 | Merge and convert every original Hilltop low-LOD cell |
| ConvertRetailFrontendMeadowsouth.ps1 | Merge and convert every original Meadowsouth low-LOD cell |
| InventoryRetailFrontendInstances.ps1 | Export all retail locator/VIS tables and match the original type-1 model list and prefix rules |
| ConvertRetailFrontendInstanceModels.ps1 | Convert and report the complete initial-row model category before any targeted fix or runtime integration |
| ConvertRetailFrontendInstanceModel.ps1 | Bake every initial-row locator of one original model into bounded exact-material PSP groups |
| ConvertRetailFrontendInstanceSet.ps1 | Combine completed batch outputs into one validated, texture-deduplicated PSP set without reconverting models |
| combine_frontend_instance_packs.py | Combine bounded instance PCFG/PMES/PTEX packs without changing geometry order; deduplicate only identical named texture bytes |
| merge_frontend_terrain_cells.py | Validate and concatenate complete version-2 terrain cells without changing source order |
| ConvertRetailFrontendCamera.ps1 | Export and reduce the original camera hierarchy/loop to PCAM |
| ConvertRetailBarnSign.ps1 | Export the world-model meshes/textures and bake the original locator transform |
| ResolvePSPHostTool.ps1 | Select the newest downloaded/local host exporter for every repeatable retail conversion |
| ValidateOriginalGame.ps1 | One-process validation of a staged runtime through PPSSPP report/input/screenshot evidence |
| convert_dds.py | DXT and masked DDS decode, reduction and PSP swizzle |
| mark_retail_layout_asserts.py | Repeatable marking of confirmed MSVC size assertions |
| audit_source_dependencies.py | Detect forbidden desktop dependencies in selected PSP sources |

Typical local frontend preparation:

    .\Ports\PSP\StageOriginalGame.ps1 -BuildDirectory .\Runtime\CIArtifacts\<commit>

## CI and local PPSSPP workflow

GitHub workflow: .github/workflows/psp.yaml.

- host-tools builds TMDL on VS2022.
- bootstrap runs converter tests, generates the Premake PSP workspace, builds
  the diagnostic and original-game targets, and publishes separate artifacts.

Current green original-menu/3D-slice artifact: PSP run `45125882212`, commit
`60827bf6`. Its report v22 proves all 448 source terrain meshes and all 640/640
original type-1 instances are resident, together with the 06:00 light state,
camera and barn sign. Down and Cross traverse the complete
PPSSPP/sceCtrl/Toshi/retail-input-map/menu path. The matching hidden
one-process validation captured correctly oriented, fully faded
`OpenBarnyardPSP_20261123_094529_492.png`, exercised input and stopped PID
`26644` cleanly. The full category report converted 37/37 instance model types
and 640/640 locators before the seven runtime packs were combined.

The next green functional artifact is PSP run `45127026027`, commit `7acc4cbd`.
It pushes the original `AOptionsState`; validator fix `6100572a` waits for its
first visible update and captures the stable options framebuffer off screen.

Install the pinned official PPSSPP development build once:

    .\Ports\PSP\InstallPPSSPP.ps1

The launcher uses one emulator instance. Start it in the background for
automated tests or pass `-ShowWindow` to interact with it directly.

    .\Ports\PSP\RunPPSSPP.ps1 -Action Start -OriginalGame
    .\Ports\PSP\RunPPSSPP.ps1 -Action Status -OriginalGame
    .\Ports\PSP\RunPPSSPP.ps1 -Action Press -OriginalGame -Key DpadDown
    .\Ports\PSP\RunPPSSPP.ps1 -Action Press -OriginalGame -Key Cross
    .\Ports\PSP\RunPPSSPP.ps1 -Action Stop -OriginalGame

    .\Ports\PSP\RunPPSSPP.ps1 -Action Start -OriginalGame -ShowWindow

For the repeatable end-to-end check, use the wrapper below. It starts exactly
one background instance, waits for a fresh report, requests a PSP screenshot,
injects Down/Cross, validates all current frontend gates and stops the same PID:

    .\Ports\PSP\ValidateOriginalGame.ps1

In a sandboxed validation session, run start, wait, input/screenshot, report and
stop inside one shell invocation. The sandbox may terminate background child
processes at command exit; that is not evidence of a game crash. The runner
starts hidden, keeps its D3D window off screen, and injects controller state and
captures the PSP framebuffer through PPSSPP's local WebSocket debugger without
taking user focus.

Runtime evidence:

    Runtime/OpenBarnyardPSPGame/openbarnyard_psp_game.log
    Runtime/Tools/PPSSPPDev/memstick/PSP/SCREENSHOT/

## Next implementation order

1. Prepare original assets in batches. Cover sequence models, cameras,
   attachment and animation bindings, then interiors and minigame maps with
   their terrain, collision and locators. Continue with original audio cue and
   voice bindings, GUI resources, localization, and time-of-day data. Keep
   unresolved references in each batch report for targeted follow-up.
2. Connect the prepared assets to their original states. Start with `Miles
   Welcome` and the shared activity table, then advance through the quest
   tiers, original minigames, actor behaviour, dynamic collision, weather,
   remaining frontend actions and Memory Stick saves.
3. Keep the normal Premake build available while porting. Schedule PPSSPP
   walkthroughs and physical PSP frame-time and memory checks after the
   mechanical pass.

## Recent logical commit boundary

- c249ef5e, 881f7f00: retain and share the original PSP game heap.
- a8ea23d2: load retail PSP GUI materials.
- a86b0ea9: stage original menu resources.
- b292d80b: convert retail locale strings for PSP.
- 36efbea9: enter the original PSP main menu.
- 8d6433d3: validate PSP GUI section data.
- b9885c57: preserve the 512x512 original font atlas.
- 5790ebb7: fit the original 800x600 GUI to PSP.
- a593704d: preserve the original final vertical orientation on the GU.
- cf28eaa0: inject background controls through PPSSPP's debugger.
- 3097316b, 92e7c229: trace retail commands and raw PSP controller samples.
- 02317c22: preserve PSP controller transitions across repeated acquisition.
- da1d645d, 983c1ffa, ad2df3db: export the retail camera and match its final
  world-up behaviour.
- 01d6da8d: apply the original camera to the PSP frontend.
- 4ac62801: export original terrain locators from TMDL.
- 541247bb: restore the original +pi/2 terrain axis transform.
- 4ace8fa3: convert and stage the original frontend barn sign.
- 336a5563: render the original barn sign and report its residency/draws.
- 37b7399d: automate the single-process original frontend validation.
- c39a0211, 500b5fa5, 63b8ff38: preserve Mod3 light profiles and the original
  dawn/night schedule through conversion, runtime and validation.
- ceaa7dc5: resolve the newest PSP host tool consistently for all converters.
- 29ee7e5e, 13aebffe: export complete locator/VIS tables and inventory the
  original frontend type-1 instances.
- 8bf0b32f, 9370ad99, e7588eab: resolve exact model textures, batch original
  locator transforms and select the correct shared startup texture owner.
- ca5d8548, 93634128: render, stage and validate the first 53 original
  `fncw02` instances.
- 12a40ff3 through 822a5d85: aggregate `fncw01`/`fncw02`/`fncw03`, combine
  their exact groups and share one byte-identical fence texture for 126/640
  resident instances.
- 554019cf, d5ee66f5: wait for the fully faded menu and capture PPSSPP through
  the WebSocket debugger while its single window remains hidden and off screen.
- 3132fef5, 9a6a827b: render, stage and validate all 71 original picket-fence
  locators as a second bounded, texture-deduplicated set.
- 79e63d83, d146a2fd: preserve three exact material/texture bindings while
  rendering, staging and validating the remaining 40 resident fence locators.
- e90b559e, d5a4bf76: retain eight source models, nine alpha-masked draw groups
  and all 176 original flower/leafy-plant placements.
- 9a726a55, 3256e431: accept valid multi-root retail skeletons and resolve exact
  instance textures from their startup or frontend-terrain owners.
- d8207bcb, 54e9fc16: convert the complete category first, report every model
  result, then combine only the verified batch outputs.
- e9bbb70e, 60827bf6: load, stage and validate all 640 original placements as
  41 exact draw groups across seven bounded packs.
- 7cddd8d9, 7acc4cbd, 6100572a: push the original two-item options state from
  the main menu and validate its fully visible off-screen framebuffer.

## Claims that must not be made

- The full game is not playable.
- The current partial barn/sign background is not the finished retail frontend
  scene.
- Legal/Bink presentation does not mean Bink video decoding is implemented.
- Menu selection checkpoints are not downstream menu/game state support.
- Diagnostic models, terrain and audio prove platform paths only.
- A green CI build proves compilation and packaging, not real-hardware safety.

## Companion documents

- Docs/PSP_PORT.md: detailed history, progress and subsystem notes.
- Docs/PSP_PORTING_ISSUES.md: confirmed failures, causes and fixes.
- Docs/PSP_ASSET_INTAKE.md: retail input layout and asset contracts.
- Ports/PSP/README.md: build, staging and runner commands.

Keep these documents synchronized whenever the runtime boundary changes.
