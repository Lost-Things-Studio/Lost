-- The game's own settings, kept in the save folder by the standard library's SaveFile. The language and the controls
-- need none of this: the engine keeps them itself (language.json and input_bindings.json)
local Std = require(":Libraries/Std/Init")

local GameSettings = {}

local oFile = Std.SaveFile.New("settings.json", { version = 1, migrations = {} })
local tData = oFile:Read() or { volume = 0.8 }

--- Returns the volume of every sound, from 0 to 1
function GameSettings.GetVolume()
	return tData.volume
end

--- Sets the volume of every sound, and writes the file a second after the last change: a value changed ten times in a
--- row is written once
function GameSettings.SetVolume(nVolume)
	tData.volume = math.max(0, math.min(1, nVolume))
	Audio.SetVolume("Master", tData.volume)
	oFile:Schedule(function() return tData end)
end

--- Applies what the file holds; the game calls it once, as it starts
function GameSettings.Apply()
	Audio.SetVolume("Master", tData.volume)
end

return GameSettings
