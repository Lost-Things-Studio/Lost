---@meta

--- Some global resources functions
---@class Resources
Resources = {}

--- Loads (If not already loaded) and returns the Model identified by the given path. Returns nil on failure
---@param path string
---@return Model|nil
function Resources.GetModel(path) end

--- Loads (If not already loaded) and returns the Shader identified by the given path. Returns nil on failure
---@param path string
---@return Shader|nil
function Resources.GetShader(path) end

--- Loads (If not already loaded) and returns the Texture identified by the given path, or one made by
--- Resources.CreateTexture. Returns nil on failure
---@param path string
---@return Texture|nil
function Resources.GetTexture(path) end

--- Loads (If not already loaded) and returns the Material identified by the given path. Returns nil on failure
---@param path string
---@return Material|nil
function Resources.GetMaterial(path) end

--- Loads (If not already loaded) and returns the Sound identified by the given path. Returns nil on failure
---@param path string
---@return Sound|nil
function Resources.GetSound(path) end

--- Builds a model of one mesh from flat arrays of numbers and registers it under the given path, which needs no file
--- (Resources.GetModel(path) returns it too). Building again at the same path replaces the model's mesh in place: every
--- renderer using it draws the new one. Returns the model, or nil and why (an invalid array, or a model loaded from a
--- file at this path)
--- geometry.Positions: x, y, z per vertex (required)
--- geometry.Indices: three vertex indices per triangle, from 0, counter-clockwise seen from the front (required)
--- geometry.Normals: x, y, z per vertex (smoothed from the triangles when missing)
--- geometry.TexCoords: u, v per vertex (zero when missing)
--- geometry.Tangents, geometry.Bitangents: x, y, z per vertex (zero when missing)
--- or geometry is a MeshData (DistanceField:Mesh), used as it is
---@param path string
---@param geometry {Positions: number[], Indices: integer[], Normals: number[]|nil, TexCoords: number[]|nil, Tangents: number[]|nil, Bitangents: number[]|nil}|MeshData
---@param materialName string|nil name of the model's material slot (default "Material")
---@return Model|nil
---@return string|nil
function Resources.CreateModel(path, geometry, materialName) end

--- Makes a texture of black and opaque pixels and registers it under the given path, which needs no file
--- (Resources.GetTexture(path) returns it too); its pixels are written by Texture:SetPixels. Making it again at the same
--- path makes it again in place, at the new size and with the new options: every material using it draws the new
--- one. Each side is 1 to 4096 pixels. Returns the texture, or nil and why (a size, an option, or a texture loaded from a
--- file at this path)
--- options.Filter: "Linear" (default) or "Nearest", how it is sampled between pixels
--- options.Wrap: "Clamp" (default) or "Repeat", how it is sampled beyond its edges
--- options.Mipmaps: true to make its mipmaps, again after each write (default false)
--- options.Format: "RGBA" (default), four bytes a pixel; "Red", one byte a pixel, sampled as grey; or "HDR", four half
--- floats a pixel, for a camera to draw into (Camera:SetTargetTexture), not written by Texture:SetPixels
---@param path string
---@param width integer
---@param height integer
---@param options {Filter: "Linear"|"Nearest"|nil, Wrap: "Clamp"|"Repeat"|nil, Mipmaps: boolean|nil, Format: "RGBA"|"Red"|"HDR"|nil}|nil
---@return Texture|nil
---@return string|nil
function Resources.CreateTexture(path, width, height, options) end

--- Loads (If not already loaded) and returns the value returned by the script identified by the given path. Returns nil on failure
--- The returned value is shared by every script. It is discarded whenever the script engine reloads, which happens when entering play mode, when refreshing scripts, and when a Behaviour is removed
---@param path string
---@return any
function Resources.GetScript(path) end

--- Returns the bytes of a file of the project's assets, or of the engine's with ":" in front, as a string: a table of
--- values in JSON (Json.Decode), a list, a text to show. Returns nil and why on failure: a file that is not there, or a
--- path outside of the assets folders. The file is read at each call: keep what is needed again
---@param path string
---@return string|nil text
---@return string|nil error
function Resources.GetText(path) end

--- Loads (if not already loaded) and returns the value returned by the script at the path, as Resources.GetScript
--- does, but raises an error that says why when the script cannot be loaded. The path is relative to the project's
--- assets, or to the engine's with ":" in front ("Scripts/Core/Signal", ":Libraries/UI/Init.lua"); ".lua" may be
--- left out. Nothing outside the assets folders can be loaded, and a module that requires itself, directly or not,
--- is an error.
---@param path string
---@return any
function require(path) end
