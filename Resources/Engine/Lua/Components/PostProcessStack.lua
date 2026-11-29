---@meta

--- Component that holds settings values for each post-processing effect
---@class PostProcessStack : Component
PostProcessStack = {}

--- Returns the actor that owns this component
---@return Actor
function PostProcessStack:GetOwner() end

--- Returns the tonemapping settings
---@return TonemappingSettings
function PostProcessStack:GetTonemappingSettings() end

--- Returns the bloom settings
---@return BloomSettings
function PostProcessStack:GetBloomSettings() end

--- Returns the auto-exposure settings
---@return AutoExposureSettings
function PostProcessStack:GetAutoExposureSettings() end

--- Returns the FXAA settings
---@return FXAASettings
function PostProcessStack:GetFXAASettings() end

--- Returns the distance fog settings
---@return FogSettings
function PostProcessStack:GetFogSettings() end

--- Returns the world's weather and daylight values (a copy: set it back with SetWorldSettings)
---@return WorldSettings
function PostProcessStack:GetWorldSettings() end

--- Defines the tonemapping settings
---@param settings TonemappingSettings
function PostProcessStack:SetTonemappingSettings(settings) end

--- Defines the bloom settings
---@param settings BloomSettings
function PostProcessStack:SetBloomSettings(settings) end

--- Defines the auto-exposure settings
---@param settings AutoExposureSettings
function PostProcessStack:SetAutoExposureSettings(settings) end

--- Defines the FXAA settings
---@param settings FXAASettings
function PostProcessStack:SetFXAASettings(settings) end

--- Defines the distance fog settings
---@param settings FogSettings
function PostProcessStack:SetFogSettings(settings) end

--- Defines the world's weather and daylight values, read by the shaders from the next frame on
---@param settings WorldSettings
function PostProcessStack:SetWorldSettings(settings) end

--- Returns the material in a custom effect slot (1 to GetCustomEffectCount()), or nil
---@param index integer
---@return MaterialData?
function PostProcessStack:GetCustomEffect(index) end

--- Puts a material in a custom effect slot (1 to GetCustomEffectCount()), or empties it with nil. The custom effects
--- are drawn over the whole frame, slot after slot, before the built-in effects: a custom effect's shader reads the
--- frame from `_InputTexture` and the scene's depth from `_SceneDepth` (see Docs/Shaders.md)
---@param index integer
---@param material Material?
function PostProcessStack:SetCustomEffect(index, material) end

--- Returns the number of custom effect slots
---@return integer
function PostProcessStack:GetCustomEffectCount() end
