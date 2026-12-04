-- Moving sounds, effects and a sound's length, from Lua, on the sounds of Assets/Sounds (Tools/make_sounds.py): a
-- source's velocity measured as its actor moves, a jump taken for no movement, its Doppler factor and delay, sounds
-- played once with them, the buses' effects, and what a sound tells of itself. On the device or the null driver alike.
local Check = require("Scripts/Checks/Check")

local AudioMotionCheck = {}
local oCheck = Check.New("AudioMotion")
local t = {}
local nFrame = 0
local nStep = 1
local nStepTime = 0

-- The speaker moves at this velocity while a step says so, at the game's unscaled pace, as the audio engine counts it
local kSpeed = 5
local vMoving = nil

local function Fails(fCall)
	local bOk, sError = pcall(fCall)
	return not bOk, tostring(sError)
end

local function Mentions(sText, sPart)
	return type(sText) == "string" and sText:find(sPart, 1, true) ~= nil
end

local function Near(nValue, nExpected, nTolerance)
	return type(nValue) == "number" and math.abs(nValue - nExpected) <= (nTolerance or 0.001)
end

local function Length(vVector)
	return math.sqrt(vVector.x * vVector.x + vVector.y * vVector.y + vVector.z * vVector.z)
end

local tSteps = {
	function()
		local nMajor, nMinor = Application.GetApiVersion()
		oCheck:Expect(nMajor == 1 and nMinor >= 31, "the Lua API is 1.31 or a later 1.x: " .. nMajor .. "." .. nMinor)

		-- What a sound tells of itself
		local oTone = t.oTone
		oCheck:Expect(Near(oTone:GetLength(), 0.5, 0.01), "the tone's length: " .. tostring(oTone:GetLength()))
		oCheck:Expect(not oTone:IsStreamed(), "half a second is read whole, not streamed")
		oCheck:Equal(oTone:GetPath(), "Sounds/Tone.wav", "its path")

		-- The source's Doppler factor and delay, from their defaults
		local oSource = t.oSpeaker
		oCheck:Expect(Near(oSource:GetDopplerFactor(), 1), "the Doppler effect as in the air at first")
		oCheck:Expect(not oSource:HasDistanceDelay(), "no delay at first")
		oSource:SetDopplerFactor(0.5)
		oSource:SetDistanceDelay(true)
		oCheck:Expect(Near(oSource:GetDopplerFactor(), 0.5) and oSource:HasDistanceDelay(), "both set")
		oSource:SetDopplerFactor(-2)
		oCheck:Expect(Near(oSource:GetDopplerFactor(), 0), "a factor below 0 is 0")
		oSource:SetDopplerFactor(1)
		oSource:SetDistanceDelay(false)
		oCheck:Expect(Length(oSource:GetVelocity()) < 0.01, "still before it moves")

		-- Sounds played once with them
		local bPlayed = Audio.PlayOneShot(oTone, { position = Vector3.new(0, 0, 10), dopplerFactor = 0, distanceDelay = true })
		oCheck:Expect(bPlayed, "a sound played once with a Doppler factor and a delay")
		local bFailed, sError = Fails(function() Audio.PlayOneShot(oTone, { distanceDelay = "yes" }) end)
		oCheck:Expect(bFailed and Mentions(sError, "'distanceDelay' must be a boolean"), "a delay that is not a boolean: " .. sError)

		-- Effects on the buses
		Audio.SetEffect("Ambience", AudioEffect.REVERB, { roomSize = 0.9, wet = 0.4 })
		Audio.SetEffect("Master", AudioEffect.LOW_PASS, { frequency = 2000 })
		local tReverb = Audio.GetEffect("Ambience", AudioEffect.REVERB)
		oCheck:Expect(tReverb ~= nil and Near(tReverb.roomSize, 0.9) and Near(tReverb.wet, 0.4) and Near(tReverb.damping, 0.5), "a reverb on a bus, its defaults kept for the rest")
		oCheck:Expect(Near(Audio.GetEffect("Master", AudioEffect.LOW_PASS).frequency, 2000), "a low pass on the Master")
		oCheck:Expect(Audio.GetEffect("Music", AudioEffect.REVERB) == nil, "another bus has none")
		Audio.SetEffect("Master", AudioEffect.LOW_PASS, { frequency = 99999 })
		oCheck:Expect(Near(Audio.GetEffect("Master", AudioEffect.LOW_PASS).frequency, 20000), "a frequency kept within its bounds")
		bFailed, sError = Fails(function() Audio.SetEffect("Nope", AudioEffect.ECHO) end)
		oCheck:Expect(bFailed and Mentions(sError, "no bus 'Nope'"), "a bus the project lacks: " .. sError)
		bFailed, sError = Fails(function() Audio.SetEffect("Music", AudioEffect.LOW_PASS, { roomSize = 1 }) end)
		oCheck:Expect(bFailed and Mentions(sError, "no option 'roomSize'"), "an option its type does not read: " .. sError)
		Audio.RemoveEffect("Ambience", AudioEffect.REVERB)
		Audio.RemoveEffect("Master", AudioEffect.LOW_PASS)
		oCheck:Expect(Audio.GetEffect("Ambience", AudioEffect.REVERB) == nil and Audio.GetEffect("Master", AudioEffect.LOW_PASS) == nil, "both taken off")

		-- Off it goes, sideways
		t.oSpeaker:Play()
		vMoving = Vector3.new(kSpeed, 0, 0)
		return true
	end,

	-- After a second, its velocity is its actor's
	function()
		if nStepTime < 1 then
			return false
		end
		local vVelocity = t.oSpeaker:GetVelocity()
		oCheck:Expect(Near(vVelocity.x, kSpeed, kSpeed * 0.2) and Near(vVelocity.y, 0, 0.1) and Near(vVelocity.z, 0, 0.1),
			"the speaker's velocity measured as it moves: " .. vVelocity.x .. ", " .. vVelocity.y .. ", " .. vVelocity.z)
		vMoving = nil
		return true
	end,

	-- Stopped, it comes to rest
	function()
		if nStepTime < 1 then
			return false
		end
		oCheck:Expect(Length(t.oSpeaker:GetVelocity()) < 0.2, "at rest once it stopped: " .. Length(t.oSpeaker:GetVelocity()))

		-- Sent a kilometre away at once
		local oTransform = t.oSpeakerActor:GetTransform()
		oTransform:SetLocalPosition(oTransform:GetLocalPosition() + Vector3.new(0, 0, 1000))
		return true
	end,

	-- A jump, not a movement
	function()
		oCheck:Expect(Length(t.oSpeaker:GetVelocity()) < 0.2, "a jump is no movement: " .. Length(t.oSpeaker:GetVelocity()))
		t.oSpeaker:Stop()
		return true
	end,
}

function AudioMotionCheck:OnAwake()
	local oScene = Scenes.GetCurrentScene()
	local oCamera = oScene:CreateActor("Camera", "")
	oCamera:AddCamera()
	oCamera:AddAudioListener()

	t.oTone = Resources.GetSound("Sounds/Tone.wav")

	t.oSpeakerActor = oScene:CreateActor("Speaker", "")
	t.oSpeakerActor:GetTransform():SetLocalPosition(Vector3.new(0, 0, 2))
	t.oSpeaker = t.oSpeakerActor:AddAudioSource()
	t.oSpeaker:SetSound(Resources.GetSound("Sounds/Loop.wav"))
	t.oSpeaker:SetLooped(true)
	t.oSpeaker:SetSpatial(true)
end

function AudioMotionCheck:OnUpdate()
	nFrame = nFrame + 1
	if nFrame < 3 or nStep > #tSteps then
		return
	end

	local nDelta = Time.GetUnscaledDeltaTime()
	nStepTime = nStepTime + nDelta

	if vMoving then
		local oTransform = t.oSpeakerActor:GetTransform()
		oTransform:SetLocalPosition(oTransform:GetLocalPosition() + vMoving * nDelta)
	end

	if tSteps[nStep]() then
		nStep = nStep + 1
		nStepTime = 0
	end

	if nStep > #tSteps then
		oCheck:Finish()
	end
end

return AudioMotionCheck
