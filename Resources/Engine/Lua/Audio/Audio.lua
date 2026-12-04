---@meta

--- The audio engine (see the engine's Docs/Audio.md)
---@class Audio
Audio = {}

--- Returns what the sounds are played on: "device" (the system's audio device), "null" (no device: the sounds are
--- mixed and discarded, so that they play, end and loop as with one), or "none" when the audio could not start
---@return string
function Audio.GetDriver() end

--- Returns the number of sounds playing or paused
---@return integer
function Audio.GetVoiceCount() end

--- Returns the names of the project's buses (its audio_buses), the Master left out
---@return string[]
function Audio.GetBuses() end

--- Sets the volume of a bus, or of every sound for "Master" (1 by default). Raises an error for a bus the project
--- lacks, or a volume below 0
---@param bus string
---@param volume number
function Audio.SetVolume(bus, volume) end

--- Returns the volume of a bus, or of every sound for "Master"
---@param bus string
---@return number
function Audio.GetVolume(bus) end

--- How Audio.PlayOneShot plays a sound
---@class AudioOneShotOptions
---@field position? Vector3 In the world at this position, flat without it
---@field volume? number 1 by default
---@field pan? number -1 left to 1 right, for a flat sound
---@field pitch? number 1 by default
---@field pitchVariation? number The pitch is drawn between pitch - pitchVariation and pitch + pitchVariation
---@field bus? string A bus of the project, or "Master" (the default)
---@field attenuation? AttenuationModel Exponential by default
---@field minDistance? number 1 by default
---@field maxDistance? number 500 by default
---@field rolloff? number 1 by default
---@field dopplerFactor? number In the world: how much the listener's movement changes its pitch (1 by default, as in the air; 0 for not at all)
---@field distanceDelay? boolean In the world: starts as late as it takes to come to the listener, at 343 metres a second (false by default)

--- Plays a sound once, beside the others, with no source: it ends by itself. A sound in the world too far to be heard
--- ends at once. Returns true while it plays. Raises an error for an unknown option, a bus the project lacks, or no
--- sound
---@param sound Sound
---@param options? AudioOneShotOptions
---@return boolean
function Audio.PlayOneShot(sound, options) end

--- The settings of an effect on a bus. Each type reads its own: LOW_PASS and HIGH_PASS wet, frequency and resonance;
--- ECHO wet, delay, decay and damping; REVERB wet, roomSize, damping and width
---@class AudioEffectOptions
---@field wet? number How much of what is heard goes through the effect, 0 to 1 (1 by default, 0.3 for a reverb)
---@field frequency? number LOW_PASS, HIGH_PASS: the tone where it cuts, in hertz, 10 to 20000 (1000 by default)
---@field resonance? number LOW_PASS, HIGH_PASS: how much the tones about the frequency stand out, 0.1 to 20 (0.707, none, by default)
---@field delay? number ECHO: seconds between the sound and its repeats, 0.01 to 2 (0.3 by default)
---@field decay? number ECHO: each repeat's loudness, a share of the one before, 0 to 0.95 (0.5 by default)
---@field damping? number ECHO, REVERB: how fast the high tones die out, 0 to 1 (0.95 at most for an echo; 0.5 by default)
---@field roomSize? number REVERB: from a cupboard (0) to a hall (1) (0.5 by default)
---@field width? number REVERB: how far apart its reflections are heard, 0 to 1 (1 by default)

--- Puts an effect on a bus, or on "Master" for every sound. A bus holds one effect of each type at most, applied in the
--- order of AudioEffect. The options change the effect the bus has of that type, or the type's defaults for a new one;
--- they take effect at once, on the sounds playing too (an echo whose delay changes starts again). A value out of its
--- bounds is brought within them. Raises an error for a bus the project lacks, or an option the type does not read
---@param bus string
---@param effect AudioEffect
---@param options? AudioEffectOptions
function Audio.SetEffect(bus, effect, options) end

--- Takes an effect off a bus, or off "Master". Raises an error for a bus the project lacks
---@param bus string
---@param effect AudioEffect
function Audio.RemoveEffect(bus, effect) end

--- Returns the settings of an effect on a bus, or on "Master" (the options its type reads), or nil if it has none
---@param bus string
---@param effect AudioEffect
---@return AudioEffectOptions?
function Audio.GetEffect(bus, effect) end
