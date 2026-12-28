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

local grid = {}

function grid.new(width, height, value)
  assert(width > 0 and height > 0 and width % 1 == 0 and height % 1 == 0, "invalid grid dimensions")
  local result = {width = width, height = height, modules = {}}
  for y = 1, height do
    local row = {}
    for x = 1, width do row[x] = value or 0 end
    result.modules[y] = row
  end
  return result
end

function grid.is_dark(value, x, y, invert)
  if x < 0 or y < 0 or x >= value.width or y >= value.height then return false end
  local cell = value.modules[y + 1][x + 1]
  assert(cell == 0 or cell == 1, "invalid module value")
  return (cell == 1) ~= (invert == true)
end

function grid.each_dark(value, invert, visit)
  for y = 0, value.height - 1 do
    for x = 0, value.width - 1 do
      if grid.is_dark(value, x, y, invert) then visit(x, y) end
    end
  end
end

function grid.rectangles(parent, value, size, offset_x, offset_y)
  assert(size > 0, "module size must be positive")
  grid.each_dark(value, false, function(x, y)
    parent:create_local("rect", {
      x = x * size + (offset_x or 0), y = y * size + (offset_y or 0),
      width = size, height = size,
      style = "stroke:none;stroke-width:1;fill:#000000",
    })
  end)
end

return grid
