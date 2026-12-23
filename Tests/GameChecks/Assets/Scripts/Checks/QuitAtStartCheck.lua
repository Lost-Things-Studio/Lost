-- Application.Quit asked for as the first scene starts: the game ends before its first frame, which would log an error
local Check = require("Scripts/Checks/Check")

local QuitAtStartCheck = {}

function QuitAtStartCheck:OnStart()
	local oCheck = Check.New("QuitAtStart")
	oCheck:Expect(true, "the scene starts")
	oCheck:Finish()
end

function QuitAtStartCheck:OnUpdate()
	Debug.LogError("The game went on after its first scene asked it to quit")
end

return QuitAtStartCheck
