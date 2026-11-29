# Testing

The engine is tested in two ways, both run by the CI on every pull request:

- **`OvTests`**, a test program on [doctest](https://github.com/doctest/doctest): what can be checked without a window or
  a GPU.
- **The in-game checks** of `Tests/GameChecks`: a project that `OvGame` runs through its command line (see
  [Command line](CommandLine.md)), for what needs a scene, scripts and a renderer.

## OvTests

It is built with the rest of the engine, into `Bin/<configuration>/OvTests`:

```sh
./gen_proj.sh && make -j$(nproc) config=release_x64 OvTests
Bin/Release/OvTests/OvTests
```

It covers:

| Suite | What it checks |
| --- | --- |
| OvGame command line | Every option, the project file or folder, the refused options and their messages |
| PNG writer | An image reads back pixel for pixel, CRCs and Adler-32 included, over one or several deflate blocks |
| Save storage | The paths a script may name, writing and reading, the errors, the limits, links never followed |
| Lua Json, Lua Storage | The bindings in a bare Lua state: round trips, refused values, the project's limits, the sandbox |
| Project settings | Layer names and ignored pairs, the save folder's name, the runtime limits and their ranges |
| Physics layers, queries, engine | Layers by name, bodies that go through each other, casts and overlaps on a column of boxes, a second engine |
| Physics debris | Debris resting on static and kinematic bodies, through a dynamic body and other debris; no event and no query meeting it, until it is an ordinary body again |
| Typed input | Typed characters kept in UTF-8 from one to four bytes, control characters and values that are no character left out, repeats counted per key, a frame forgetting both |
| Standard library | `Class` inheritance and final names, `Signal` order and changes during an emit, `Pool` takes and evictions, `StateMachine` enter and exit, `Ease` curves and approach, `Timers` and `Tween` advancing on game time by themselves, failures dropped alone, wrong arguments refused; `SaveFile` writing its envelope and reading it back, migrating from versions 0, 1 and 2, setting aside a newer, a broken and an unmigratable file once with a warning for each, the next write replacing them, a write asked for twice made once by `Flush`, `FlushAll`, real time or the game's end |
| Versioned saves | The envelope, a whole version and an object or a list, anything else read as version 0; the names files are set aside under; a file read at its version or from before the envelope, a newer and a broken one set aside, the next write replacing them; the engine's bindings saved in the envelope and read at version 0 or 1, a newer file keeping the defaults |
| Particles | The rate over uneven frames, each particle born at its own time; bursts each cycle, a system that stops after one, a frame longer than a cycle; a full ring giving the oldest slot; seeds; every shape's births and ways; motion against a fine integration, with and without drag; size, colour, fades, rotation and death over a life; bounds holding every particle; births along a moving emitter's way, a local system's space; a script's overrides; the slots sent to the GPU, and the clock moved back without moving a particle; the component on a scene without GPU, played, simulated, saved and read back |
| Blend modes | Each mode's blend function, alpha keeping a pass's own; the mode in a material's state mask beside the other settings; saved and read back, a material saved before it and a value no mode has read as alpha |
| Retargeting | The same rig carried over bit for bit; bones of other names matched through a bone map and refused without it; rests turned otherwise, each bone turning in the model's space as the clip's in its own, joints where the clip's stand, no key leaving the model at rest; a longer bone moving further; a model's own bones driven by nothing, never straight under the armature; other scales, parents, a clip bone driving two, a missing bone, refused with the bone named |
| Look at | A look's rotation turning the front to its yaw and pitch; the look reaching its target without passing it and back to the front without one; behind and above held at the bounds; a speed limit slowing the turn; the direction held as the body turns under it; each bone taking its share, the tip the whole way, and no look leaving the pose alone |
| Spring bones | A chain at rest under a still anchor staying at rest; left behind as the body starts off, back under once it stops; lengths kept and the maximum angle held; joints out of a capsule beside them, above a ground, which wins over a capsule; linked chains holding their spacing; the same motion at 30 and 144 frames a second ending in nearly the same place; a reset at rest under a new anchor |
| Animation graph | A graph read, each clip named once, a blend's clips in order; every kind of mistake refused with its JSON path, and text that is not JSON; transitions on numbers and booleans, an exit time waiting for its state; a trigger used up by its transition, any state going to its target and not to itself; a fade's weights adding up to one as the target's grows; a fade cut short starting from the blend it reached; a blend at its edges and between, its clips in step; an empty state playing nothing, faded out of; Play and Reset; how far a fade has gone and the transition that started it, none outside a fade or after a cut |
| Animation graph document | Every graph of the tests and the documented example read and written again playing as before, and written again the same; the layout: a line each, numbers as short as they read, defaults left out, `version` and `editor` always; the `editor` member's positions and model kept; anything the JSON holds read as it is, a graph that would not play included, and what is not a graph or is newer refused; renaming a state, a parameter or a layer, and what follows each, a name taken refused; removing a state or a parameter and what goes with it; a parameter's type changed and its conditions with it; new names, layers, states, transitions and parameters; a transition moved in its order |
| Graph canvas | The graph editor's geometry: a point to the screen and back through the view; a zoom keeping the point under the mouse, within its limits; a frame fitting and centring the points, never past a zoom of 1; a box holding the points on its edges; arrows from border to border, two between the same states on either side; the distance to a segment and to a point; the grid of states without a position, Any State above it with no box of the first row in the way, a loop above its box |
| Navigation | A path through a wall's gap, longer than the straight line and kept the agent's radius from the wall; an island's path stopping at the nearest point, incomplete; the nearest point and its extents; walks along the mesh stopped by a wall or passing the gap; a step climbed or not by the agent's climb; tiles rebuilt after a door shuts the gap; random points within a radius and repeated by a seed; settings brought into range, no geometry and too many tiles refused; a scene's static colliders collected by shape and layer, triggers and moving bodies left out, faces turned outwards |
| Terrain | A height map read from grey images of 8 and 16 bits, rows from the top, and one not square, too small, missing or no image refused with its reason; the height under a point on the physics' triangles, both sides of a cell's diagonal, nothing outside; a field made from a map with its scale and offset, read again when the scale changes, turned about Y, taken over by a script's heights, emptied by a map that cannot be read; chunks cut at each level with their vertex and triangle counts, a smaller last chunk, texture coordinates on the sample centres, triangles facing up; neighbours at a level sharing their edge, skirts deeper than the gap between the full detail and the coarsest level; a level chosen by distance with its margin; a terrain saying why it draws nothing, following its field's heights, its colours checked, its settings through a file |
| Model LOD | A level chosen by distance from each start, several at once either way, kept within a tenth of a boundary, with no level or a level chosen last beyond those there are; a bias moving every start, one not above 0 counting as 1; the distance taken at the centre of the bounds carried into the world (moved, scaled, turned), not at the pivot; levels refused for bones that are missing, fewer or in another order; a renderer keeping its levels and bias through a file, naming the levels it leaves out, at most 7 |
| Vegetation | A field scattered the same for a seed in any order of its chunks and with chunks of any size, no cell in two chunks or missed, every instance in its chunk; the density held over the field; a density map of zeros emptying it, of ones changing nothing, of a zero half keeping that half bare, of fading weights halving it; nothing on too steep a slope or outside the heights given; instances upright or along the ground or halfway, turned, sized between their bounds; a chunk's bounds holding every instance's model; a vegetation naming what keeps it from being drawn, its density maps checked, at most 8 layers, its layers through a file |
| Component references | Handles that work through a member function, a lambda and a base usertype's method; a removed component and a freed actor's raising a clear error and testing as gone, the UI ones as well; equality whatever the usertype, once gone too; a self that is another userdata, nil or another component refused with a clear error |
| Maths arguments | Maths values taken as before: built in Lua, held by C++ through a pointer or a const pointer, by an engine function, optional; nil, a table, a number, a string, a boolean or nothing refused for each of the six maths types in Lua's words, counted after self for a method, and a bad self named; another maths type, another userdata named by its class, and a table given a vector's metatable refused; the self of an operator or a field that is no userdata (operands the other way round, a table given a vector's metatable); an engine function given no vector writing nothing. The exact words are checked in Release builds, where sol leaves the check to the engine |
| UI library | Every input the UI library's panels read takes what the UI consumed, as the controller consumes the clicks it gives them |
| UI clip | An upright element's rectangle, a clip inside a clip and clips that don't meet, a turned element, a world space canvas scaled down, an element entirely outside, the property saved only when set and read back |
| Lit world UI | An element that asks to be lit drawn lit under a world space canvas, never under a screen space one, even previewed in the world, nor when it could not be resolved; a text's lit setting saved and read back, and a text saved before it read as unlit; without a lit material from the host, a lit text having none |
| Localization | A table read with its name, texts, plural forms and fonts; each mistake named with where it is and the rest kept; a missing text taken from the default language then shown as its key, each warned once; parameters in place and plural forms chosen by count, a missing form falling back to `other`; the plural rules of English, French, Portuguese, Spanish, Russian, Ukrainian, Polish, Japanese, Chinese, Czech, Arabic and Hebrew; a language's fonts; system locales turned into codes and matched to tables, from `LANG` and `LC_ALL`; a project's tables read from its folder, the system's language then the player's saved choice, a saved language without a table; a missing folder, a broken table and a default language without a table named; a `Text` with a key following the language, saved with it, and cleared by a text set |
| Audio | On the null driver, mixed by the test: a sound playing as on a device and ending, leaving its voice; each update mixing its step, steps of no whole number of samples adding up, a long one a quarter of a second at most, and time no update counts moving no sound; volume, pan to either side, pitch an octave up by its frequency, and a loop past its length; a sound in the world heard on the side a camera would show it on, from its first mix, turned about, and a quarter as loud four times as far, not fading within its threshold; a sound made spatial or flat while it plays going on where it was, a paused one staying paused; a game's pause and resume leaving paused what the game paused; a missing file and one that is no sound giving none, FLAC files taken as sounds; a sound read from a mounted package, and reloaded from it |
| Audio buses | A bus's volume and the Master's on the signal, a muted bus leaving another alone, a sound moved from bus to bus while it plays; a sound on a silent bus ending on time; the same buses keeping their volumes, others starting at 1, at most 8, a bus that goes playing on the Master with a warning; sounds played once overlapping twice as loud, on a bus at its volume, ending by themselves, a source's paused, resumed and stopped with it and left alone by its `Play`; a suspension pausing and resuming them; one in the world heard on its side, one too far ending at once, a source's following it; the pitch drawn within its bounds, the same for a seed, for each sound a source plays and each one played once; each attenuation model against its formula, and brought into range; the fading heard against the model at several distances, the linear one silent past its maximum, none not fading; a source's bus, pitch variation and attenuation saved and read back, and a file from before them keeping the defaults; a project's buses read from its file |
| Fonts | Basic Latin and Latin-1 baked with an atlas, Cyrillic, Greek and Latin Extended baked on demand and once, a character the font lacks, an atlas that grows without moving its glyphs, UTF-8 decoding, a font that is no font |
| Json | Values read with their members' order, escapes beyond the first plane, errors with their line and column, nesting, a value written then read back |
| Input actions | Every input's name and the Lua enum Key, the actions file and its mistakes, actions pressed, held and released over frames, a tap within a frame, a stick's way and a trigger, the input pressed in a frame, swaps, resets, bindings saved and read back |
| Input consumption | A button consumed as it goes down or while held, its release, a tap within a frame, a press afresh, pads, a stick's way until it is back to the centre, the captured keyboard, the scroll, and actions read again within the frame |
| Gamepads | Connection and names, buttons pressed, held and released frame by frame, a pad unplugged, the sticks' disc dead zone and the triggers' range |
| Physics interpolation | A body drawn between its last two steps and the same physics without it, teleports in and out of the fixed update, a character's position but not its rotation, kinematic and static bodies left alone |
| Character controller | Landing and standing, slopes it walks and slopes it slides down, walls and the real velocity, steps, drops and ledges, jumps and ceilings, queries, triggers and collision events, layers, teleports, impulses and pushes; debris walked through, and a character that is never debris |
| Scene | GUIDs, destroyed actors and their children freed at garbage collection |
| Scene history | An actor's edit undone and redone, the actor keeping its id, GUID and place; a deleted actor back with its children, their GUIDs and order, and selected again; a move and a duplicate undone with the whole scene; a new edit dropping what could be redone, the limits, the saved mark; an edit whose actor is gone passed over; the generic history's cursor, saved mark, limits and clear |
| Asset formats | Each format a file type under both names; a format's other name, a file found under it, a resource kept under the name of the file that exists; project files, the Lost one first; versions in XML, INI and JSON, 0 without one and a newer one refused; a scene, a prefab and a material of each version read or refused; metadata of a newer version left aside; INI keys written by name; a project converted to the Lost formats, each file renamed and each reference following, Lua strings changed only when they are a whole path, a taken name left alone, a second run changing nothing |
| Packages | A folder packed and read back, file by file, links left out; a file compressed only when it gains by it; the same files giving the same bytes and the content hash following the content only; a damaged file found when it is read and by a verification; a header or an index that is not right refused, an index whose CRC is right but which lies refused; the paths a package refuses; a package written whole or not at all; LostPack's commands, its refusals and its exit codes |
| Virtual filesystem | A mounted package read before the disk, the disk read for the rest, paths normalised; files and folders found in packages and on the disk, listed together, case counting in a package; the package mounted last looked in first, an unmounted one no longer read; a damaged file in a package not looked for on the disk; scenes, prefabs, metadata and a format's other name, scripts with their path in their errors, input actions, translations and height maps read from a package; a game mounting the package next to an asset folder and refusing a newer one, `--engine` given a package alone |
| Prepared models | Engine and check models (FBX, glTF with a skeleton, with and without animations, OBJ), an OBJ with its `.mtl` and a glTF holding its texture: each import written as a prepared model and read back field by field, the indexes by name made again, the same bytes written back; textures inside a model and next to it kept, a texture's path the model's own; the same model giving the same bytes; a prepared model that is not one, newer, with reserved bits, cut short, longer, damaged or counting more than its bytes hold refused; one naming a vertex, a parent, a bone, a node or a texture it does not hold refused; a model loaded from its prepared version on the disk or in a mounted package, a damaged one an error and the model imported instead |
| Game build | A game's data as packages: `Game.ini` copied, every asset packed, each model replaced by its prepared version made with its `.meta`, a model that cannot be imported kept with a warning, packages and prepared models in `Assets` left out, the engine's editor-only files left out, the project's ID in the manifest; the same project giving the same packages; a built game reading its packages and its models' prepared versions; folders when packages are off; a missing start scene (its other name found) and a name a package cannot hold refused, nothing left written; a project's build settings and their defaults, the default build type; a game built with its executable renamed, never over a folder that is there, nothing written without the executable of its build type or after a failure |
| Lua API | The bindings and the definitions of `Resources/Engine/Lua` hold the same names, inherited members included |
| Shader API | `Docs/Shaders.md` lists every name of each public shader include, and the version is defined for every shader |
| Lua modules | `require` from the project and the engine's resources, its cache shared with `Resources.GetScript`, and the error for each failure; the global frame events (order, removal, a failing callback); the game's end (once, in order, a failure left alone, a removal and an addition while it runs); a Behaviour from the engine's resources |
| Events | Listeners added or removed during a call, an event still usable after a listener throws |
| Component files | A transform read without UI data, a bone attachment's target, a skinned mesh renderer of the former format, a physical object's debris setting and a file without it |
| Distance field | Shapes, openings and lights given numbers that are not finite, or too large, left out with a warning; blocks meshed on worker threads giving the meshes of `Mesh`, in their order; `MeshBlocks` from Lua and the blocks it refuses |

doctest's options pick what runs: `--test-suite="Physics*"`, `--test-case="*limits*"`, `--success` to list every
check, `--help` for the rest.

A binding added to the engine needs its definition in `Resources/Engine/Lua`, and the reverse: the "Lua API" suite
fails otherwise, naming what is missing on either side. A definition that describes what a script implements rather
than what the engine binds (`Behaviour`) is listed in the test; a class with no global (`RagdollPart`) describes a
value's shape and is not compared.

A new test goes into the source file of its subject in `Sources/OvTests/src/OvTests/`, or a new file there: the
project takes every `.cpp` of the folder. `OvTests/TestUtils.h` gives a temporary folder that removes itself, and a
capture of the logs.

## In-game checks

`Tests/run_game_checks.sh` runs each scene of `Tests/GameChecks` (a `.loscene`, or `LegacyFormats.ovscene`) with a
built `OvGame`, hidden, for 20000 frames at most, with `--fail-on-error`. A check ends the game itself, and the cap only
stops one that never does: the physics steps in real time, so a check that waits on it takes as many frames as the game
draws meanwhile.

```sh
Tests/run_game_checks.sh Bin/Release/OvGame/OvGame            # every check
Tests/run_game_checks.sh Bin/Release/OvGame/OvGame Queries    # one check
Tests/run_game_checks.sh --packed Bin/Release/OvGame/OvGame   # every check, from packages
Tests/run_game_checks.sh --built Build/Release/OvEditor       # every check, in a game the editor builds
xvfb-run -a Tests/run_game_checks.sh Bin/Release/OvGame/OvGame  # on a headless Linux machine
```

A check passes when the game ends with exit code 0 and logs `CHECK PASSED <name>`. The saves of the checks go to a
temporary folder, and the runner sets the system's language aside (`LANG=C.UTF-8`): the checks start in the project's
default language, whatever the machine's.

| Check | What it checks |
| --- | --- |
| `Destroy` | A destroyed actor and its children leave the scene at the end of the frame |
| `LegacyFormats` | Overload's files still read: its own scene (`LegacyFormats.ovscene`), and a material, a prefab and an animation graph under Overload's names and without a version (`Assets/Legacy`), by either name; the project's and the engine's files, now under Lost's names, asked for by Overload's |
| `PrefabRefs` | In each instance of a prefab, a reference between two of its actors names the instance's own actor; a reference to an actor of the scene is kept |
| `Queries` | `Physics.CastRay`, `CastSphere`, `OverlapSphere`, `OverlapBox`, layer masks and triggers, from Lua |
| `Settings` | The project file reaches the game: layer names and ignored pairs, `json_max_depth`, `storage_max_file_mib`, `max_frame_delta` |
| `Events` | The global `Update` and `LateUpdate` events: their place around the Behaviours' callbacks, their step, an owner that dies, a removal, a callback added while they run; then the game's end (`Events.AddQuit`), which gives the verdict: once, with nothing, the scene still there, an owner gone skipped |
| `Shaders` | Every engine shader loads, all its variants compiled; a shader built on `Standard`'s four extension points draws; the fog option on `Standard` and `Unlit`; an additive and a premultiplied material drawn in the transparent pass |
| `Gamepad` | The gamepad API from Lua with no pad connected: the enums, every read false or 0, pads out of range, the dead zone and its range |
| `InputActions` | The project's actions from Lua: their order and bindings, rebinding with its swaps and refusals, resets, the bindings saved in the save folder in their envelope, the labels a menu shows |
| `SaveFile` | The standard library's `SaveFile` in a game: a file written and read back in its envelope, one from before the envelope migrated, a newer and a broken one set aside, the next write replacing them, a write asked for twice made once; one left waiting, written as the game ends, which gives the verdict |
| `UIInput` | The UI library with the engine's input: the controller updating itself once a frame and older manual `Update` calls ignored; the keyboard captured while a text entry has the focus, freed when it loses it, when consumption is off and when its controller goes, across two controllers; a text entry editing UTF-8 characters and refusing those `AllowInput` refuses |
| `Text` | UTF-8 text from Lua: Cyrillic and Greek drawn with their own glyphs, a character the font lacks and a broken byte, measured by `GetContentSize`; it also draws them, for a screenshot (`--frames 4 --screenshot`) |
| `StdLibrary` | The standard library in a running game: timers and tweens advancing with no Behaviour to drive them, real time going on while the game is paused, owners that are actors (destroyed, switched off) or a Behaviour's table |
| `Particles` | Particle systems from Lua: every setting and its range, a script's burst and its overrides, the rate over the frames, game time stopped while real time goes on, `Stop` and `Clear`, refused arguments; it also draws, for a screenshot (`--frames 70 --screenshot`), additive sparks, alpha smoke, lit cubes as particles, and a system in its emitter's space beside one in the world's |
| `Animation` | Poses worked out on demand, on the engine's mannequin: a weight then a bone, a bone then a weight, a thousand bone writes and a hundred weights in a frame worked out once, after the scripts; a model updating when visible, behind the camera: its clip running on with no pose worked out and its prop still, a bone read from it right, then back in view and worked out again |
| `Retargeting` | Clips on other rigs, on the rigs `Tests/GameChecks/Tools/make_rigs.py` writes: a clip played through a bone map on bones of other names, and on rests turned otherwise, every joint and turn checked against the clip's own rig at three times; a rig scaled otherwise and one hanging otherwise refused, naming the bone; it also draws the five rigs, for a screenshot (`--frames 16 --screenshot`) |
| `Terrain` | A terrain from the scene file: a height field made from the 16-bit height map `Tests/GameChecks/Tools/make_heightmap.py` writes, every sample tried at its pixel's height, the height between samples where a ray meets the ground, a normal; the chunks drawn at their last level from far away (512 triangles) and at full detail close above; a navigation mesh on the hills and a path across them, its corners on the ground; heights a script gives taking the field over, the height map making it again; refused arguments. Its first frames hold a view for a screenshot (`--frames 20 --screenshot`) |
| `ModelLod` | Levels of detail on spheres of three finenesses that `Tests/GameChecks/Tools/make_lods.py` writes: a rock's levels from the scene file, two more from Lua with a bias, one rock at each level from the first view; the level against the camera's distance both ways and the margin either side of a boundary; a model 40 m from its pivot picking its level by where its geometry is; a bias keeping the detail further; levels refused (not rising, no model, not a table, more than 7, a bias of 0); bones that must match; a level left out once the model changes. Its first frames hold a view for a screenshot (`--frames 20 --screenshot`) |
| `Vegetation` | Grass and stones from the scene file on the `Terrain` check's hills: the layers read back; instances within reach of the first view and none from far away; the same grass scattered again for the same seed; a density map of zeros emptying a layer and leaving the other, fading weights thinning it; nothing below the lowest ground, little on slopes under 2 degrees; refused settings, an unknown layer and a density map of the wrong size; a material that cannot draw instances named; a layer removed. Its first frames hold a view for a screenshot (`--frames 20 --screenshot`) |
| `AnimationConstraints` | Look at and spring bones, against twins without them: a mannequin's head looking at a target the whole way, its neck and spine their shares, within its bounds behind and above, holding its direction as its body turns, faded out by its weight, back at rest without a target; a rope beside a post swinging back as the post starts off, against the post where a loose one goes through its own, back under once stopped, from rest after a jump, above a ground, resting out of sight; wrong bones and settings named; it draws them from the front, for a screenshot (`--frames 30 --screenshot`) |
| `AnimationGraph` | An animation graph on the engine's mannequin, with time stopped, against twins on their own layers, bone by bone: the idle at rest, the walk and the run in equal parts halfway between them, a punch over the legs' blend in a layer masked above the spine; with time running, a jump on its trigger left at its exit time, a punch from any state, a layer's weight; parameters refused by name and kind, a clip the model lacks and a missing file named; the renderer's own layer back once the animator is removed |
| `Navigation` | Navigation from Lua on a floor, walls, a platform and a ramp of static colliders: the mesh built and its settings, paths around a wall and up the ramp, nearest points, walks along the mesh, random points and their seed, a door shut by `Rebuild` leaving a path that stops short, then opened again, refused settings and arguments, a layer mask that leaves no geometry; it also draws the mesh and a path, for a screenshot (`--frames 20 --screenshot`) |
| `ComponentRefs` | Components from Lua as checked handles: from the actor's getters and adders, removed, of an actor destroyed then freed, equal by component, a box as the actor's physical object and as a ray's hit, a value that is no component refused |
| `UIClip` | Clipping from Lua: the property, off by default, and the UI library's scroll panel clipping its content; it also draws, for a screenshot, a panel with children past its edges, a clip inside a clip, a turned panel, a world space canvas and a scroll panel with an item half out of view |
| `LitWorldUI` | Lit text and images from Lua: the setting on a text and an image, off by default, and the UI library's labels and panels lighting their text and background. Its first frames hold a view for a screenshot (`--frames 20 --screenshot`): a sign in the sun and one in the shadow of a box above the view, by a weak lamp, each with a lit background, a lit text and an unlit one, and a small box hiding part of the sunlit text |
| `Audio` | Sounds from Lua, on the WAV files `Tests/GameChecks/Tools/make_sounds.py` writes, on the device or the null driver alike: the driver named; a missing file and one that is no sound giving none; three sounds on three voices, a click that ends while a tone plays on, a loop paused that keeps its voice, then resumed and playing past its length, stopped; a sound made flat while it plays playing on and ending |
| `AudioBuses` | Buses, volumes and sounds played once from Lua: the project's default buses, a bus's volume and the Master's, refused buses and volumes; a source's bus, attenuation model, rolloff, maximum distance and pitch variation; refused sounds and options; three sounds played once on three voices that end by themselves, one too far to be heard ending at once, a source's own sound and two played once stopped with it |
| `Localization` | Translations from Lua on the tables of `Assets/Translations` (en, fr, ru): the languages by code and name, started in the default one; texts with parameters and plural forms in each; a text missing from French taken from English, one in no table shown as its key; a language without a table and parameters of the wrong kind refused; a `Text` with a key and a UI library label with parameters following the language; the font Russian stands for Roboto; the player's choice saved. Its first frames hold Russian for a screenshot (`--frames 20 --screenshot`) |
| `InputConsumption` | Consuming from Lua with no device held: the calls and their refusals, the reads that see what is consumed, the keyboard captured from an `Events.AddUpdate` callback before the Behaviours, across frames |
| `Interpolation` | Two boxes falling side by side, one interpolated from the scene file: the same physics in the fixed update, the interpolated one between its last two steps on every frame, a teleport from a script |
| `Character` | A character controller read from the scene file lands and stands, walks through a body of a layer it ignores and through a trigger, climbs a step, is stopped by a wall, jumps and lands, takes an impulse |

A new check is a scene of `Tests/GameChecks/Assets/Scenes`, named after it, whose Behaviour uses
`Scripts/Checks/Check.lua`:

```lua
local Check = require("Scripts/Checks/Check")

local MyCheck = {}
local oCheck = Check.New("MyCheck") -- the scene's name
local nFrame = 0

function MyCheck:OnUpdate(nDelta)
	nFrame = nFrame + 1
	if nFrame == 2 then
		oCheck:Equal(1 + 1, 2, "what this expects")
		oCheck:Finish() -- logs the verdict and quits
	end
end

return MyCheck
```

`Expect`, `Equal` and `Near` count the expectations; `Finish` logs each failure as an error, so that the run ends with
exit code 2, and quits. A check that never reaches `Finish` fails too: it logs no verdict.

The in-game checks need OpenGL 4.5. The CI runs them on Linux, with Mesa's software renderer under Xvfb; a Windows
runner has no OpenGL 4.5, so on Windows the CI runs `OvTests` only.

On Linux, the CI also packs the checks' assets with `LostPack`, verifies the package, extracts it and compares what
comes out with what went in (see [Packages](Packages.md)). Then it runs every check again with `--packed`: `LostPack`
packs the checks' assets and the engine's resources into a folder of their own, which holds the project file and the
two packages and no loose asset, and the game reads them as a built game would. Last, it runs every check with
`--built`: the editor builds the checks' project (`OvEditor --build`, in the job's configuration, see
[Building](Building.md)), the runner makes sure its package holds prepared models and no model's file, and each check
runs that game from its folder, with no option but the check's, as a player runs it.
