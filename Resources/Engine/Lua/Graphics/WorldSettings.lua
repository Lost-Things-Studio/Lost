---@meta

--- The world's weather and daylight, carried to every shader through the engine buffer (ubo_Weather, ubo_Sky);
--- what each value means is up to the shaders
---@class WorldSettings
---@field WindStrength number How hard the wind blows (ubo_Weather.x)
---@field WindSway number Clock of the plants' sway in seconds, below 0 for the game time (ubo_Weather.y)
---@field WindTravel number Clock of the gusts' travel in seconds, below 0 for the game time (ubo_Weather.z)
---@field Wetness number How wet the ground is, 0 to 1 (ubo_Weather.w)
---@field Daylight number The share of the ambient light, 1 by day (ubo_Sky.x)
---@field Snow number How much snow covers the cold ground, 0 to 1 (ubo_Sky.y)
---@field Flash number A lightning flash, 0 to 1 (ubo_Sky.z)
---@field Night number How far into the night, 0 to 1 (ubo_Sky.w)
WorldSettings = {}

--- Creates settings with their default values: a light breeze on a dry day, without snow
---@return WorldSettings
function WorldSettings.new() end
