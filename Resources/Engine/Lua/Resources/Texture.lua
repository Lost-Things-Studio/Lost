---@meta

--- Represents a Texture resource handle. Texture() makes an empty reference, to declare a texture property of a
--- script; a texture from Resources.GetTexture or Resources.CreateTexture tells its size, and one made by a script
--- (Resources.CreateTexture) has its pixels written by it. A texture is set on a material's sampler2D property with
--- Material:Set.
---@class Texture
---@overload fun(): Texture
Texture = {}

--- Returns the path the texture is registered under
---@return string
function Texture:GetPath() end

--- Returns the texture's width, in pixels
---@return integer
function Texture:GetWidth() end

--- Returns the texture's height, in pixels
---@return integer
function Texture:GetHeight() end

--- Writes the pixels of a region of a texture made by Resources.CreateTexture: x and y from 0 at the top-left corner of
--- the image (the corner at texture coordinates (0, 1), as for an image file), and the bytes of its width * height
--- pixels, row by row from its top, four bytes a pixel (red, green, blue, alpha) or one for a "Red" texture. Its
--- mipmaps, if it has any, are made again. Returns false, with a warning, for a texture loaded from a file, a region
--- that goes out of the texture, or bytes of another count
---@param x integer
---@param y integer
---@param width integer
---@param height integer
---@param bytes string binary string, as string.char or string.pack make them
---@return boolean
function Texture:SetPixels(x, y, width, height, bytes) end
