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

local context = require("linea.extension").context()
local datamatrix = require("linea.barcode.datamatrix")
local grid = require("linea.render.module_grid")
local parameters = context.parameters
local size = tonumber(parameters.size or 4)
assert(size and size > 0 and size % 1 == 0, "Square size must be a positive integer.")

-- create a 2d list corresponding to the 1's and 0s of the DataMatrix
local encoded = datamatrix.encode(parameters.text or "Inkscape", parameters.symbol or "sq10")
local x, y = context.document:viewport_center()
local group = context.document:create_svg("g", {
  transform = string.format("translate(%.17g,%.17g)", x, y),
})
group.label = "DataMatrix"
local spacing = encoded[1].width * size * 1.5
for i, matrix in ipairs(encoded) do
  grid.rectangles(group, matrix, size, (i - 1) * spacing)
end
