# Roadmap

Where Lost stands against the engines games are usually made with, and what comes next. Each item becomes an issue
with its milestone; the smaller ones are labelled `good first issue`. The [changelog](CHANGELOG.md) says what each
version brought.

## 0.1: a place to start

- A published version, with the editor for Windows and Linux.
- A documentation site, with tutorials and the Lua reference, mirrored to the wiki.
- Examples to open and learn from.
- Level with Overload's `main`, which it forked from.

## 0.2: rendering

- Cascaded shadow maps for the directional light.
- Shadows for point and spot lights.
- Screen space ambient occlusion, built in.
- Projected decals.
- Compressed textures (BCn, KTX2).
- Temporal anti-aliasing.

## 0.3: tools

- Selecting and editing several actors at once.
- A Lua debugger, through the Debug Adapter Protocol.
- A particle editor with a live preview.
- Sculpting and painting terrains in the editor.
- Reloading a script while the game plays, keeping its state.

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
