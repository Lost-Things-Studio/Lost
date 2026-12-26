# Command line

`OvGame`, the program a built game runs, also runs a project straight from its folder: for a test, a capture or a
benchmark, without building the game first.

## Without options

A built game runs as before: the project in `Data/User` (its settings in `Data/User/Game.ini`, its assets in
`Data/User/Assets`), the engine's resources in `Data/Engine`, the window shown, until the game quits. When
`Data/User/Assets.lopak` or `Data/Engine.lopak` is there, as the editor's build writes them, the game reads the assets
from that package (see [Packages](Packages.md#a-game-reads-its-packages) and [Building](Building.md)).

## Options

| Option | What it does |
| --- | --- |
| `--project <folder or file>` | Runs this project: a `.loproject` file (or Overload's `.ovproject`), or the folder that holds exactly one. Its assets are the `Assets` folder next to it |
| `--engine <folder>` | The engine's resources, a Lost checkout's `Resources/Engine` (`Data/Engine` by default). The folder may be only its package next to it: `--engine Engine` with `Engine.lopak` |
| `--scene <path>` | Starts on this scene, relative to the project's assets, instead of the project's `start_scene` |
| `--frames <n>` | Quits after n frames |
| `--frame-time <seconds>` | Makes every frame last this long in the game (0.001 to 1), whatever the time it takes: the run goes the same way on a slow machine and on a fast one |
| `--screenshot <file.png>` | Writes the last frame to a PNG image. Needs `--frames` |
| `--hidden-window` | Does not show the window, never full screen and at the project's resolution whatever the screen, or at the one of `--window-size`. The game still draws each frame |
| `--window-size <width>x<height>` | The size of the window in pixels, as in `320x180`, instead of the project's `x_resolution` and `y_resolution`. Never full screen. A window that is shown is still reduced to fit the screen |
| `--fail-on-error` | Ends with exit code 2 when an error was logged |
| `--audio <null\|auto>` | `null` plays the sounds on the null driver, mixed and discarded, even on a machine with an audio device; `auto`, as without the option, plays them on the device, or on the null driver without one. See [Audio](Audio.md) |
| `--dump-lua-api` | Prints the engine's Lua API, one name per line (`Physics.CastRay`, `Vector3.x`), and quits without a window. See [Scripting](Scripting.md) |
| `--help`, `-h` | Prints the options |

An argument that does not start with `--`, a file dropped on the game or what a launcher adds, is left aside, with a
note on the error output. An option the game does not know ends the run with exit code 1.

The paths are relative to the current folder. For example, ten seconds of a scene at 60 frames per second, its last
frame captured:

```sh
OvGame --project ../MyGame --engine ../lost/Resources/Engine --scene Scenes/Level1.loscene \
       --frames 600 --frame-time 0.016667 --screenshot level1.png --hidden-window --fail-on-error
```

## Exit codes

| Code | Meaning |
| --- | --- |
| 0 | The run went well |
| 1 | An option is wrong, the project file is of a newer version than this engine reads, a package next to an asset folder cannot be read, or the window cannot be opened, for want of a display or of OpenGL 4.5 (the game does not start, and logs why), or the start scene cannot be loaded (the game then runs an empty scene until it quits) |
| 2 | With `--fail-on-error`: an error was logged, from the start scene's loading to the game's shutdown |
| 3 | The screenshot was not written: it cannot be, the window was minimized on the last frame, or the game quit before it |

1 and 3 take precedence over 2: a run whose screenshot fails ends with 3, even though that failure is also logged as
an error.

## What to know

- **A frame is the game's own frame.** `--frames` counts the frames the game drew, whatever the time they took: on a
  slow machine, 600 frames last longer than ten seconds, and each frame's step stays capped by `max_frame_delta` (see
  [Projects](Projects.md)). With `--frame-time 0.016667`, 600 frames are ten seconds of the game, on any machine: what a
  test measures no longer depends on the machine's speed, nor waits for real time. The step stays capped all the same,
  and the sounds, played in real time, no longer keep step with the game.
- **A small window makes a test faster** where the frame is drawn by the processor, as on most CI machines: there, most of a
  frame's time goes into its pixels. `--window-size 320x180` draws a sixteenth of those of a 1280 by 720 window. What the
  scripts and the physics do does not depend on it, but for what reads the window's size or draws to be read back.
- **The screenshot is the scene as drawn**, post process and game UI included, at the window's size. The debug
  overlay (F12) is not in it. A scene without a camera gives the clear colour.
- **A run nobody can answer shows no dialog**: with `--frames` or `--hidden-window`, a scene that cannot be loaded is
  only logged, where a player would also see a message box.
- **Every error the engine logs counts**, the scripts' errors included. A machine without an audio device logs a
  warning, not an error, and plays the sounds on the null driver: they play, end and loop as with a device, unheard.
- **The save folder is the player's own** (see [Saving](Saving.md)). On Linux, a test that must not touch it sets
  `XDG_DATA_HOME` to a folder of its own. On Windows, the folder is always in the roaming AppData: a test project gets
  its own `project_id`.
- **On Windows**, a release build is a windowed program. Started from a terminal with options, it writes its output
  to that terminal, but the terminal does not wait for it: `start /wait OvGame.exe ...` in `cmd`, or
  `Start-Process -Wait -PassThru` in PowerShell, waits and gives the exit code. An output sent to a file or to a pipe
  goes there: `OvGame.exe ... > game.log 2>&1`.
