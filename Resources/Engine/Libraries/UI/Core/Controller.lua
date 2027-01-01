local Array = Resources.GetScript(":Libraries/UI/Core/Array.lua")
local CanvasSpace = Resources.GetScript(":Libraries/UI/Core/CanvasSpace.lua")
local Keyboard = Resources.GetScript(":Libraries/UI/Core/Keyboard.lua")
local Registry = Resources.GetScript(":Libraries/UI/Core/Registry.lua")
local WorldSpace = Resources.GetScript(":Libraries/UI/Core/WorldSpace.lua")

-- Registers the base class, which every controller root relies on
Resources.GetScript(":Libraries/UI/Panels/Panel.lua")

--- Owns a canvas and the panels created on it. Dispatches inputs and runs the think, layout and
--- paint passes. It updates itself every frame, after every Behaviour's OnLateUpdate (once the camera
--- has moved), and keeps from gameplay the input it takes, before any Behaviour reads it (see
--- SetConsumesInput).
---@class UIController
local Controller = {}
Controller.__index = Controller

local kMaxLayoutPasses = 4

-- The names Inputs.Consume gives the mouse buttons the controller reads
local kMouseButtonInputs = {
	[MouseButton.BUTTON_LEFT] = "MOUSE_LEFT",
	[MouseButton.BUTTON_RIGHT] = "MOUSE_RIGHT",
	[MouseButton.BUTTON_MIDDLE] = "MOUSE_MIDDLE"
}

-- The controllers whose focused panel takes the keyboard: it stays captured while any does
local keyboardCapturers = {}

local function UpdateKeyboardCapture(self)
	keyboardCapturers[self] = (self.m_ConsumesInput and self.m_Focused ~= nil) or nil
	Inputs.SetKeyboardCaptured(next(keyboardCapturers) ~= nil)
end

local function IsInSubtree(panel, root)
	while panel do
		if panel == root then
			return true
		end

		panel = panel.m_Parent
	end

	return false
end

local function IsInteractive(panel)
	while panel do
		if panel.m_Removed or not panel.m_Visible or panel.m_Culled or panel.m_WorldHidden or not panel.m_Enabled then
			return false
		end

		panel = panel.m_Parent
	end

	return true
end

-- Returns the top-most panel accepting the cursor, false when a disabled panel blocks it, or nil.
-- The position is local to the panel.
local function HitTest(panel, x, y)
	if not panel.m_Visible or panel.m_Culled or panel.m_WorldHidden then
		return nil
	end

	if x < 0 or y < 0 or x >= panel.m_Width or y >= panel.m_Height then
		return nil
	end

	if not panel.m_Enabled then
		if panel.m_MouseInputEnabled then
			return false
		end

		return nil
	end

	local children = panel.m_Children

	for i = #children, 1, -1 do
		local child = children[i]

		-- A panel scaled to zero covers no area
		if child.m_ScaleX ~= 0 and child.m_ScaleY ~= 0 then
			local hit = HitTest(child, child:ParentToLocal(x, y))

			if hit ~= nil then
				return hit
			end
		end
	end

	if panel.m_MouseInputEnabled then
		return panel
	end

	return nil
end

-- The callbacks may add, move or remove children: a pass walks a copy of the list, when there is one
local function GetChildren(panel)
	local children = panel.m_Children

	if children[1] == nil then
		return children
	end

	return Array.Copy(children)
end

local function Think(panel, deltaTime)
	if panel.m_Removed or not panel.m_Visible then
		return
	end

	panel:Think(deltaTime)

	local children = GetChildren(panel)

	for i = 1, #children do
		Think(children[i], deltaTime)
	end
end

local function Layout(panel)
	if panel.m_Removed or not panel.m_Visible or not panel.m_Changed then
		return false
	end

	local laidOut = false

	if panel.m_LayoutDirty then
		panel:PerformLayout(panel.m_Width, panel.m_Height)
		panel.m_LayoutDirty = false
		laidOut = true
	end

	local children = GetChildren(panel)

	for i = 1, #children do
		laidOut = Layout(children[i]) or laidOut
	end

	return laidOut
end

-- The last pass over what has changed. While it is painted, a panel is marked in a way of its own: a change that
-- a Paint makes under it marks it again, for the next update, and one whose Paint raises an error stays marked,
-- to be painted again
local function Paint(panel)
	if panel.m_Removed or not panel.m_Visible or not panel.m_Changed then
		return
	end

	panel.m_Changed = "painting"

	if panel.m_PaintDirty then
		panel:Paint(panel.m_Width, panel.m_Height)
		panel.m_PaintDirty = false
	end

	local children = GetChildren(panel)

	for i = 1, #children do
		Paint(children[i])
	end

	if panel.m_Changed == "painting" then
		panel.m_Changed = false
	end

	-- Asked for by the last layout pass of the update: it is for the next one
	if panel.m_LayoutDirty then
		panel:InvalidateLayout()
	end
end

-- The size is 0 while the rendered area is hidden or minimized: the last known size is kept
local function UpdateViewportSize(self)
	local size = Inputs.GetViewportSize()

	self.m_ViewportVisible = size.x > 0 and size.y > 0

	if self.m_ViewportVisible then
		self.m_ViewportWidth, self.m_ViewportHeight = size.x, size.y
	end
end

local function UpdateRootSize(self)
	local width, height

	if self.m_ViewportWidth then
		width, height = CanvasSpace.GetSize(self.m_Canvas, self.m_ViewportWidth, self.m_ViewportHeight)
	else
		local reference = self.m_Canvas:GetReferenceResolution()
		width, height = reference.x, reference.y
	end

	self.m_Root:SetSize(width, height)
end

-- The viewport size, or the reference resolution until the rendered area has been visible
local function GetViewport(self)
	if self.m_ViewportWidth then
		return self.m_ViewportWidth, self.m_ViewportHeight
	end

	local reference = self.m_Canvas:GetReferenceResolution()
	return reference.x, reference.y
end

-- The camera given to SetCamera, else the one the engine draws the scene with
local function GetViewCamera(self)
	if self.m_Camera then
		return self.m_Camera
	end

	local camera = Scenes.GetCurrentScene():GetMainCamera()
	return camera and camera:GetOwner() or nil
end

local function CreateWorldView(self)
	local camera = GetViewCamera(self)

	if camera and self.m_ViewportWidth then
		return WorldSpace.CreateView(camera, self.m_ViewportWidth, self.m_ViewportHeight)
	end

	return nil
end

-- Places the panels anchored in the 3D world, parents first, before the mouse is hit-tested
local function UpdateWorld(self, panel, view, deltaTime)
	if panel.m_Removed or not panel.m_Visible or not panel.m_InWorld then
		return
	end

	if panel.UpdateWorld then
		if not view and not GetViewCamera(self) and not self.m_CameraWarningLogged then
			Debug.LogWarning("UI: panels placed in the world stay hidden while the scene has no active camera")
			self.m_CameraWarningLogged = true
		end

		panel:UpdateWorld(view, deltaTime)

		-- OnTargetLost may remove the panel
		if panel.m_Removed then
			return
		end
	end

	local children = GetChildren(panel)

	for i = 1, #children do
		UpdateWorld(self, children[i], view, deltaTime)
	end
end

-- Places what panels carry in the world (see DModelPanel), once the layout is final. A hidden subtree
-- is walked once, which puts its models away, then skipped until it changes (Panel:InvalidatePlacement).
local function PlaceInWorld(self, panel, deltaTime)
	if panel.m_Removed or not panel.m_InWorld then
		return
	end

	-- Marked before the walk, so a change made by a callback during it is walked again next update
	if not panel.m_Visible or panel.m_Culled or panel.m_WorldHidden then
		if panel.m_PlacedHidden then
			return
		end

		panel.m_PlacedHidden = true
	end

	if panel.PlaceInWorld then
		panel:PlaceInWorld(deltaTime)
	end

	local children = GetChildren(panel)

	for i = 1, #children do
		PlaceInWorld(self, children[i], deltaTime)
	end
end

-- The plane of a world space canvas this frame. The engine lays it on the actor's local XY plane,
-- centred on the actor, unscaled by the actor, facing the actor's +Z.
local function CreateCanvasFrame(self)
	local transform = self.m_CanvasActor:GetTransform()
	local position, rotation = transform:GetWorldPosition(), transform:GetWorldRotation()
	local right, up, normal = transform:GetWorldRight(), transform:GetWorldUp(), transform:GetWorldForward()
	local actorScale = transform:GetWorldScale()
	local width, height = self.m_Root:GetSize()

	return {
		x = position.x, y = position.y, z = position.z,
		rightX = right.x, rightY = right.y, rightZ = right.z,
		upX = up.x, upY = up.y, upZ = up.z,
		normalX = normal.x, normalY = normal.y, normalZ = normal.z,
		rotation = rotation,
		scale = self.m_Canvas:GetWorldScale(),
		actorScaleX = actorScale.x, actorScaleY = actorScale.y, actorScaleZ = actorScale.z,
		width = width,
		height = height
	}
end

-- Where the ray through a viewport position meets the plane of a world space canvas, in canvas space.
-- Also tells whether it meets the front of the canvas, in front of the camera.
local function RayToCanvas(self, view, x, y)
	local frame = self:GetCanvasFrame()
	local originX, originY, originZ, directionX, directionY, directionZ = WorldSpace.ViewportToRay(view, x, y)
	local distance = WorldSpace.IntersectPlane(
		originX, originY, originZ, directionX, directionY, directionZ,
		frame.x, frame.y, frame.z, frame.normalX, frame.normalY, frame.normalZ
	)

	if not distance then
		return nil
	end

	local offsetX = originX + directionX * distance - frame.x
	local offsetY = originY + directionY * distance - frame.y
	local offsetZ = originZ + directionZ * distance - frame.z
	local alongRight = offsetX * frame.rightX + offsetY * frame.rightY + offsetZ * frame.rightZ
	local alongUp = offsetX * frame.upX + offsetY * frame.upY + offsetZ * frame.upZ
	local facing = directionX * frame.normalX + directionY * frame.normalY + directionZ * frame.normalZ

	return
		alongRight / frame.scale + frame.width * 0.5,
		frame.height * 0.5 - alongUp / frame.scale,
		distance > 0 and facing < 0
end

-- Callbacks run last: they may remove the panel they are called on
local function SetHoveredPanel(self, panel)
	local previous = self.m_Hovered

	if previous == panel then
		return
	end

	self.m_Hovered = panel

	if previous and previous:IsValid() then
		previous:InvalidatePaint()
		previous:OnCursorExited()
	end

	if panel and panel:IsValid() then
		panel:InvalidatePaint()
		panel:OnCursorEntered()
	end
end

local function PressMouseButton(self, button)
	local target = self.m_Hovered

	if target and target.m_KeyboardInputEnabled then
		self:SetFocusedPanel(target)
	else
		self:SetFocusedPanel(nil)
	end

	if target and target:IsValid() then
		self.m_Pressed[button] = target
		target:InvalidatePaint()
		target:OnMousePressed(button)
	end
end

local function ReleaseMouseButton(self, button)
	local target = self.m_Pressed[button]
	self.m_Pressed[button] = nil

	if target and target:IsValid() then
		target:InvalidatePaint()
		target:OnMouseReleased(button)
	end
end

-- Returns the cursor in canvas space, and whether it is over the canvas, seen through the world view
local function LocateCursor(self)
	local mouse = Inputs.GetMousePos()
	local x, y, inside

	-- Parts of a canvas larger than the rendered area can't be hovered from outside of it
	local inViewport = mouse.x >= 0 and mouse.y >= 0 and mouse.x < self.m_ViewportWidth and mouse.y < self.m_ViewportHeight

	if CanvasSpace.IsWorldSpace(self.m_Canvas) then
		local view = self.m_WorldView
		local front

		if view then
			x, y, front = RayToCanvas(self, view, mouse.x, mouse.y)
		end

		-- A ray missing the plane keeps the cursor where it was, so a drag doesn't jump
		if not x then
			x, y, front = self.m_CursorX, self.m_CursorY, false
		end

		-- The root covers the canvas: the hit-test leaves out what falls beyond it
		inside = inViewport and front
	else
		x, y = CanvasSpace.ViewportToCanvas(self.m_Canvas, self.m_ViewportWidth, self.m_ViewportHeight, mouse.x, mouse.y)
		inside = inViewport
	end

	return x, y, inside
end

local function UpdateMouse(self)
	if not self.m_ViewportVisible then
		SetHoveredPanel(self, nil)
		return
	end

	if CanvasSpace.IsWorldSpace(self.m_Canvas) and not self.m_WorldView and not self.m_CameraWarningLogged then
		Debug.LogWarning("UI: a world space canvas can't be hovered while the scene has no active camera")
		self.m_CameraWarningLogged = true
	end

	local x, y, inside = LocateCursor(self)
	local moved = x ~= self.m_CursorX or y ~= self.m_CursorY
	local root = self.m_Root

	self.m_CursorX, self.m_CursorY = x, y
	SetHoveredPanel(self, inside and HitTest(root, root:ParentToLocal(x, y)) or nil)

	if moved then
		local notified = {}

		for i = 1, #self.m_MouseButtons do
			local captured = self.m_Pressed[self.m_MouseButtons[i]]

			if captured and not notified[captured] and captured:IsValid() then
				notified[captured] = true
				captured:OnCursorMoved(captured:ScreenToLocal(x, y))
			end
		end

		local hovered = self.m_Hovered

		if hovered and not notified[hovered] and hovered:IsValid() then
			hovered:OnCursorMoved(hovered:ScreenToLocal(x, y))
		end
	end

	for i = 1, #self.m_MouseButtons do
		local button = self.m_MouseButtons[i]
		local pressed, released = Inputs.GetMouseButtonDown(button, true), Inputs.GetMouseButtonUp(button, true)

		-- Pressed and released within the frame: still held means the release came first
		if pressed and released and Inputs.GetMouseButton(button, true) then
			ReleaseMouseButton(self, button)
			PressMouseButton(self, button)
		else
			if pressed then
				PressMouseButton(self, button)
			end

			if released then
				ReleaseMouseButton(self, button)
			end
		end
	end

	local scroll = Inputs.GetMouseScroll(true)

	if scroll.y ~= 0 then
		local panel = self.m_Hovered

		while panel and not panel:OnMouseWheeled(scroll.y) do
			panel = panel.m_Parent
		end
	end
end

-- Returns false when the callback moved or removed the focus
local function ReleaseKey(self, focused, key)
	focused:OnKeyCodeReleased(key)

	return self.m_Focused == focused
end

-- The keyboard is captured while a panel has the focus: every read sees through the capture
local function UpdateKeyboard(self)
	local focused = self.m_Focused

	if not focused then
		return
	end

	local keys = Keyboard.GetTrackedKeys()

	for i = 1, #keys do
		local key = keys[i]
		local down, up = Inputs.GetKeyDown(key, true), Inputs.GetKeyUp(key, true)

		-- Pressed and released within the frame: still held means the release came first
		if down and up and Inputs.GetKey(key, true) then
			if not ReleaseKey(self, focused, key) then
				return
			end

			up = false
		end

		-- A key held down repeats at the system's delay and rate
		local presses = (down and 1 or 0) + Inputs.GetKeyRepeatCount(key, true)

		-- A callback moving or removing the focus stops the dispatch for this frame
		for _ = 1, presses do
			focused:OnKeyCodePressed(key)

			if self.m_Focused ~= focused then
				return
			end
		end

		if up and not ReleaseKey(self, focused, key) then
			return
		end
	end

	-- The characters typed, as the keyboard's layout and the system's input method make them
	local text = Inputs.GetTypedText(true)

	if text ~= "" then
		for _, codePoint in utf8.codes(text) do
			focused:OnTextTyped(utf8.char(codePoint))

			if self.m_Focused ~= focused then
				return
			end
		end
	end
end

-- Before every Behaviour, so that gameplay never reads them: a click that lands on a panel, until it is
-- released, and the wheel over a panel. The panels are where the last update placed them, as drawn
local function ConsumeInput(self)
	local root = self.m_Root

	if not self.m_ConsumesInput or not root or not self.m_ViewportVisible or not self.m_CanvasActor:IsAlive() then
		return
	end

	local x, y, inside = LocateCursor(self)

	-- A disabled panel blocks the cursor (false): what lands on it is the UI's too
	if not inside or HitTest(root, root:ParentToLocal(x, y)) == nil then
		return
	end

	for button, input in pairs(kMouseButtonInputs) do
		if Inputs.GetMouseButtonDown(button, true) then
			Inputs.Consume(input)
		end
	end

	if Inputs.GetMouseScroll(true).y ~= 0 then
		Inputs.ConsumeMouseScroll()
	end
end

local function ResetCursorShape(self)
	if self.m_CursorShapeSet then
		Inputs.SetCursorShape(CursorShape.ARROW)
		self.m_CursorShapeSet = false
	end
end

-- The window applies a cursor shape for one frame only, so it is set again every frame. Once set,
-- ImGui keeps it until its own cursor changes, so the arrow is restored explicitly.
local function UpdateCursorShape(self)
	local hovered = self.m_Hovered
	local shape = hovered and hovered.m_Cursor

	if shape then
		Inputs.SetCursorShape(shape)
		self.m_CursorShapeSet = true
	else
		ResetCursorShape(self)
	end
end

-- Forgets the panels and the canvas, once they are removed or deleted
local function Release(self)
	ResetCursorShape(self)

	if self.m_UpdateCallback then
		Events.Remove(self.m_UpdateCallback)
		Events.Remove(self.m_ConsumeCallback)
		self.m_UpdateCallback = nil
		self.m_ConsumeCallback = nil
	end

	self.m_Root = nil
	self.m_Hovered = nil
	self.m_Focused = nil
	UpdateKeyboardCapture(self)
	self.m_Pressed = {}
	self.m_CanvasActor = nil
	self.m_Canvas = nil
	self.m_Camera = nil
	self.m_WorldView = nil
	self.m_CanvasFrame = nil
end

-- Processes inputs, then runs Think, PerformLayout and Paint on the panels that need it
local function UpdateFrame(self, deltaTime)
	local root = self.m_Root

	if not root then
		return
	end

	if not self.m_CanvasActor:IsAlive() then
		Debug.LogWarning("UI: the canvas actor was destroyed without calling controller:Destroy(), its panels are discarded")
		root:Discard()
		Release(self)
		return
	end

	UpdateViewportSize(self)
	UpdateRootSize(self)
	self.m_CanvasFrame = nil
	self.m_WorldView = CreateWorldView(self)
	UpdateWorld(self, root, self.m_WorldView, deltaTime)
	UpdateMouse(self)
	UpdateKeyboard(self)
	Think(root, deltaTime)

	for _ = 1, kMaxLayoutPasses do
		if not Layout(root) then
			break
		end
	end

	PlaceInWorld(self, root, deltaTime)
	Paint(root)
	UpdateCursorShape(self)
end

--- Creates a controller on the given actor Canvas, or on a new canvas actor owned by the controller
---@param canvasActor Actor|nil
---@return UIController
function Controller.New(canvasActor)
	local self = setmetatable({}, Controller)

	if canvasActor then
		assert(canvasActor:GetCanvas(), "UI: the actor given to CreateController must hold a Canvas")
		self.m_OwnsCanvas = false
	else
		canvasActor = Scenes.GetCurrentScene():CreateActor("UI Canvas", "")
		canvasActor:AddCanvas()
		self.m_OwnsCanvas = true
	end

	self.m_CanvasActor = canvasActor
	self.m_Canvas = canvasActor:GetCanvas()
	self.m_MouseButtons = { MouseButton.BUTTON_LEFT, MouseButton.BUTTON_RIGHT, MouseButton.BUTTON_MIDDLE }
	self.m_CursorX, self.m_CursorY = 0, 0
	self.m_Pressed = {}
	self.m_ConsumesInput = true
	self.m_GeometryVersion = 0 -- Stamps the changes of a panel's geometry (see DModelPanel:IsPlacementStale)
	self.m_Root = Registry.Create(self, "Panel", nil)
	self.m_Root:SetMouseInputEnabled(false)
	UpdateViewportSize(self)
	UpdateRootSize(self)

	-- What the UI takes is consumed before gameplay reads it; the panels are updated after every
	-- OnLateUpdate, once the camera has moved
	self.m_ConsumeCallback = Events.AddUpdate(function()
		self.m_UpdatedByHand = false
		ConsumeInput(self)
	end)
	self.m_UpdateCallback = Events.AddLateUpdate(function(deltaTime)
		-- The first frame it updates itself, a Behaviour may already have updated it by hand: once is enough
		local updatedByHand = not self.m_UpdatesItself and self.m_UpdatedByHand
		self.m_UpdatesItself = true

		if not updatedByHand then
			UpdateFrame(self, deltaTime)
		end
	end)

	return self
end

--- Returns the size, in pixels, of the area the canvas is rendered into (the Game View in the
--- editor, the window in a built game), or nil while it has never been visible
---@return number|nil, number|nil
function Controller:GetViewportSize()
	return self.m_ViewportWidth, self.m_ViewportHeight
end

--- Processes inputs, then runs Think, PerformLayout and Paint on the panels that need it. The
--- controller does it itself every frame, after every Behaviour's OnLateUpdate: a call from a
--- Behaviour only counts until then, in the frame the controller is created, so code written for
--- older versions keeps working.
---@param deltaTime number
function Controller:Update(deltaTime)
	if not self.m_UpdatesItself then
		self.m_UpdatedByHand = true
		UpdateFrame(self, deltaTime)
	end
end

--- Defines the camera used to place panels in the 3D world and to hover a world space canvas. Without
--- one (nil), the controller follows the camera the engine draws the scene with (Scene:GetMainCamera).
---@param cameraActor Actor|nil
function Controller:SetCamera(cameraActor)
	assert(cameraActor == nil or cameraActor:GetCamera(), "UI: the actor given to SetCamera must hold a Camera")

	self.m_Camera = cameraActor
	self.m_WorldView = nil
end

--- Returns the camera the controller places the world panels with: the one given to SetCamera, else the
--- scene's main camera
---@return Actor|nil
function Controller:GetCamera()
	return GetViewCamera(self)
end

--- Returns the camera state used to place the world panels this frame, or nil without a camera
---@package
---@return UIWorldView|nil
function Controller:GetWorldView()
	if not self.m_WorldView then
		self.m_WorldView = CreateWorldView(self)
	end

	return self.m_WorldView
end

--- Returns true when the canvas is drawn in the world rather than over the screen
---@return boolean
function Controller:IsWorldSpace()
	return CanvasSpace.IsWorldSpace(self.m_Canvas)
end

--- Returns the plane of a world space canvas, or nil on a screen space canvas: its centre (x, y, z),
--- its right, up and normal axes (rightX..., upX..., normalX..., the normal facing the viewer), its
--- world rotation, the world size of one canvas unit (scale), the world scale of the canvas actor
--- (actorScaleX...), and its size in canvas units. Read once per update: a canvas actor moved since is
--- seen from the next update on.
---@return table|nil
function Controller:GetCanvasFrame()
	if not self:IsWorldSpace() then
		return nil
	end

	if not self.m_CanvasFrame then
		self.m_CanvasFrame = CreateCanvasFrame(self)
	end

	return self.m_CanvasFrame
end

--- Returns where the camera stands relative to a world space canvas, in world units: to the right of
--- its centre, above it, and in front of it along its normal. Nil on a screen space canvas or without a
--- camera. Read once per update, like the canvas frame.
---@return number|nil, number|nil, number|nil
function Controller:GetCameraOnCanvas()
	local frame = self:GetCanvasFrame()

	local camera = GetViewCamera(self)

	if not frame or not camera or not camera:IsAlive() then
		return nil
	end

	if not frame.cameraX then
		local position = camera:GetTransform():GetWorldPosition()
		local dx, dy, dz = position.x - frame.x, position.y - frame.y, position.z - frame.z

		frame.cameraX = dx * frame.rightX + dy * frame.rightY + dz * frame.rightZ
		frame.cameraY = dx * frame.upX + dy * frame.upY + dz * frame.upZ
		frame.cameraZ = dx * frame.normalX + dy * frame.normalY + dz * frame.normalZ
	end

	return frame.cameraX, frame.cameraY, frame.cameraZ
end

--- Converts a canvas position into a world position on a world space canvas, or returns nil on a
--- screen space canvas
---@param x number
---@param y number
---@return Vector3|nil
function Controller:CanvasToWorld(x, y)
	local frame = self:GetCanvasFrame()

	if not frame then
		return nil
	end

	local alongRight = (x - frame.width * 0.5) * frame.scale
	local alongUp = (frame.height * 0.5 - y) * frame.scale

	return Vector3.new(
		frame.x + frame.rightX * alongRight + frame.upX * alongUp,
		frame.y + frame.rightY * alongRight + frame.upY * alongUp,
		frame.z + frame.rightZ * alongRight + frame.upZ * alongUp
	)
end

--- Converts a position in pixels of the rendered area into canvas space. On a world space canvas,
--- casts a ray from the camera and returns nil when it misses the plane or no camera is set.
---@param x number
---@param y number
---@return number|nil, number|nil
function Controller:ViewportToCanvas(x, y)
	if self:IsWorldSpace() then
		local view = self:GetWorldView()

		if not view then
			return nil
		end

		local canvasX, canvasY = RayToCanvas(self, view, x, y)
		return canvasX, canvasY
	end

	local width, height = GetViewport(self)
	return CanvasSpace.ViewportToCanvas(self.m_Canvas, width, height, x, y)
end

--- Returns the number of pixels of the rendered area covered by one canvas unit
---@return number
function Controller:GetCanvasScale()
	local width, height = GetViewport(self)
	return CanvasSpace.GetScale(self.m_Canvas, width, height)
end

--- Projects a world position onto the canvas. Returns the canvas position and the depth in front of
--- the camera, or nil when the position is behind the near plane or no camera is set.
---@param position Vector3
---@return number|nil, number|nil, number|nil
function Controller:WorldToCanvas(position)
	local view = self:GetWorldView()

	if not view then
		return nil
	end

	local viewportX, viewportY, depth = WorldSpace.Project(view, position.x, position.y, position.z)

	if not viewportX then
		return nil
	end

	local x, y = self:ViewportToCanvas(viewportX, viewportY)
	return x, y, depth
end

--- Returns the number of canvas units covered by one world unit at the given depth, or nil without a
--- camera
---@param depth number
---@return number|nil
function Controller:GetCanvasUnitsPerWorldUnit(depth)
	local view = self:GetWorldView()

	if not view then
		return nil
	end

	return WorldSpace.PixelsPerWorldUnit(view, depth) / self:GetCanvasScale()
end

--- Creates a panel of the given class, under the root panel when no parent is given
---@param className string
---@param parent Panel|nil
---@return Panel
function Controller:Create(className, parent)
	assert(self.m_Root, "UI: the controller has been destroyed")
	return Registry.Create(self, className, parent)
end

--- Returns the panel covering the whole canvas, parent of the panels created without a parent
---@return Panel|nil
function Controller:GetRoot()
	return self.m_Root
end

---@return Actor|nil
function Controller:GetCanvasActor()
	return self.m_CanvasActor
end

---@return Panel|nil
function Controller:GetHoveredPanel()
	return self.m_Hovered
end

---@return Panel|nil
function Controller:GetFocusedPanel()
	return self.m_Focused
end

--- Returns the cursor position in canvas space
---@return number, number
function Controller:GetCursorPos()
	return self.m_CursorX, self.m_CursorY
end

--- Gives the keyboard focus to the panel, or removes it when nil
---@param panel Panel|nil
function Controller:SetFocusedPanel(panel)
	if panel and not (panel.m_KeyboardInputEnabled and IsInteractive(panel)) then
		return
	end

	local previous = self.m_Focused

	if previous == panel then
		return
	end

	self.m_Focused = panel
	UpdateKeyboardCapture(self)

	if previous and previous:IsValid() then
		previous:InvalidatePaint()
		previous:OnFocusChanged(false)
	end

	if panel and panel:IsValid() then
		panel:InvalidatePaint()
		panel:OnFocusChanged(true)
	end
end

--- Defines whether the controller keeps from gameplay the input it takes, true by default: a click
--- that lands on a panel (until it is released), the wheel over a panel, and the whole keyboard
--- while a panel has the keyboard focus (see Inputs.Consume and Inputs.SetKeyboardCaptured)
---@param consumes boolean
function Controller:SetConsumesInput(consumes)
	self.m_ConsumesInput = consumes and true or false
	UpdateKeyboardCapture(self)
end

---@return boolean
function Controller:GetConsumesInput()
	return self.m_ConsumesInput
end

--- Clears the hover, focus and mouse capture held by the panel or one of its children
---@package
---@param panel Panel
function Controller:ReleasePanel(panel)
	if self.m_Hovered and IsInSubtree(self.m_Hovered, panel) then
		SetHoveredPanel(self, nil)
	end

	for button, pressed in pairs(self.m_Pressed) do
		if IsInSubtree(pressed, panel) then
			self.m_Pressed[button] = nil
		end
	end

	if self.m_Focused and IsInSubtree(self.m_Focused, panel) then
		self:SetFocusedPanel(nil)
	end
end

--- Removes every panel, and the canvas actor when the controller created it. Safe to call from
--- OnDestroy, including while the scene unloads.
function Controller:Destroy()
	local root, canvasActor = self.m_Root, self.m_CanvasActor

	if not root then
		return
	end

	-- Cleared first, so a Destroy call made from OnRemove returns immediately
	self.m_Root = nil

	-- While a scene unloads, its actors are already being deleted
	if canvasActor:IsAlive() then
		root:Remove()

		if self.m_OwnsCanvas then
			canvasActor:Destroy()
		end
	else
		root:Discard()
	end

	Release(self)
end

return Controller
