-- Copyright (C) 2009 Kazuhiko Arase (http://www.d-project.com/)
--               2010 Bulia Byak <buliabyak@gmail.com>
--               2018 Kirill Okhotnikov <kirill.okhotnikov@gmail.com>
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
-- Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110, USA.

local context = require("linea.extension").context()
local qrcode = require("linea.barcode.qrcode")
local grid = require("linea.render.module_grid")
local contours = require("linea.render.grid_contours")
local document, options = context.document, context.parameters
local text = options.text or "https://inkscape.org"
assert(#text > 0, "Please enter an input text")
local matrix = qrcode.encode(linea.encode_text(text:gsub("\\n", "\n"), options.encoding or "latin_1"), {
  mode = options.qrmode, version = options.typenumber, correction = options.correctionlevel,
})
local size = tonumber(options.modulesize or 4)
assert(size and size >= 0 and size < math.huge, "Invalid square size")
local invert = options.invert == true
local margin, drawtype = 4, options.drawtype or "smooth"
local path, reference, scale_x, scale_y

local function number(value)
  return string.format("%.17g", value)
end

local function position(x, y)
  return (x + margin) * size, (y + margin) * size
end

if drawtype == "smooth" then
  local commands = contours.path(matrix, {
    size = size, margin = margin, invert = invert,
    smoothval = options.smoothval, smoothness = options.smoothness,
  })
  local parts = {}
  for _, command in ipairs(commands) do
    for _, value in ipairs(command) do
      parts[#parts + 1] = type(value) == "number" and number(value) or value
    end
  end
  path = table.concat(parts, " ")
elseif drawtype == "pathpreset" then
  local shape
  if (options.pathtype or "simple") == "simple" then
    shape = "h 1 v 1 h -1"
  else
    shape = "m 0.5,0.5 " ..
      "c 0.2761423745,0 0.5,0.2238576255 0.5,0.5 " ..
      "c 0,0.2761423745 -0.2238576255,0.5 -0.5,0.5 " ..
      "c -0.2761423745,0 -0.5,-0.2238576255 -0.5,-0.5 " ..
      "c 0,-0.2761423745 0.2238576255,-0.5 0.5,-0.5"
  end
  shape = shape:gsub("[-%d.]+", function(value) return number(tonumber(value) * size) end)
  local parts = {}
  grid.each_dark(matrix, invert, function(col, row)
    local x, y = position(col, row)
    parts[#parts + 1] = "M " .. number(x) .. " " .. number(y) .. " " .. shape .. " Z"
  end)
  path = table.concat(parts, " ")
elseif drawtype == "selection" or drawtype == "symbol" then
  if drawtype == "selection" then
    local selection = linea.selection()
    reference = selection and selection:items()[1]
    assert(reference, "Please select an element to clone")
  else
    local id = options.symbolid or ""
    assert(id ~= "", "Please enter symbol id")
    reference = assert(document:object(id), "Can't find symbol " .. id)
  end
  local bounds = reference:bounding_box()
  assert(bounds and bounds.width > 0 and bounds.height > 0, "The cloned object must have a nonempty bounding box")
  assert(size > 0, "Square size must be positive when cloning")
  scale_x, scale_y = size / bounds.width, size / bounds.height
else
  error("Unknown draw type: " .. tostring(drawtype))
end

local x, y = document:viewport_center()
local scale = document:unit_to_user(1, "px") -- convert to document units
local attributes = {
  transform = "translate(" .. number(x) .. "," .. number(y) .. ") scale(" .. number(scale) .. ")",
}
if options.groupid and options.groupid ~= "" then attributes.id = options.groupid end
local group = document:create_svg("g", attributes)
group.label = "QR Code: " .. text

-- white background providing margin:
group:create_local("rect", {
  x = 0, y = 0, width = (matrix.width + 2 * margin) * size, height = (matrix.height + 2 * margin) * size,
  style = "stroke:none;fill:" .. (invert and "black" or "white"),
})
local foreground = group:create_local("g", {style = "stroke:none;fill:" .. (invert and "white" or "black")})
if path then
  foreground:create_local("path", {d = path})
else
  local clones = foreground:create_local("g", {})
  local transform = "scale(" .. number(scale_x) .. "," .. number(scale_y) .. ")"
  grid.each_dark(matrix, invert, function(col, row)
    local x, y = position(col, row)
    -- Inkscape doesn't support width/height on use tags
    clones:create_local("use", {['xlink:href'] = "#" .. reference.id, x = x / scale_x, y = y / scale_y, transform = transform})
  end)
end
