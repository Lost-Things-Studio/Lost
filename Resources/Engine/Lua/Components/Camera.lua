---@meta

--- Represents a camera entity. Its position will determine its view matrix
---@class Camera : Component
Camera = {}

--- Returns the actor that owns this component
---@return Actor
function Camera:GetOwner() end

--- Returns the field of view of the camera (Perspective)
---@return number
function Camera:GetFov() end

--- Returns the size of the camera (Orthographic)
---@return number
function Camera:GetSize() end

--- Returns the distance between the camera and its near plane
---@return number
function Camera:GetNear() end

--- Returns the distance between the camera and its far plane
---@return number
function Camera:GetFar() end

--- Returns the background color used before rendering the scene with this camera
---@return Vector3
function Camera:GetClearColor() end

--- Defines the field of view of the camera (Perspective)
---@param fov number
function Camera:SetFov(fov) end

--- Defines the size of the camera (Orthographic)
---@param size number
function Camera:SetSize(size) end

--- Defines the distance between the camera and its near plane
---@param near number
function Camera:SetNear(near) end

--- Defines the distance between the camera and its far plane
---@param far number
function Camera:SetFar(far) end

--- Defines the background color used before rendering the scene with this camera
---@param color Vector3
function Camera:SetClearColor(color) end

--- Returns true if the camera is culling geometry outside of its frustum
---@return boolean
function Camera:HasFrustumGeometryCulling() end

--- Returns true if the camera is culling lights outside of its frustum
---@return boolean
function Camera:HasFrustumLightCulling() end

--- Returns true if the camera renders opaque geometry to the depth buffer before shading it
---@return boolean
function Camera:HasDepthPrePass() end

--- Returns the projection mode used by the camera (Orthographic or Perspective)
---@return ProjectionMode
function Camera:GetProjectionMode() end

--- Defines if the camera should cull geometry outside of its frustum
---@param enabled boolean
function Camera:SetFrustumGeometryCulling(enabled) end

--- Defines if the camera should cull lights outside of its frustum
---@param enabled boolean
function Camera:SetFrustumLightCulling(enabled) end

--- Defines if the camera should render opaque geometry to the depth buffer before shading it
--- (removes overdraw, at the cost of drawing opaque geometry twice)
---@param enabled boolean
function Camera:SetDepthPrePass(enabled) end

--- Defines the projection mode the camera should be using (Orthographic or Perspective)
---@param mode ProjectionMode
function Camera:SetProjectionMode(mode) end

--- Makes the camera draw the scene into a texture before each frame, for a surface of the scene to show it: a scope, a
--- mirror, a screen, a model on a menu. The texture is made by Resources.CreateTexture with the Format "HDR", and gives
--- the image its size and its proportions. The camera is then no longer one the frame can be drawn with
--- (Scene:GetMainCamera); while its actor is inactive, the texture keeps the last image drawn. nil makes it draw the
--- frame again. Not saved with the scene. Returns false, with a warning, for a value a camera cannot draw into: it
--- keeps what it had
---@param texture Texture|nil
---@return boolean
function Camera:SetTargetTexture(texture) end

--- Returns the texture the camera draws into, or nil
---@return Texture|nil
function Camera:GetTargetTexture() end

--- Returns the view matrix, from the camera's transform as it stands now (the engine's, used to draw)
---@return Matrix4
function Camera:GetViewMatrix() end

--- Returns the projection matrix for a view of the given size (the game's view, Inputs.GetViewportSize(), by default)
---@param renderSize? Vector2
---@return Matrix4
function Camera:GetProjectionMatrix(renderSize) end

--- Returns where a world position falls on a view of the given size (the game's view by default), in pixels from its
--- top-left corner, then its depth in front of the camera; nil for a position on or behind the camera's plane
---@param position Vector3
---@param renderSize? Vector2
---@return Vector2|nil, number|nil
function Camera:WorldToScreen(position, renderSize) end
