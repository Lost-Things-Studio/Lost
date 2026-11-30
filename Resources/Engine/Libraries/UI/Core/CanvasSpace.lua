--- Conversions between the viewport (pixels, top-left origin) and canvas space (canvas units,
--- top-left origin), from the scale and the size the engine draws the canvas with (Canvas:GetScale and
--- GetSize). A world space canvas isn't scaled with the viewport: it covers its reference resolution,
--- and its world scale converts its units.
---@class UICanvasSpace
local CanvasSpace = {}

local function ClampCanvasSize(value)
	return value == value and value ~= math.huge and value ~= -math.huge and math.max(value, 1) or 1
end

--- Returns true when the canvas is drawn in the world rather than over the screen
---@param canvas Canvas
---@return boolean
function CanvasSpace.IsWorldSpace(canvas)
	return canvas:GetRenderMode() == CanvasRenderMode.WORLD_SPACE
end

--- Returns the number of viewport pixels covered by one canvas unit, 1 for a world space canvas
---@param canvas Canvas
---@param viewportWidth number
---@param viewportHeight number
---@return number
function CanvasSpace.GetScale(canvas, viewportWidth, viewportHeight)
	return canvas:GetScale(Vector2.new(viewportWidth, viewportHeight))
end

--- Returns the canvas size in canvas units
---@param canvas Canvas
---@param viewportWidth number
---@param viewportHeight number
---@return number, number
function CanvasSpace.GetSize(canvas, viewportWidth, viewportHeight)
	local size = canvas:GetSize(Vector2.new(viewportWidth, viewportHeight))
	return size.x, size.y
end

--- Converts a viewport position into canvas space. The canvas is centered in the viewport. A world
--- space canvas is reached by a ray instead (see Controller:ViewportToCanvas).
---@param canvas Canvas
---@param viewportWidth number
---@param viewportHeight number
---@param x number
---@param y number
---@return number, number
function CanvasSpace.ViewportToCanvas(canvas, viewportWidth, viewportHeight, x, y)
	local scale = CanvasSpace.GetScale(canvas, viewportWidth, viewportHeight)
	local canvasWidth, canvasHeight = CanvasSpace.GetSize(canvas, viewportWidth, viewportHeight)

	return
		(x - ClampCanvasSize(viewportWidth) * 0.5) / scale + canvasWidth * 0.5,
		(y - ClampCanvasSize(viewportHeight) * 0.5) / scale + canvasHeight * 0.5
end

return CanvasSpace
