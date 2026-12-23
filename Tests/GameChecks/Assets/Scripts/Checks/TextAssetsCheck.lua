-- Resources.GetText: a JSON file of the project decoded, a text given byte for byte, a file of the engine's resources,
-- and each refusal, nil and why, with the path as the script gave it and no error logged
local Check = require("Scripts/Checks/Check")

local TextAssetsCheck = {}

local function Refused(oCheck, sPath, sWhy)
	local sText, sError = Resources.GetText(sPath)
	oCheck:Equal(sText, nil, sPath .. " gives no text")
	oCheck:Equal(sError, "'" .. sPath .. "' " .. sWhy, sPath .. " says why")
end

function TextAssetsCheck:OnStart()
	local oCheck = Check.New("TextAssets")

	local sJson, sError = Resources.GetText("Data/Weapons.json")
	oCheck:Equal(sError, nil, "a file that is there gives no error")
	local tData = Json.Decode(sJson)
	oCheck:Equal(tData.weapons[1].name, "Rifle", "a JSON file is decoded")
	oCheck:Equal(math.type(tData.weapons[2].rounds), "integer", "its whole numbers stay integers")

	oCheck:Equal(Resources.GetText("Data/Note.txt"), "Café\nline two, no end of line", "a text is given byte for byte")
	oCheck:Expect(Resources.GetText(":Libraries/Std/Init.lua"):find("return", 1, true), "a file of the engine's resources")

	Refused(oCheck, "Data/Missing.json", "not found")
	Refused(oCheck, "Data", "not found")
	Refused(oCheck, "../GameChecks.loproject", "is outside of the assets folders")
	Refused(oCheck, "Data/../../GameChecks.loproject", "is outside of the assets folders")
	Refused(oCheck, ":../../CHANGELOG.md", "is outside of the assets folders")

	oCheck:Finish()
end

return TextAssetsCheck
