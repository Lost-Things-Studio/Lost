---@meta

--- Represents a Sound resource handle. Sound() makes an empty reference, to declare a sound property of a script; a
--- sound from Resources.GetSound tells its length, and whether it is streamed (see the engine's Docs/Audio.md)
---@class Sound
---@overload fun(): Sound
Sound = {}

--- Returns the path of the sound file it was loaded from
---@return string
function Sound:GetPath() end

--- Returns its length, in seconds
---@return number
function Sound:GetLength() end

--- Returns true for a sound of 30 seconds or more: its file is kept and decoded as it plays, rather than read whole
--- into memory
---@return boolean
function Sound:IsStreamed() end
