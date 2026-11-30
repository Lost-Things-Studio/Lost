---@meta

--- Represents the 3D transformations applied to an actor
---@class Transform : Component
Transform = {}

--- Defines the anchor preset used by Transform UI data
---@enum AnchorPreset
AnchorPreset = {
	TOP_LEFT = 0,
	TOP_CENTER = 1,
	TOP_RIGHT = 2,
	MIDDLE_LEFT = 3,
	CENTER = 4,
	MIDDLE_RIGHT = 5,
	BOTTOM_LEFT = 6,
	BOTTOM_CENTER = 7,
	BOTTOM_RIGHT = 8,
	HORIZONTAL_STRETCH_TOP = 9,
	HORIZONTAL_STRETCH_MIDDLE = 10,
	HORIZONTAL_STRETCH_BOTTOM = 11,
	VERTICAL_STRETCH_LEFT = 12,
	VERTICAL_STRETCH_CENTER = 13,
	VERTICAL_STRETCH_RIGHT = 14,
	STRETCH_BOTH = 15
}

--- Alias for SetLocalPosition
---@param position Vector3
function Transform:SetPosition(position) end

--- Alias for SetLocalRotation
---@param rotation Quaternion
function Transform:SetRotation(rotation) end

--- Alias for SetLocalScale
---@param scale Vector3
function Transform:SetScale(scale) end

--- Sets the position of the transform in the local space
---@param position Vector3
function Transform:SetLocalPosition(position) end

--- Sets the rotation of the transform in the local space
---@param rotation Quaternion
function Transform:SetLocalRotation(rotation) end

--- Sets the scale of the transform in the local space
---@param scale Vector3
function Transform:SetLocalScale(scale) end

--- Sets the position of the transform in world space
---@param position Vector3
function Transform:SetWorldPosition(position) end

--- Sets the rotation of the transform in world space
---@param rotation Quaternion
function Transform:SetWorldRotation(rotation) end

--- Sets the scale of the transform in world space
---@param scale Vector3
function Transform:SetWorldScale(scale) end

--- Alias for GetWorldPosition
---@return Vector3
function Transform:GetPosition() end

--- Alias for GetWorldRotation
---@return Quaternion
function Transform:GetRotation() end

--- Alias for GetWorldScale
---@return Vector3
function Transform:GetScale() end

--- Returns the position in local space
---@return Vector3
function Transform:GetLocalPosition() end

--- Returns the rotation in local space
---@return Quaternion
function Transform:GetLocalRotation() end

--- Returns the scale in local space
---@return Vector3
function Transform:GetLocalScale() end

--- Returns the position in world space
---@return Vector3
function Transform:GetWorldPosition() end

--- Returns the rotation in world space
---@return Quaternion
function Transform:GetWorldRotation() end

--- Returns the scale in world space
---@return Vector3
function Transform:GetWorldScale() end

--- Alias for GetWorldForward
---@return Vector3
function Transform:GetForward() end

--- Alias for GetWorldUp
---@return Vector3
function Transform:GetUp() end

--- Alias for GetWorldRight
---@return Vector3
function Transform:GetRight() end

--- Returns the transform local forward
---@return Vector3
function Transform:GetLocalForward() end

--- Returns the transform local up
---@return Vector3
function Transform:GetLocalUp() end

--- Returns the transform local right
---@return Vector3
function Transform:GetLocalRight() end

--- Returns the transform world forward
---@return Vector3
function Transform:GetWorldForward() end

--- Returns the transform world up
---@return Vector3
function Transform:GetWorldUp() end

--- Returns the transform world right
---@return Vector3
function Transform:GetWorldRight() end

--- Enables UI transform data on this transform
function Transform:EnableUIData() end

--- Disables UI transform data on this transform
function Transform:DisableUIData() end

--- Returns whether this transform carries UI data
---@return boolean
function Transform:HasUIData() end

--- Returns whether this transform is currently driven by a parent Canvas hierarchy
---@return boolean
function Transform:HasActiveUIData() end

--- Returns the anchored UI position
---@return Vector2
function Transform:GetUIPosition() end

--- Defines the anchored UI position
---@param position Vector2
function Transform:SetUIPosition(position) end

--- Returns the UI rotation in degrees
---@return number
function Transform:GetUIRotation() end

--- Defines the UI rotation in degrees
---@param rotation number
function Transform:SetUIRotation(rotation) end

--- Returns the UI scale
---@return Vector2
function Transform:GetUIScale() end

--- Defines the UI scale
---@param scale Vector2
function Transform:SetUIScale(scale) end

--- Returns the UI size, as it was set
---@return Vector2
function Transform:GetUISize() end

--- Defines the UI size. An axis left to zero takes the element's own size (its image's, its text's) unless
--- SetUISizeFromContent(false) was called
---@param size Vector2
function Transform:SetUISize(size) end

--- Returns true when an axis of the UI size left to zero takes the element's own size (the default)
---@return boolean
function Transform:IsUISizeFromContent() end

--- Defines what an axis of the UI size left to zero means: the element's own size (true, the default) or zero (false)
---@param fromContent boolean
function Transform:SetUISizeFromContent(fromContent) end

--- Returns the four corners of the UI element as the engine draws it for a view of the given size (the game's view,
--- Inputs.GetViewportSize(), by default), on its canvas, from the canvas's top-left corner, X right and Y down, in
--- canvas units: its top-left, top-right, bottom-right and bottom-left corners as it stands unturned. Anchors,
--- stretching, layouts, pivots, rotations and scales are all applied. Nothing for an actor not drawn as a UI element
---@param renderSize? Vector2
---@return Vector2|nil, Vector2|nil, Vector2|nil, Vector2|nil
function Transform:GetUICorners(renderSize) end

--- Returns the smallest upright rectangle holding the UI element as it is drawn (see GetUICorners): its top-left corner
--- and its size, in canvas units. Nil for an actor not drawn as a UI element
---@param renderSize? Vector2
---@return Vector2|nil, Vector2|nil
function Transform:GetUIRect(renderSize) end

--- Returns true when a point of the canvas (from its top-left corner, Y down, in canvas units) lies on the UI element as
--- it is drawn, turned and scaled
---@param point Vector2
---@param renderSize? Vector2
---@return boolean
function Transform:IsUIPointInside(point, renderSize) end

--- Returns the normalized pivot in range [-1, 1]
---@return Vector2
function Transform:GetUIPivot() end

--- Defines the normalized pivot in range [-1, 1]
---@param pivot Vector2
function Transform:SetUIPivot(pivot) end

--- Returns the UI anchor preset
---@return AnchorPreset
function Transform:GetUIAnchorPreset() end

--- Defines the UI anchor preset
---@param anchorPreset AnchorPreset
function Transform:SetUIAnchorPreset(anchorPreset) end

--- Returns true if the UI element clips its children to its rectangle
---@return boolean
function Transform:GetUIClipChildren() end

--- Defines whether the UI element clips its children to its rectangle: what falls outside of it is not drawn, on a
--- screen space canvas as on a world space one, the element turned or not. A clip inside another is cut by both while
--- both are upright on the canvas; with one turned, by the innermost
---@param clip boolean
function Transform:SetUIClipChildren(clip) end

--- Returns the actor that owns this component
---@return Actor
function Transform:GetOwner() end
