local Array = Resources.GetScript(":Libraries/UI/Core/Array.lua")
local Registry = Resources.GetScript(":Libraries/UI/Core/Registry.lua")
local Skin = Resources.GetScript(":Libraries/UI/Core/Skin.lua")

Resources.GetScript(":Libraries/UI/Panels/DLabel.lua")

--- Editable single line text field. It takes the characters the keyboard types, any the font has.
--- The caret is a thin panel of the text's colour, placed where the engine lays the text out
--- (Text:GetCaretPosition); a click puts it between the characters nearest the cursor.
---@class DTextEntry : DLabel
local DTextEntry = {}

local kCaretWidth = 2

-- The value is stored as a list of characters, one UTF-8 character each
local function Split(text)
	local characters = {}

	-- A text that is not valid UTF-8 can't be split: it is kept as one entry, edited as a whole
	if not utf8.len(text) then
		return text == "" and {} or { text }
	end

	for _, codePoint in utf8.codes(text) do
		characters[#characters + 1] = utf8.char(codePoint)
	end

	return characters
end

local function RebuildValue(self)
	local text = ""

	for i = 1, #self.m_Characters do
		text = text .. self.m_Characters[i]
	end

	self.m_Text = text
end

local function OnValueEdited(self)
	RebuildValue(self)
	self:RefreshText()
	self:InvalidatePaint()
	self:OnChange()
end

-- The caret panel, shown while the entry has the focus, between the characters where the text lays them out
local function PlaceCaret(self)
	local caret = self.m_CaretPanel

	if not caret then
		return
	end

	local position, lineHeight = self.m_TextComponent:GetCaretPosition(self.m_Caret)
	local shown = self:HasFocus() and not self:IsShowingPlaceholder() and position ~= nil

	caret:SetVisible(shown)

	if shown then
		caret:SetBackgroundColor(self:GetTextColor())
		caret:SetPos(position.x - kCaretWidth * 0.5, position.y)
		caret:SetSize(kCaretWidth, lineHeight)
	end
end

local function MoveCaret(self, position)
	position = math.max(0, math.min(position, #self.m_Characters))

	if self.m_Caret ~= position then
		self.m_Caret = position
		PlaceCaret(self)
	end
end

function DTextEntry:Init()
	self:SetPaintBackground(true)
	self:SetMouseInputEnabled(true)
	self:SetKeyboardInputEnabled(true)
	self:SetCursor(CursorShape.IBEAM)

	self.m_Characters = {}
	self.m_Caret = 0
	self.m_PlaceholderText = ""

	self.m_CaretPanel = self:Add("DPanel")
	self.m_CaretPanel:SetMouseInputEnabled(false)
	self.m_CaretPanel:SetVisible(false)

	self:RefreshText()
end

--- Shows the value, then puts the caret back between its characters
function DTextEntry:RefreshText()
	DTextEntry.BaseClass.RefreshText(self)
	PlaceCaret(self)
end

--- Replaces the value without calling OnChange
---@param text string
function DTextEntry:SetText(text)
	text = tostring(text)

	if self.m_Text == text then
		return
	end

	self.m_Characters = Split(text)
	self.m_Caret = #self.m_Characters
	self.m_Text = text
	self:RefreshText()
	self:InvalidatePaint()
end

--- Text displayed while the value is empty and the entry doesn't have the focus
---@param text string
function DTextEntry:SetPlaceholderText(text)
	self.m_PlaceholderText = tostring(text)
	self:RefreshText()
	self:InvalidatePaint()
end

---@return string
function DTextEntry:GetPlaceholderText()
	return self.m_PlaceholderText
end

---@return boolean
function DTextEntry:IsShowingPlaceholder()
	return self.m_Text == "" and not self:HasFocus()
end

---@return string
function DTextEntry:GetDisplayedText()
	if self:IsShowingPlaceholder() then
		return self.m_PlaceholderText
	end

	return self.m_Text
end

--- Returns where the caret stands: the number of characters before it
---@return integer
function DTextEntry:GetCaretPos()
	return self.m_Caret
end

--- Moves the caret after the given number of characters
---@param position integer
function DTextEntry:SetCaretPos(position)
	MoveCaret(self, position)
end

---@return Vector4
function DTextEntry:GetSkinTextColor()
	if self.m_Enabled and self:IsShowingPlaceholder() then
		return Skin.TextPlaceholder
	end

	return DTextEntry.BaseClass.GetSkinTextColor(self)
end

---@return Vector4
function DTextEntry:GetSkinBackgroundColor()
	return self:HasFocus() and Skin.TextEntryBackgroundFocused or Skin.TextEntryBackground
end

---@param gained boolean
function DTextEntry:OnFocusChanged(gained)
	self:RefreshText()
end

--- Puts the caret between the two characters nearest the cursor
---@param button MouseButton
function DTextEntry:OnMousePressed(button)
	local x = self:LocalCursorPos()
	local nearest, distance = #self.m_Characters, math.huge

	for position = 0, #self.m_Characters do
		local caret = self.m_TextComponent:GetCaretPosition(position)

		if caret and math.abs(caret.x - x) < distance then
			nearest, distance = position, math.abs(caret.x - x)
		end
	end

	MoveCaret(self, nearest)
end

---@param width number
---@param height number
function DTextEntry:Paint(width, height)
	DTextEntry.BaseClass.Paint(self, width, height)
	PlaceCaret(self)
end

---@param key Key
function DTextEntry:OnKeyCodePressed(key)
	if key == Key.BACKSPACE then
		if self.m_Caret > 0 then
			Array.RemoveAt(self.m_Characters, self.m_Caret)
			self.m_Caret = self.m_Caret - 1
			OnValueEdited(self)
		end
	elseif key == Key.DELETE then
		if self.m_Caret < #self.m_Characters then
			Array.RemoveAt(self.m_Characters, self.m_Caret + 1)
			OnValueEdited(self)
		end
	elseif key == Key.LEFT then
		MoveCaret(self, self.m_Caret - 1)
	elseif key == Key.RIGHT then
		MoveCaret(self, self.m_Caret + 1)
	elseif key == Key.HOME then
		MoveCaret(self, 0)
	elseif key == Key.END then
		MoveCaret(self, #self.m_Characters)
	elseif key == Key.ENTER or key == Key.KP_ENTER then
		self:OnEnter(self.m_Text)
	end
end

---@param character string
function DTextEntry:OnTextTyped(character)
	if not self:AllowInput(character) then
		self.m_Caret = self.m_Caret + 1
		Array.InsertAt(self.m_Characters, self.m_Caret, character)
		OnValueEdited(self)
	end
end

--- Returns true to prevent the character from being typed
---@param character string
---@return boolean|nil
function DTextEntry:AllowInput(character) end

--- Called after the value has been edited by the user
function DTextEntry:OnChange() end

--- Called when Enter is pressed while the entry has the focus
---@param value string
function DTextEntry:OnEnter(value) end

return Registry.Register("DTextEntry", DTextEntry, "DLabel")
