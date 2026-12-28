-- Copyright (C) 2009 John Beard john.j.beard@gmail.com
--
-- This program is free software; you can redistribute it and/or modify
-- it under the terms of the GNU General Public License as published by
-- the Free Software Foundation; either version 2 of the License, or
-- (at your option) any later version.
--
-- This program is distributed in the hope that it will be useful,
-- but WITHOUT ANY WARRANTY; without even the implied warranty of
-- MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
-- GNU General Public License for more details.
--
-- You should have received a copy of the GNU General Public License
-- along with this program; if not, write to the Free Software
-- Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

local reed_solomon = {}
local fields, generators = {}, {}

local function field(polynomial)
  if fields[polynomial] then return fields[polynomial] end
  local exp, log, value = {}, {}, 1
  for i = 0, 254 do
    exp[i], log[value] = value, i
    value = value << 1
    if value >= 256 then value = value ~ polynomial end
  end
  local function multiply(a, b)
    if a == 0 or b == 0 then return 0 end
    return exp[(assert(log[a], "invalid codeword") + assert(log[b], "invalid codeword")) % 255]
  end
  local result = {exp = exp, multiply = multiply}
  fields[polynomial] = result
  return result
end

function reed_solomon.encode(data, count, polynomial, first_root)
  assert(count > 0 and count % 1 == 0, "invalid error correction length")
  local arithmetic = field(polynomial)
  local key = polynomial .. ":" .. first_root .. ":" .. count
  local generator = generators[key]
  if not generator then
    generator = {1}
    for i = first_root, first_root + count - 1 do
      local next_generator = {}
      for j = 1, #generator + 1 do next_generator[j] = 0 end
      for j, coefficient in ipairs(generator) do
        next_generator[j] = next_generator[j] ~ coefficient
        next_generator[j + 1] = next_generator[j + 1] ~
          arithmetic.multiply(coefficient, arithmetic.exp[i % 255])
      end
      generator = next_generator
    end
    generators[key] = generator
  end
  local remainder = {}
  for i = 1, count do remainder[i] = 0 end
  for _, byte in ipairs(data) do
    assert(byte >= 0 and byte <= 255 and byte % 1 == 0, "invalid codeword")
    local factor = byte ~ remainder[1]
    for i = 1, count do
      remainder[i] = (remainder[i + 1] or 0) ~ arithmetic.multiply(factor, generator[i + 1])
    end
  end
  return remainder
end

return reed_solomon
