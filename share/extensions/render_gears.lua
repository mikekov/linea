-- Copyright (C) 2007 Aaron Spike  (aaron @ ekips.org)
-- Copyright (C) 2007 Tavmjong Bah (tavmjong @ free.fr)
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

-- Generate gears in SVG.

local context = require("linea.extension").context()
local document = context.document
local parameters = context.parameters

local function involute_intersect_angle(base_radius, radius)
  return (math.sqrt(radius * radius - base_radius * base_radius) / base_radius) -
    math.acos(base_radius / radius)
end

local function point_on_circle(radius, angle)
  return radius * math.cos(angle), radius * math.sin(angle)
end

local function unit_to_user_unit(value, unit)
  if unit == "in" then
    return value * 96
  end
  if unit == "mm" then
    return value * 96 / 25.4
  end
  return value
end

local teeth = math.floor(tonumber(parameters.teeth) or 24)
local unit = parameters.unit or "px"
local pitch = unit_to_user_unit(tonumber(parameters.pitch) or 20.0, unit)
local angle = tonumber(parameters.angle) or 20.0 -- Tangent to tooth at circular pitch versus radial line.
local center_diameter = unit_to_user_unit(tonumber(parameters.centerdiameter) or 20.0, unit)

assert(teeth > 0, "number of teeth must be positive")
assert(pitch > 0, "circular pitch must be positive")

local two_pi = 2.0 * math.pi

-- Pitch (circular pitch): length of the arc from one tooth to the next.
-- Pitch diameter: diameter of the pitch circle.
local pitch_diameter = teeth * pitch / math.pi
local pitch_radius = pitch_diameter / 2.0

-- Base circle.
local base_diameter = pitch_diameter * math.cos(math.rad(angle))
local base_radius = base_diameter / 2.0

-- Diametral pitch: number of teeth per unit length.
local pitch_diametral = teeth / pitch_diameter

-- Addendum: radial distance from pitch circle to outside circle.
local addendum = 1.0 / pitch_diametral

-- Outer circle.
local outer_radius = pitch_radius + addendum

-- Tooth thickness: tooth width along pitch circle.
local half_thick_angle = two_pi / (4.0 * teeth)
local pitch_to_base_angle = involute_intersect_angle(base_radius, pitch_radius)
local pitch_to_outer_angle = involute_intersect_angle(base_radius, outer_radius) - pitch_to_base_angle

-- Clearance: radial distance between top of tooth on one gear to bottom of gap on another.
local clearance = 0.0

-- Dedendum: radial distance from pitch circle to root diameter.
local dedendum = addendum + clearance
local root_radius = pitch_radius - dedendum

local style = "fill:none;stroke:#000000;stroke-width:1"

local group = document:create("g", {})
group.label = "Rendered Gears"

local gear = group:create("path", {style = style})

local first = true
for tooth = 0, teeth - 1 do
  local center = tooth * two_pi / teeth

  -- Angles.
  local pitch1 = center - half_thick_angle
  local base1 = pitch1 - pitch_to_base_angle
  local outer1 = pitch1 + pitch_to_outer_angle

  local pitch2 = center + half_thick_angle
  local base2 = pitch2 + pitch_to_base_angle
  local outer2 = pitch2 - pitch_to_outer_angle

  -- Points.
  local b1x, b1y = point_on_circle(base_radius, base1)
  local p1x, p1y = point_on_circle(pitch_radius, pitch1)
  local o1x, o1y = point_on_circle(outer_radius, outer1)

  local b2x, b2y = point_on_circle(base_radius, base2)
  local p2x, p2y = point_on_circle(pitch_radius, pitch2)
  local o2x, o2y = point_on_circle(outer_radius, outer2)

  local points
  if root_radius > base_radius then
    local pitch_to_root_angle = pitch_to_base_angle - involute_intersect_angle(base_radius, root_radius)
    local root1 = pitch1 - pitch_to_root_angle
    local root2 = pitch2 + pitch_to_root_angle
    local r1x, r1y = point_on_circle(root_radius, root1)
    local r2x, r2y = point_on_circle(root_radius, root2)
    points = {{r1x, r1y}, {p1x, p1y}, {o1x, o1y}, {o2x, o2y}, {p2x, p2y}, {r2x, r2y}}
  else
    local r1x, r1y = point_on_circle(root_radius, base1)
    local r2x, r2y = point_on_circle(root_radius, base2)
    points = {{r1x, r1y}, {b1x, b1y}, {p1x, p1y}, {o1x, o1y}, {o2x, o2y}, {p2x, p2y}, {b2x, b2y}, {r2x, r2y}}
  end

  for _, point in ipairs(points) do
    if first then
      gear:move_to(point[1], point[2])
      first = false
    else
      gear:line_to(point[1], point[2])
    end
  end
end
gear:close()

if center_diameter > 0.0 then
  local hole = group:create("circle", {cx = 0, cy = 0, r = center_diameter / 2.0, style = style})
  hole.label = "Gear center hole"
end
