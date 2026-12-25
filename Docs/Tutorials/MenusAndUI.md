# Menus and UI

A main menu with the engine's UI library: buttons, a settings panel, texts in two languages, controls the player
rebinds, and a volume kept between sessions. The code quoted here is from the [Menu](../../Examples/Menu/README.md)
example, which runs as it is.

## A canvas and a controller

Game interfaces are drawn on a **canvas**, a component of an actor. The engine's UI library, in Lua, builds panels,
labels and buttons on it.

```lua
local UI = require(":Libraries/UI/Init")

local Menu = {}

function Menu:OnStart()
	local oCanvasActor = Scenes.GetCurrentScene():CreateActor("UI", "")
	local oCanvas = oCanvasActor:AddCanvas()
	oCanvas:SetScalerMode(CanvasScalerMode.SCALE_WITH_SCREEN_SIZE)
	oCanvas:SetReferenceResolution(Vector2.new(1280, 720))

	self.ui = UI.CreateController(oCanvasActor)
	UI.CreateFont("Title", { size = 68 })
	UI.CreateFont("Button", { size = 24 })
end

function Menu:OnDestroy()
	if self.ui then
		self.ui:Destroy()
	end
end

return Menu
```

- `SCALE_WITH_SCREEN_SIZE` lays the interface out for 1280 x 720 and scales it to the window, whatever its size: the
  positions and sizes below are in that resolution.
- `UI.CreateController` ties the library to the canvas. It updates its panels every frame, after every Behaviour's
  `OnLateUpdate`, and keeps from gameplay the clicks, the wheel and the keys it takes (`SetConsumesInput(false)` lets
  them through).
- `UI.CreateFont` registers a font under a name, here the default font at a size, for the panels' `SetFont`.

## Panels, labels and buttons

The controller creates the root panels, and each panel adds its children. Positions are relative to the parent.

```lua
local oRoot = self.ui:Create("DPanel")
oRoot:SetPaintBackground(false)
oRoot:SetPos(0, 0)
oRoot:SetSize(1280, 720)

local oTitle = oRoot:Add("DLabel")
oTitle:SetFont("Title")
oTitle:SetText("A little game")
oTitle:SetPos(80, 110)
oTitle:SetSize(560, 84)

local oPlay = oRoot:Add("DButton")
oPlay:SetFont("Button")
oPlay:SetText("Play")
oPlay:SetPos(80, 290)
oPlay:SetSize(300, 56)
oPlay.DoClick = function() Scenes.Load("Scenes/Game.loscene") end
```

- `DoClick` is called when the button is left clicked.
- `Scenes.Load` replaces the scene at the next frame. The menu's actors go with it, and `OnDestroy` frees the UI.
- `SetVisible(false)` hides a panel and its children: the example's settings panel is built once, then shown and
  hidden.

## Texts in several languages

Rather than a text, a label can take a **key**, looked up in the translation table of the player's language.

1. Create a `Translations` folder in `Assets`, with one JSON file per language: `en.json`, `fr.json`…

   ```json
   {
   	"name": "Français",
   	"strings": {
   		"menu.title": "Un petit jeu",
   		"menu.play": "Jouer",
   		"menu.settings": "Réglages",
   		"menu.quit": "Quitter"
   	}
   }
   ```

2. Name the folder and the default language in **Window > Project Settings > Windowing**: **Translations**
   `Translations` and **Default language** `en` (`translations` and `default_language` in the `.loproject` file).
3. Use the keys: `oTitle:SetTextKey("menu.title")` in place of `SetText`.

A label with a key changes as soon as the language does. The player's choice is kept by the engine:

```lua
function Menu:NextLanguage()
	local tLanguages = Localization.GetLanguages()
	for i, tLanguage in ipairs(tLanguages) do
		if tLanguage.code == Localization.GetLanguage() then
			Localization.SetLanguage(tLanguages[i % #tLanguages + 1].code)
			break
		end
	end
end
```

`GetLanguages` lists the project's tables, each with its `code` and its `name`, written in its own language. See
[Localization](../Localization.md) for plural forms and fonts by language.

## Controls the player rebinds

The project's input actions (see [An animated character](AnimatedCharacter.md#actions-not-keys)) can be rebound while
the game runs, and the engine saves the player's bindings by itself.

```lua
-- One button per action, which shows the action's first input
for i, sAction in ipairs(Inputs.GetActionNames()) do
	local sInput = Inputs.GetBindings(sAction)[1]
	-- Inputs.GetInputName(sInput) is the input in words, for the button
end

-- Once the player clicked an action's button, the next input pressed takes its first slot
function Menu:OnUpdate()
	if not self.sWaiting then
		return
	end

	local sInput = Inputs.GetPressedInput()
	if sInput and sInput ~= "MOUSE_LEFT" then
		if sInput ~= "ESCAPE" then
			Inputs.SetBinding(self.sWaiting, 1, sInput)
		end
		self.sWaiting = nil
	end
end
```

`Inputs.ResetBindings()` goes back to the project's defaults. See [Input](../Input.md).

## Settings kept between sessions

What the engine does not keep itself, such as a volume, goes in a save file of the game. The standard library's
`SaveFile` writes JSON in the player's save folder, with a version to migrate old files:

```lua
local Std = require(":Libraries/Std/Init")

local GameSettings = {}

local oFile = Std.SaveFile.New("settings.json", { version = 1, migrations = {} })
local tData = oFile:Read() or { volume = 0.8 }

function GameSettings.GetVolume()
	return tData.volume
end

function GameSettings.SetVolume(nVolume)
	tData.volume = math.max(0, math.min(1, nVolume))
	Audio.SetVolume("Master", tData.volume)
	oFile:Schedule(function() return tData end)
end

return GameSettings
```

- This script is a module, required by the menu as `require("Scripts/GameSettings")`. It is loaded once, and its
  table is shared: the game scene reads the same volume.
- `Schedule` writes the file a second after the last change, so a value changed ten times in a row is written once.
- `Audio.SetVolume("Master", ...)` sets the volume of every sound. See [Audio](../Audio.md) for buses and
  [Saving](../Saving.md) for the save folder.

## Going further

- The UI library describes itself: its entry point,
  [`Init.lua`](../../Resources/Engine/Libraries/UI/Init.lua), and each panel's file in
  [`Panels`](../../Resources/Engine/Libraries/UI/Panels) list what they offer, and its
  [documentation](../../Resources/Engine/Libraries/UI/Docs) covers panels in the 3D world and what the engine
  limits.
- [Rendering](../Rendering.md) explains how UI text is drawn, its fonts, and lit UI in the world.

Next: [Building and shipping](BuildingAndShipping.md).
