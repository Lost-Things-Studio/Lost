-- A ray from a camera through a point of the screen: the mouse, for what a click points at. The point is taken back
-- through the camera's projection and view, from the near plane to the far one
local ScreenRay = {}

local function Unproject(mInverse, nX, nY, nDepth)
	local vPoint = mInverse * Vector4.new(nX, nY, nDepth, 1)
	return Vector3.new(vPoint.x / vPoint.w, vPoint.y / vPoint.w, vPoint.z / vPoint.w)
end

--- Returns the ray's origin and its direction (normalized) through a point of the screen, in pixels from the top left
---@param oCamera Camera
---@param vScreen Vector2
---@return Vector3, Vector3
function ScreenRay.Through(oCamera, vScreen)
	local vSize = Inputs.GetViewportSize()
	local nX = vScreen.x / vSize.x * 2 - 1
	local nY = 1 - vScreen.y / vSize.y * 2
	local mInverse = (oCamera:GetProjectionMatrix() * oCamera:GetViewMatrix()):Inverse()
	local vNear = Unproject(mInverse, nX, nY, -1)
	local vFar = Unproject(mInverse, nX, nY, 1)
	return vNear, (vFar - vNear):Normalize()
end

--- Returns the ray through the mouse cursor
---@param oCamera Camera
---@return Vector3, Vector3
function ScreenRay.FromMouse(oCamera)
	return ScreenRay.Through(oCamera, Inputs.GetMousePos())
end

return ScreenRay
