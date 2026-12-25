-- A Behaviour's references to actors of its scene, read from the scene file: to an actor written before it, to one
-- written after it, to its own actor, and to a GUID no actor has, which stays nil
local Check = require("Scripts/Checks/Check")

local SceneRefsCheck =
{
	oEarlier = Actor(),
	oLater = Actor(),
	oSelf = Actor(),
	oMissing = Actor()
}

function SceneRefsCheck:OnStart()
	local oCheck = Check.New("SceneRefs")

	if oCheck:Expect(self.oEarlier ~= nil, "an actor written before resolved") then
		oCheck:Equal(self.oEarlier:GetName(), "Earlier", "the actor written before")
	end

	if oCheck:Expect(self.oLater ~= nil, "an actor written after resolved") then
		oCheck:Equal(self.oLater:GetName(), "Later", "the actor written after")
		oCheck:Equal(self.oLater:GetParent() and self.oLater:GetParent():GetName(), "Earlier", "its parent kept")
	end

	if oCheck:Expect(self.oSelf ~= nil, "its own actor resolved") then
		oCheck:Equal(self.oSelf:GetGUID(), self.owner:GetGUID(), "its own actor")
	end

	oCheck:Expect(self.oMissing == nil, "a GUID no actor has is nil")
	oCheck:Finish()
end

return SceneRefsCheck
