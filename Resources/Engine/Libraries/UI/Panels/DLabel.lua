local Fonts = Resources.GetScript(":Libraries/UI/Core/Fonts.lua")
local Registry = Resources.GetScript(":Libraries/UI/Core/Registry.lua")
local Skin = Resources.GetScript(":Libraries/UI/Core/Skin.lua")

local DPanel = Resources.GetScript(":Libraries/UI/Panels/DPanel.lua")

--- Panel displaying a text, drawn by a Text component on the panel actor. No background by default.
---@class DLabel : DPanel
local DLabel = {}

-- SetContentAlignment follows the numeric keypad layout: 7 is top-left, 5 is centered, 3 is bottom-right
local kHorizontalAlignments = { "LEFT", "CENTER", "RIGHT", "LEFT", "CENTER", "RIGHT", "LEFT", "CENTER", "RIGHT" }
local kVerticalAlignments = { "BOTTOM", "BOTTOM", "BOTTOM", "CENTER", "CENTER", "CENTER", "TOP", "TOP", "TOP" }

function DLabel:Init()
	self:SetPaintBackground(false)
	self:SetMouseInputEnabled(false)

	self.m_Text = ""
	self.m_Font = "Default"
	self.m_TextColor = nil
	self.m_ContentAlignment = 4
	self.m_TextComponent = self.m_Actor:AddText()

	self:SetFont(self.m_Font)
	self:SetContentAlignment(self.m_ContentAlignment)

	-- Not RefreshText: derived classes override GetDisplayedText and aren't initialized yet
	self.m_TextComponent:SetText(self.m_Text)
end

--- Shows a text as it is. A text key the label had is cleared
---@param text string
function DLabel:SetText(text)
	text = tostring(text)
	self.m_TextKey = nil

	if self.m_Text == text then
		return
	end

	self.m_Text = text
	self:RefreshText()
end

---@return string
function DLabel:GetText()
	return self.m_Text
end

--- Shows the text a key gives in the current language (Localization.Get), with its parameters, and again each time
--- the language changes. SetText clears the key
---@param key string
---@param params? table<string, string|number|boolean>
function DLabel:SetTextKey(key, params)
	assert(type(key) == "string", "UI: a text key must be a string")

	self.m_TextKey = key
	self.m_TextParams = params
	self.m_TextRevision = nil
	self:RefreshTextKey()
end

---@return string|nil
function DLabel:GetTextKey()
	return self.m_TextKey
end

--- Gets the key's text again when the language changed. Think calls it at every frame
function DLabel:RefreshTextKey()
	if not self.m_TextKey then
		return
	end

	local revision = Localization.GetRevision()
	if revision == self.m_TextRevision then
		return
	end

	self.m_TextRevision = revision
	local text = Localization.Get(self.m_TextKey, self.m_TextParams)

	if self.m_Text ~= text then
		self.m_Text = text
		self:RefreshText()
	end
end

--- Overrides must call DLabel.Think(self, deltaTime), which follows the language of a text key
---@param deltaTime number
function DLabel:Think(deltaTime)
	self:RefreshTextKey()
end

--- Returns the text shown by the Text component. Derived panels override it to decorate the text.
---@return string
function DLabel:GetDisplayedText()
	return self.m_Text
end

--- Pushes the displayed text to the Text component
function DLabel:RefreshText()
	self.m_TextComponent:SetText(self:GetDisplayedText())
end

--- Uses a font created with UI.CreateFont
---@param name string
function DLabel:SetFont(name)
	assert(Fonts.Exists(name), "UI: unknown font '" .. tostring(name) .. "'")

	local font = Fonts.Get(name)

	self.m_Font = name
	self.m_TextComponent:SetFontPath(font.path)
	self.m_TextComponent:SetFontSize(font.size)
end

---@return string
function DLabel:GetFont()
	return self.m_Font
end

--- Overrides the skin text color, or restores it when nil
---@param color Vector4|nil
function DLabel:SetTextColor(color)
	self.m_TextColor = color
	self:InvalidatePaint()
end

---@return Vector4
function DLabel:GetTextColor()
	return self.m_TextColor or self:GetSkinTextColor()
end

--- Returns the skin text color matching the current state
---@return Vector4
function DLabel:GetSkinTextColor()
	return self.m_Enabled and Skin.Text or Skin.TextDisabled
end

--- Aligns the text inside the panel, following the numeric keypad layout (1 to 9)
---@param alignment integer
function DLabel:SetContentAlignment(alignment)
	assert(kHorizontalAlignments[alignment], "UI: the content alignment must be an integer from 1 to 9")

	self.m_ContentAlignment = alignment
	self.m_TextComponent:SetHorizontalAlignment(TextHorizontalAlignment[kHorizontalAlignments[alignment]])
	self.m_TextComponent:SetVerticalAlignment(TextVerticalAlignment[kVerticalAlignments[alignment]])
end

--- Returns the size the label's text takes, in canvas units: its lines as the engine lays them out, wrapped
--- at the label's width when it has one
---@return number, number
function DLabel:GetTextSize()
	local size = self.m_TextComponent:GetContentSize()
	return size.x, size.y
end

--- Sizes the label to its text, unwrapped
function DLabel:SizeToContents()
	local _, height = self:GetSize()
	self:SetSize(0, height)
	self:SetSize(self:GetTextSize())
end

---@return integer
function DLabel:GetContentAlignment()
	return self.m_ContentAlignment
end

--- Lights the text, and the background when there is one, as the scene is under a world space canvas (see DPanel:SetLit)
---@param lit boolean
function DLabel:SetLit(lit)
	DPanel.SetLit(self, lit)
	self.m_TextComponent:SetLit(self:IsLit())
end

---@param width number
---@param height number
function DLabel:Paint(width, height)
	DPanel.Paint(self, width, height)
	self.m_TextComponent:SetColor(self:GetTextColor())
end

return Registry.Register("DLabel", DLabel, "DPanel")
