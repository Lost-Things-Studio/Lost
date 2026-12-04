---@meta

--- Shapes drawn on a user interface element: rectangles, gradients, outlines, lines, polylines with their joints,
--- circles and rounded rectangles, each in its colour. They are in the element's space: from its top-left corner, Y
--- down, in UI units, as a panel's Paint(width, height) sees it. They stay until Clear, so that a panel draws them again
--- when it changes rather than at every frame. They are drawn above the element's Image and below its Text, clipped as
--- they are, and never lit (see the engine's Docs/Rendering.md)
---@class Drawing : Component
Drawing = {}

--- Returns the actor that owns this component
---@return Actor
function Drawing:GetOwner() end

--- Takes every shape away
function Drawing:Clear() end

--- Draws a rectangle, filled. A negative size goes left, or up, from the position
---@param x number
---@param y number
---@param width number
---@param height number
---@param color Vector4
function Drawing:DrawRect(x, y, width, height, color) end

--- Draws a rectangle that goes from one colour to the other: from top to bottom, or from left to right
---@param x number
---@param y number
---@param width number
---@param height number
---@param from Vector4
---@param to Vector4
---@param horizontal? boolean false by default
function Drawing:DrawGradient(x, y, width, height, from, to, horizontal) end

--- Draws the border of a rectangle, inside it: as thick as given, half the rectangle at most
---@param x number
---@param y number
---@param width number
---@param height number
---@param thickness number
---@param color Vector4
function Drawing:DrawOutline(x, y, width, height, thickness, color) end

--- Draws a line, its ends square and on its points
---@param x1 number
---@param y1 number
---@param x2 number
---@param y2 number
---@param thickness number
---@param color Vector4
function Drawing:DrawLine(x1, y1, x2, y2, thickness, color) end

--- Draws a line through points, its joints filled: mitred, or cut square across when a corner is too sharp. A point is a
--- Vector2, or a table with x, y and its own width w; a point at the place of the one before is left out. Raises an
--- error for a point of another kind
---@param points (Vector2|{ x: number, y: number, w: number|nil })[]
---@param thickness number Where a point has no width of its own
---@param color Vector4
---@param closed? boolean Joins the last point to the first (false by default)
function Drawing:DrawPolyline(points, thickness, color, closed) end

--- Draws a circle, filled
---@param x number Its centre
---@param y number
---@param radius number
---@param color Vector4
---@param segments? integer As many as its size needs by default
function Drawing:DrawCircle(x, y, radius, color, segments) end

--- Draws a rectangle with rounded corners, filled. The radius is half the rectangle's smaller side at most
---@param x number
---@param y number
---@param width number
---@param height number
---@param radius number
---@param color Vector4
function Drawing:DrawRoundedRect(x, y, width, height, radius, color) end

--- Returns the number of shapes drawn since the last Clear (a shape too small to be seen is not one)
---@return integer
function Drawing:GetShapeCount() end
