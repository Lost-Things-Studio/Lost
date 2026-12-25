# Security

## Supported versions

Fixes go to `main` and to the next release. Before 1.0, only the latest release is supported: update to it before
reporting.

## What counts

Lost runs scripts and reads files that come with a game, so these are security problems:

- **A way out of the Lua sandbox**: a script that reads, writes, lists or deletes a file outside its save folder,
  loads code from outside the project's and the engine's assets, or runs a program (see
  [Scripting](Docs/Scripting.md#the-lua-sandbox-and-modules) and [Saving](Docs/Saving.md)).
- **A file that takes over the program that reads it**: a package, a model, a texture, a scene, a prefab or a project
  file that makes the editor, a game or `LostPack` write out of bounds or run code, rather than fail with an error.
- **The editor or a build doing what the project did not ask**: for instance writing outside the build folder.

A crash on a damaged file, with no sign of memory being written out of bounds, is an ordinary bug: open an issue. So is
a player changing a game's own save files: the save folder is a sandbox for scripts, not an anti-cheat.

## Reporting

Report it privately, from the repository's **Security** tab: **Report a vulnerability**. Please do not open a public
issue or discussion for it.

Say what an attacker can do, and how: the smallest project, script or file that shows it, and the version or commit.
We answer as soon as we can, tell you whether we can reproduce it, and agree with you on when the fix and its
disclosure are published. You are credited in the release notes, unless you prefer not to be.
