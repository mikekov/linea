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

local grid = require("linea.render.module_grid")
local contours = {}
local directions = {{1,0},{0,-1},{-1,0},{0,1}}
local direction_table = {}
for configuration = 0,15 do
  local list = {}
  for direction = 0,3 do
    if (configuration & (1 << direction))==0 and (configuration & (1 << ((direction-1)%4)))~=0 then
      list[#list+1] = direction
    end
  end
  direction_table[configuration] = list
end

local function move(vertex)
  local direction = directions[vertex.direction+1]
  return vertex.x+direction[1], vertex.y+direction[2]
end

local function vertices(value, invert)
  local result, lookup = {}, {}
  local function dark(x,y) return grid.is_dark(value,x,y,invert) and 1 or 0 end
  for row = 0,value.height do
    for col = 0,value.width do
      -- Create vertex
      local configuration = dark(col,row-1)+2*dark(col-1,row-1)+4*dark(col-1,row)+8*dark(col,row)
      local list = direction_table[configuration]
      for _, direction in ipairs(list) do
        local vertex = {x=col,y=row,direction=direction,ambiguous=#list>1,id=#result+1}
        result[#result+1] = vertex
        local key = row*(value.width+1)+col
        lookup[key] = lookup[key] or {}
        lookup[key][#lookup[key]+1] = vertex
      end
    end
  end
  return result, lookup
end

function contours.path(value, options)
  options = options or {}
  local size, margin = options.size or 1, options.margin or 0
  local smoothing, style = options.smoothval or 0.2, options.smoothness or "neutral"
  assert(style=="neutral" or style=="greedy" or style=="proud", "invalid smooth type")
  assert(smoothing>=0 and smoothing<=1, "invalid smoothing factor")
  local all, lookup = vertices(value, options.invert)
  local visited, commands = {}, {}
  local function position(vertex, extra)
    local x,y = move(vertex)
    local sc = (extra or 1)*smoothing/2
    return {vertex.x*(1-sc)+x*sc,vertex.y*(1-sc)+y*sc},
           {vertex.x*sc+x*(1-sc),vertex.y*sc+y*(1-sc)}
  end
  local function command(letter, ...)
    local result = {letter}
    for _, point in ipairs({...}) do
      result[#result+1], result[#result+2] = (point[1]+margin)*size, (point[2]+margin)*size
    end
    commands[#commands+1] = result
  end
  local function next_vertex(vertex)
    local x,y = move(vertex)
    local candidates = lookup[y*(value.width+1)+x]
    assert(candidates and #candidates>=1 and #candidates<=2, "Vertex has no connections")
    if #candidates==1 then return candidates[1] end
    local a,b = candidates[1],candidates[2]
    assert((a.direction==(vertex.direction-1)%4 and b.direction==(vertex.direction+1)%4) or
      (b.direction==(vertex.direction-1)%4 and a.direction==(vertex.direction+1)%4), "Bad next vertex directions")
    -- Greedy - CCW turn, proud and neutral CW turn
    return ((style=="greedy")== (a.direction==(vertex.direction+1)%4)) and a or b
  end
  for i = #all,1,-1 do
    local start = all[i]
    if not visited[start.id] then
      local ring, current = {start}, next_vertex(start)
      while current~=start do
        assert(#ring<#all, "Grid contour does not close")
        ring[#ring+1] = current
        current = next_vertex(current)
      end
      local first = position(start)
      command("M",first)
      for j, vertex in ipairs(ring) do
        visited[vertex.id] = true
        local following = ring[j%#ring+1]
        if vertex.direction~=following.direction then
          if style~="neutral" or not following.ambiguous then
            -- Add bezier
            -- Opt length http://spencermortensen.com/articles/bezier-circle/
            -- c = 0.552284749
            local extra = 1-0.552284749
            local _, bs = position(vertex)
            local _, bp1 = position(vertex,extra)
            local bp2 = position(following,extra)
            local bf = position(following)
            command("L",bs)
            command("C",bp1,bp2,bf)
          else
            -- Add straight
            command("L",{following.x,following.y})
          end
        end
      end
      command("Z")
    end
  end
  return commands
end

return contours
