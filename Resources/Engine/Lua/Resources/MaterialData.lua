---@meta

--- A material whose values a script sets, as Resources.GetMaterial and ParticleSystem:GetMaterial return it. The
--- material is shared: a value set holds for every renderer drawing with it. A value is only set on an existing property
--- of the same type (a Vector3 also fills a vec4's xyz, keeping its w)
---@class MaterialData : Material
MaterialData = {}

--- Whether the material has a property of that name
---@param name string
---@return boolean
function MaterialData:Has(name) end

--- Sets a float property; false if it does not exist or is not a float
---@param name string
---@param value number
---@return boolean
function MaterialData:SetFloat(name, value) end

--- Sets a vec2, vec3 or vec4 property; false if it does not exist or is of another type
---@param name string
---@param value Vector2|Vector3|Vector4
---@return boolean
function MaterialData:SetVector(name, value) end

--- A float property's value, nil if there is none
---@param name string
---@return number|nil
function MaterialData:GetFloat(name) end
