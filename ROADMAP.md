# Roadmap

Where Lost stands against the engines games are usually made with, and what comes next. The items of the next two
versions are issues under their [milestone][milestones], where their design is discussed; the smaller tasks are
labelled [`good first issue`][good first issue]. The [changelog](CHANGELOG.md) says what each version brought.

## 0.1: a place to start

- A published version, with the editor for Windows and Linux.
- A documentation site, with tutorials and the Lua reference, mirrored to the wiki.
- Examples to open and learn from.
- Level with Overload's `main`, which it forked from.

## 0.2: rendering

- Cascaded shadow maps for the directional light ([#162]).
- Shadows for point and spot lights ([#163]).
- Screen space ambient occlusion, built in ([#164]).
- Projected decals ([#165]).
- Compressed textures, BCn and KTX2 ([#166]).
- Temporal anti-aliasing ([#167]).

## 0.3: tools

- Selecting and editing several actors at once ([#168]).
- A Lua debugger, through the Debug Adapter Protocol ([#169]).
- A particle editor with a live preview ([#170]).
- Sculpting and painting terrains in the editor ([#171]).
- Reloading a script while the game plays, keeping its state ([#172]).

## 0.4: animation and physics

- Events in animation clips.
- Two-dimensional blend spaces.
- Root motion.
- Joints for games: hinges, sliders, fixed joints and springs, with motors.
- Vehicles.

## 0.5: networking

- A transport: connections, reliable and unreliable messages.
- Replication of actors and remote calls.

## 1.0: stability

- The Lua API, the shader API and the file formats frozen within the major version: a project made for 1.x runs on
  every later 1.y.

## Later

- Baked lighting and light probes.
- Occlusion culling.
- Morph targets, and a timeline for cutscenes.
- A visual UI editor.
- Other graphics backends, and macOS.

[milestones]: https://github.com/Lost-Things-Studio/Lost/milestones
[good first issue]: https://github.com/Lost-Things-Studio/Lost/labels/good%20first%20issue
[#162]: https://github.com/Lost-Things-Studio/Lost/issues/162
[#163]: https://github.com/Lost-Things-Studio/Lost/issues/163
[#164]: https://github.com/Lost-Things-Studio/Lost/issues/164
[#165]: https://github.com/Lost-Things-Studio/Lost/issues/165
[#166]: https://github.com/Lost-Things-Studio/Lost/issues/166
[#167]: https://github.com/Lost-Things-Studio/Lost/issues/167
[#168]: https://github.com/Lost-Things-Studio/Lost/issues/168
[#169]: https://github.com/Lost-Things-Studio/Lost/issues/169
[#170]: https://github.com/Lost-Things-Studio/Lost/issues/170
[#171]: https://github.com/Lost-Things-Studio/Lost/issues/171
[#172]: https://github.com/Lost-Things-Studio/Lost/issues/172
