# Getting started

From nothing to a scene that runs: getting Lost, creating a project, finding your way in the editor, and a first
script.

## Get Lost

- **A release**: download the editor for Windows or Linux from the
  [releases](https://github.com/Lost-Things-Studio/Lost/releases), extract it anywhere, and run `OvEditor`.
- **From the sources**: clone the repository and build it, with Visual Studio 2022 on Windows or Clang on Linux; the
  [README](https://github.com/Lost-Things-Studio/Lost#building) gives the commands. The editor is then in
  `Bin/<configuration>/OvEditor`.

Lost needs OpenGL 4.5. On Linux, the editor also needs `zenity` for its dialogs.

## The Project Hub

The editor opens on the Project Hub:

- **New Project** asks where to create the project and under which name, and writes the path in the field beside it.
  **GO** creates the folder, its `Assets` folder and its `.loproject` file, then opens it.
- **Open Project** opens an existing project from its `.loproject`. An Overload 1.9 project (`.ovproject`) opens too:
  see [Coming from Overload](../ComingFromOverload.md).
- Below, the projects opened before, each with its **Open** button.

To try Lost before making anything, open one of the [examples](../../Examples/README.md): each is a ready project.

## The editor

| Panel | What it is for |
| --- | --- |
| **Scene View** | The scene being edited, seen from a free camera. Select an actor by clicking it, move it with the gizmo |
| **Game View** | The scene through its main camera, as the player sees it |
| **Hierarchy** | The scene's actors, their parents and children. Drag an actor onto another to parent it |
| **Inspector** | The selected actor: its name, its components and their values, its scripts |
| **Asset Browser** | The engine's resources (`Engine`) and the project's (`Assets`). Right-click a folder to create in it |
| **Console** | What the engine and the scripts log, warnings and errors in colour |
| **Toolbar** | The gizmo's mode, and Play, Pause, Stop and Next Frame |

The **Window** menu opens the other panels: Project Settings, Material Editor, Animation Graph Editor, Asset
Properties, Frame Info, Hardware Info. **Layout > Reset** puts the panels back where they started.

In the Scene View:

| Input | Action |
| --- | --- |
| Right mouse button held, and the mouse | Look around |
| Right mouse button held, and W, A, S, D, Q, E | Fly forward, left, back, right, down, up (Shift to go faster) |
| Middle mouse button held | Pan |
| Mouse wheel | Move forward or back |
| F | Frame the selected actor |
| W, E, R | The gizmo moves, rotates or scales |

## A first scene

1. In the Asset Browser, right-click `Assets`, then **Create.. > Scene**, type `Main` and press Enter. A new scene
   comes with a camera, a sun, a sky and a post process stack. Double-click `Main.loscene` to open it.
2. **Actors > Primitives > Cube** adds a cube in front of the camera. Move it with the gizmo, or type its position in
   the Inspector's Transform.
3. Right-click `Assets`, then **Create.. > Material > Standard**, and name it `Red`. Double-click it: the Material
   Editor opens. Set its colour, `u_Albedo`, then **Save**.
4. Select the cube, and drag `Red.lomat` from the Asset Browser onto the material slot of its **Material Renderer**.
5. **File > Save Scene** (Ctrl+S).

Every edit can be undone with Ctrl+Z, and the window's title ends with `*` while the scene has changes not saved: see
[Editor](../Editor.md).

## A first script

Scripts are Lua files, and a script attached to an actor is a **Behaviour**: a table whose functions the engine calls.

1. Select the cube. In the Inspector, **Add Component...**, type `Spinner`, then choose **Create Script...**. The
   script is created among the project's assets and attached to the cube.
2. Open `Spinner.lua` (double-click it in the Asset Browser, or **Open Code Editor**) and write:

   ```lua
   local Spinner =
   {
   	nDegreesPerSecond = 45.0,
   	vAxis = Vector3.new(0, 1, 0)
   }

   function Spinner:OnUpdate(nDeltaTime)
   	local oTransform = self.owner:GetTransform()
   	local qStep = Quaternion.new(self.vAxis * (self.nDegreesPerSecond * nDeltaTime))
   	oTransform:SetLocalRotation(qStep * oTransform:GetLocalRotation())
   end

   return Spinner
   ```

3. Save the file. The two fields with a default value, `nDegreesPerSecond` and `vAxis`, are now properties of the
   script in the Inspector: each actor using the script can have its own values.
4. Press **Play** in the toolbar. The cube turns in the Game View. **Stop** puts the scene back as it was before Play.

`self.owner` is the actor the Behaviour is on, and `OnUpdate` receives the time the frame took, in seconds. The
[Scripting](../Scripting.md) page lists the other callbacks (`OnStart`, `OnFixedUpdate`, collisions, triggers…), and
the [Lua API](../../Resources/Engine/Lua) every function a script can call.

To get completion and these descriptions in your code editor, point a Lua language server at `Resources/Engine/Lua`:
**Resources > Regenerate Scripting Project Files** writes its configuration in the project.

## The scene a game starts with

A game opens the project's start scene. Open **Window > Project Settings**, and in **Scene Management**, drag
`Main.loscene` from the Asset Browser onto **Start scene**. The project is ready to be built: see
[Building and shipping](BuildingAndShipping.md).

## Next

- [Your first game](FirstGame.md): bodies, a ball thrown at the mouse, a HUD.
- The [HelloLost](../../Examples/HelloLost/README.md) example: this scene, finished, with a text over it.
