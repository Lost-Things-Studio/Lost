---@meta

--- The effects a bus, or the Master, can put on what plays on it, in the order they are applied (see Audio.SetEffect
--- and the engine's Docs/Audio.md)
---@enum AudioEffect
AudioEffect = {
    --- Keeps the tones below its frequency: a sound heard through a wall, or under water
    LOW_PASS = 0,
    --- Keeps the tones above its frequency: a small radio, a telephone
    HIGH_PASS = 1,
    --- Repeats the sound after a delay, each repeat quieter
    ECHO = 2,
    --- A room's or a cave's reflections, which linger after the sound
    REVERB = 3,
}
