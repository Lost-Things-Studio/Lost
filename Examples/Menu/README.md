# Menu

![Menu](Screenshot.jpg)

A main menu built with the engine's UI library, in English and in French. Play opens a small scene where a cube moves
with the controls chosen in the settings.

## What to look at

- **`Assets/Scripts/Menu.lua`**: panels, labels and buttons from the UI library, on a canvas that scales with the
  window. Each text is set by its key (`SetTextKey("menu.play")`) and follows the language as soon as it changes.
- **The settings panel**:
  - the language button goes through `Localization.GetLanguages()`, each named in its own language, and
    `Localization.SetLanguage` saves the choice;
  - each action of `Assets/Settings/InputActions.json` shows its first input in words (`Inputs.GetInputName`). A click
    on it waits for the next input (`Inputs.GetPressedInput`) and binds it (`Inputs.SetBinding`), which the engine
    saves; Escape gives up;
  - the volume is the game's own setting, kept with the standard library's `SaveFile`
    (`Assets/Scripts/GameSettings.lua`), written a second after the last change.
- **`Assets/Translations/en.json` and `fr.json`**: the texts by key; the project file names the folder and the
  default language.
- **`Assets/Scenes/Game.loscene`**: `Assets/Scripts/Mover.lua` reads the same actions, so the rebound keys move the
  cube; Escape loads the menu again.

## Read more

- The UI library's [documentation](../../Resources/Engine/Libraries/UI/Docs).
- [Localization](../../Docs/Localization.md): tables, plural forms, the player's language.
- [Input](../../Docs/Input.md): actions and the rebinding menu.
- [Standard library](../../Docs/StandardLibrary.md#savefile) and [Saving](../../Docs/Saving.md).
