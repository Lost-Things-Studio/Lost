---@meta

--- Represents a Material resource handle. Material() makes an empty reference, to declare a material property of a
--- script; a material from Resources.GetMaterial has its properties (its shader's uniforms) read and written. A change
--- is the material's own, for every renderer drawing with it. In the editor, the materials the game's scripts changed
--- get their values back when the game stops.
---@class Material
---@overload fun(): Material
Material = {}

--- Returns the path of the material file it was loaded from ("" for one made at run time)
---@return string
function Material:GetPath() end

--- Returns whether the material has a property of that name (a uniform of its shader)
---@param name string
---@return boolean
function Material:HasProperty(name) end

--- Returns the property's value: a boolean, a number, a Vector2, a Vector3, a Vector4, a Matrix3, a Matrix4 or a
--- Texture; nil for no texture, or a name the material has no property of
---@param name string
---@return boolean|number|Vector2|Vector3|Vector4|Matrix3|Matrix4|Texture|nil
function Material:Get(name) end

--- Sets the property, a value of its own kind (a whole number for an integer uniform, a Texture for a sampler2D), for
--- every renderer drawing with the material. Returns false, with a warning, for a name the material has no property
--- of, a value of another kind or a cube map
---@param name string
---@param value boolean|number|Vector2|Vector3|Vector4|Matrix3|Matrix4|Texture
---@return boolean
function Material:Set(name, value) end
