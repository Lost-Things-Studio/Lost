---@meta

--- Defines how a Canvas scales UI elements
---@enum CanvasScalerMode
CanvasScalerMode = {
	CONSTANT_PIXEL_SIZE = 0,
	SCALE_WITH_SCREEN_SIZE = 1
}

---@enum CanvasScreenMatchMode
CanvasScreenMatchMode = {
	MATCH_WIDTH_OR_HEIGHT = 0,
	EXPAND = 1,
	SHRINK = 2
}

--- Defines where a Canvas is drawn: over the screen, or as a plane of the scene laid on its actor's local XY plane
--- and facing its local +Z
---@enum CanvasRenderMode
CanvasRenderMode = {
	SCREEN_SPACE = 0,
	WORLD_SPACE = 1
}

--- Represents a root canvas for in-game user interface elements
---@class Canvas : Component
Canvas = {}

--- Returns the actor that owns this component
---@return Actor
function Canvas:GetOwner() end

--- Returns the reference resolution used by the canvas
---@return Vector2
function Canvas:GetReferenceResolution() end

--- Defines the reference resolution used by the canvas
---@param referenceResolution Vector2
function Canvas:SetReferenceResolution(referenceResolution) end

--- Returns the canvas scale factor
---@return number
function Canvas:GetScaleFactor() end

--- Defines the canvas scale factor
---@param scaleFactor number
function Canvas:SetScaleFactor(scaleFactor) end

--- Returns the canvas scaler mode
---@return CanvasScalerMode
function Canvas:GetScalerMode() end

--- Defines the canvas scaler mode
---@param scalerMode CanvasScalerMode
function Canvas:SetScalerMode(scalerMode) end

--- Returns the screen match mode used with SCALE_WITH_SCREEN_SIZE
---@return CanvasScreenMatchMode
function Canvas:GetScreenMatchMode() end

--- Defines the screen match mode used with SCALE_WITH_SCREEN_SIZE
---@param screenMatchMode CanvasScreenMatchMode
function Canvas:SetScreenMatchMode(screenMatchMode) end

--- Returns the match width/height factor in range [0, 1]
---@return number
function Canvas:GetMatchWidthOrHeight() end

--- Defines the match width/height factor in range [0, 1]
---@param value number
function Canvas:SetMatchWidthOrHeight(value) end

--- Returns where the canvas is drawn
---@return CanvasRenderMode
function Canvas:GetRenderMode() end

--- Defines where the canvas is drawn
---@param renderMode CanvasRenderMode
function Canvas:SetRenderMode(renderMode) end

--- Returns the size of one canvas unit in world units, used in world space
---@return number
function Canvas:GetWorldScale() end

--- Defines the size of one canvas unit in world units, used in world space. A world space canvas is as many units
--- wide and tall as its reference resolution, whatever the scaler mode
---@param worldScale number
function Canvas:SetWorldScale(worldScale) end

--- Returns the number of view pixels one canvas unit covers, as the engine draws it for a view of the given size
--- (the game's view, Inputs.GetViewportSize(), by default): 1 for a world space canvas
---@param renderSize? Vector2
---@return number
function Canvas:GetScale(renderSize) end

--- Returns the size the canvas covers, in canvas units, as the engine draws it for a view of the given size (the
--- game's view by default): a world space canvas, or one of constant pixel size, covers its reference resolution
---@param renderSize? Vector2
---@return Vector2
function Canvas:GetSize(renderSize) end
