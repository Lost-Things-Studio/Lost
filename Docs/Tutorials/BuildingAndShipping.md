# Building and shipping

Turning a project into a game a player runs, checking it before it ships, and building it from a script.

## Before the first build

Open **Window > Project Settings**:

- **Scene Management > Start scene**: the scene the game opens. Without one, nothing is built.
- **Build > Build Type**: Release for a game to play, Publish for one to ship (Release without the profiler), Debug
  only to track a fault down: it checks every OpenGL call, and is slow.
- **Windowing**: the executable's name, the window's size, full screen or not, its icon, and the project's ID, which
  names the folder its saves go to (see [Saving](../Saving.md)).

These settings are saved in the project's `.loproject` file, which the build copies into the game.

## Building

The **Build** menu has three entries:

- **Temporary build** builds the game in the editor's own data folder, replacing the previous one, and starts it: to
  try the game outside the editor, quickly.
- **Build game** asks for a folder that does not exist yet, and builds the game in it.
- **Build game and run** does the same, then starts the game.

The editor waits for the build, then says in its console how long it took, how many files it wrote and how many models
it prepared. A build that fails leaves no folder behind, and says why.

## What a player gets

```
MyGame/
    MyGame[.exe]                    the game (and, on Windows, its libraries)
    Data/User/Game.ini              the project's settings
    Data/User/Assets.lopak          the project's assets, in one package
    Data/Engine.lopak               the engine's resources, in another
```

Zip the folder and hand it over: the game needs nothing else. On Linux, the player needs OpenGL 4.5, as on Windows.

- **All of `Assets` goes in the package**, used or not: a script may load an asset from a path it builds while the
  game runs, so the build does not guess. Keep the drafts out of `Assets`.
- **Models are prepared**: the build imports each one as the editor does, and the game loads the result without
  importing the file again, which is the slowest part of loading a big model.
- **The same project gives the same packages**, byte for byte.

**Project Settings > Build > Packages**, off, copies the assets as they are instead: a build to look into, or one
whose players may change its files. See [Building](../Building.md) and [Packages](../Packages.md).

## Checking a game before it ships

`OvGame`, the program the game runs, also runs a project straight from its folder, without a build, for a given number
of frames:

```sh
OvGame --project MyGame --engine lost/Resources/Engine --scene Scenes/Level1.loscene \
       --frames 600 --frame-time 0.016667 --hidden-window --fail-on-error --audio null
```

- `--frames 600 --frame-time 0.016667` plays ten seconds of the game at 60 frames per second, whatever the speed of
  the machine, so every run goes the same way.
- `--fail-on-error` ends with exit code 2 when the game logged an error: a script that failed, an asset missing.
- `--hidden-window` and `--audio null` let it run on a server without a screen or a sound card (under `xvfb-run` on
  Linux).
- `--screenshot level1.png` keeps the last frame, to look at or compare.

Lost's own continuous integration runs every scene of its examples this way, on each pull request
(`Tests/run_examples.sh`). See [Command line](../CommandLine.md) for every option and exit code.

## Building from a script

The editor builds without opening a window:

```sh
OvEditor --build MyGame Builds/MyGame --type Publish
```

It builds the project in `MyGame` as **Build game** does, into `Builds/MyGame`, and returns 0 when the game is built,
1 when it cannot be (the reason is on the error output), and 2 for a wrong command line. With the check above, a
continuous integration can build each version of a game, run it, and keep the build when both pass.

## Next

- [Building](../Building.md): what a build holds, prepared models, builds without packages.
- [Testing](../Testing.md): the engine's own tests and in-game checks.
- [Saving](../Saving.md): where a game writes its saves on the player's machine.
