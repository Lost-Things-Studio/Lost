# Contributing to Lost

Thank you for your interest in Lost. Every contribution is welcome: a bug report, a fix, a feature, a test, a page of
documentation, an example, a tutorial or a review.

If you come from Overload, you will find the same code layout, the same `Ov*` modules and the same coding conventions.
[Coming from Overload](Docs/ComingFromOverload.md) lists what changed.

## Before you start

- **A bug**: open an issue with the **Bug report** form (also in the editor's **Help > Bug Report**): the version (the
  editor's Help menu, or `Application.GetEngineVersion()`), your system, and the steps that show it. A small project
  that reproduces it helps most.
- **A security problem**: report it privately, as [SECURITY.md](SECURITY.md) says, not in a public issue.
- **A question**: ask it in the [Discussions](https://github.com/Lost-Things-Studio/Lost/discussions) rather than in
  the issues.
- **A feature or a large change**: open an issue or a discussion first, so that its design can be agreed on before
  the code is written. The issues labelled
  [`good first issue`](https://github.com/Lost-Things-Studio/Lost/labels/good%20first%20issue) are a good place to
  start.

A change to the engine should:

- be generic: it would serve a game of another genre as well;
- be configurable rather than hard-coded;
- keep existing projects, scripts and shaders working, or say in the changelog how to move them;
- come with its tests and its documentation.

## Branches and pull requests

1. Fork the repository, or create a branch if you have write access.
2. Branch from `main`. Name the branch after the change: `feat/terrain-holes`, `fix/audio-seek`, `docs/physics-queries`,
   with the same types as the commits (below).
3. Keep one change per branch and per pull request.
4. To bring your branch up to date, merge `main` into it. Do not merge one feature branch into another, and do not
   rewrite a branch others may have checked out.
5. Open a pull request against `main` and fill in its template.
6. The CI builds the engine on Windows and Linux and runs every test. A pull request is merged once it is green and
   reviewed, with a merge commit.

## Commits

Commit messages follow [Conventional Commits](https://www.conventionalcommits.org): one line, `type(scope): summary`,
in the imperative and in lower case.

- **Types**: `feat`, `fix`, `perf`, `refactor`, `test`, `docs`, `build`, `ci` and `chore`.
- **Scopes**: the part of the engine the change is about, such as `physics`, `rendering`, `animation`, `audio`,
  `scripting`, `ui`, `editor`, `game`, `build` or `docs`.

For example: `feat(physics): push a body at a point, and turn it by a torque`.

## Tests

- **`OvTests`** checks what needs no window: `Bin/Release/OvTests/OvTests`.
- **The in-game checks** run scenes with `OvGame`: `Tests/run_game_checks.sh Bin/Release/OvGame/OvGame`.

A fix comes with a test that fails without it, and a feature with tests of what it promises. See
[Testing](Docs/Testing.md) for how to add one.

## Documentation

A change that a game can see is documented in the same pull request:

- **The manual**: the page of [`Docs/`](Docs/README.md) that covers it, with its rules and pitfalls.
- **The changelog**: an entry under `[Unreleased]` in [`CHANGELOG.md`](CHANGELOG.md).
- **The Lua API**: the definition files in `Resources/Engine/Lua/`, and the minor version in
  `Sources/OvCore/include/OvCore/Scripting/Lua/LuaApi.h` when names are added (see
  [Scripting](Docs/Scripting.md#api-version-and-deprecation)).
- **The shader API**: its version, for a change to the public includes (see [Shaders](Docs/Shaders.md)).

The site and the wiki are made from these files: a new page of the manual or a new tutorial needs only its row in its
README's table, and links are written as on GitHub, relative to the file. The `Docs` check fails on a link to nothing;
[Docs/Site/README.md](Docs/Site/README.md) says how to build the site locally.

## Releasing

For the maintainers:

1. A pull request sets the version in `VERSION.txt`, and turns the changelog's `[Unreleased]` into the version's
   section with its date, under a new empty `[Unreleased]`.
2. Once it is merged, the version is tagged on `main`: `git tag -a v0.2.0 -m "Lost 0.2.0"`, then
   `git push origin v0.2.0`.
3. The release workflows build the editor for Windows and Linux, and attach it to the tag's release with the
   examples. The release is made as a draft when it does not exist yet; a tag that does not match `VERSION.txt` fails
   them.
4. The release's notes are written, and it is published.

## Licence

Your contributions are released under the [MIT License](LICENSE) that covers the project.

## Coding Conventions
### File headers
Files that come from Overload keep the header they have:
```cpp
/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/
```
A file added to Lost has no header: the licence of the whole project is in [`LICENSE`](LICENSE).

### Naming
| | |
|-|-|
| N.1 | Custom Types (*structs*, *classes*, *enums*, *typedefs*) use the `UpperCamelCase` notation. |
| N.2 | Functions & methods use the `UpperCamelCase` notation. |
| N.3 | Variables use the `lowerCamelCase` notation (unless specified otherwise, see below). |
| N.4 | Private member variables are prefixed with `m_` (e.g. `m_elapsedTime`). |
| N.5 | Function parameters are prefixed with `p_` (e.g. `p_enabled` ). |
| N.6 | Compile-time constants are prefixed with `k` followed by `UpperCamelCase` (e.g. `kPi`). |
| N.7 | Do not use abbreviations. |
| N.8 | Interfaces are prefixed with `I`, abstract classes with `A`, and enum types with `E`. |
| N.9 | Enum values are in `SHOUT_CASE`. |

### Formatting
| | |
|-|-|
| F.1 | Curly braces must be placed on their own lines, except for the opening brace of lambdas. |
| F.2 | Code must be indented using tabs. |
| F.3 | Keep a low indentation level (use early returns, split functionalities, reduce complexity). |
| F.4 | Always use braces for scopes (*if*, *for*, *while*, etc.). |
| F.5 | Avoid single line `if` statements (e.g. `if (condition) return 0;`). |
| F.6 | Always end your files with an empty line. |
| F.7 | Avoid aligning variable names and values using tabulations. |

### Classes
| | |
|-|-|
| C.1 | Members are ordered by access level (`public`, `protected`, `private`). |
| C.2 | Methods always come first, followed by member variables. |

### Includes
| | |
|-|-|
| I.1 | Includes are in lexicographic order with lowercase precedence (e.g. `aa`, `aA`, `Aa`, `AA`). |
| I.2 | Included file paths are fully specialized (`Project/Namespace/File.h`). |
| I.3 | Include statements use brackets (`<>`) over quotation marks (`""`). |

### Documentation
| | |
|-|-|
| D.1 | Document public types, methods, and functions using the [Javadoc style](https://en.wikipedia.org/wiki/Javadoc). |

### General
| | |
|-|-|
| G.1 | Almost always avoid *macros*. Use `constexpr` whenever possible. |
| G.2 | Always use forward slashes when it comes to paths. |
| G.3 | Prefer anonymous functions over private methods when possible. |
| G.4 | Avoid declaring multiple classes in a single header file. |
| G.5 | Prefer stack allocations over heap allocations. |
| G.6 | Almost always avoid manual heap allocations (`malloc`, `new`, `delete`). |
| G.7 | Avoid raw pointers (use smart pointers when required). |
| G.8 | Use `std::array` over dynamic collections (e.g. `std::vector`) when the size is fixed. |
| G.9 | Use `std::string_view`, `std::span`, and *const references* whenever possible. |
| G.10| Prefer composition over inheritance. |
| G.11| Use assertions to validate inputs when type checks aren't sufficient. |

*Note: some conventions may be missing from this list; when in doubt, follow the code around yours.*

## Thanks!
Thanks for helping Lost!
