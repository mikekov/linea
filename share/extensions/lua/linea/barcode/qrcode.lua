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
local rs = require("linea.barcode.reed_solomon")
local tables = require("linea.barcode.qrcode_tables")
local qrcode = {}
local alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:"
local modes = {4, 1, 2}
local lengths = {{8,10,9}, {16,12,11}, {16,14,13}}
local levels = {[1]=1, [0]=2, [3]=3, [2]=4}
local masks = {
  function(i,j) return (i+j)%2 == 0 end,
  function(i) return i%2 == 0 end,
  function(_,j) return j%3 == 0 end,
  function(i,j) return (i+j)%3 == 0 end,
  function(i,j) return (i//2+j//3)%2 == 0 end,
  function(i,j) return (i*j)%2+(i*j)%3 == 0 end,
  function(i,j) return ((i*j)%2+(i*j)%3)%2 == 0 end,
  function(i,j) return ((i*j)%3+(i+j)%2)%2 == 0 end,
}

local function blocks_for(version, correction)
  local description = tables.blocks[(version-1)*4 + assert(levels[correction], "invalid correction level")]
  local blocks, capacity = {}, 0
  for i = 1, #description, 3 do
    for _ = 1, description[i] do
      blocks[#blocks+1] = {total = description[i+1], data = description[i+2]}
      capacity = capacity + description[i+2]
    end
  end
  return blocks, capacity
end

local function bit_buffer()
  local result = {bytes = {}, length = 0}
  function result:put(value, length)
    for bit = length-1, 0, -1 do
      local index = self.length//8+1
      self.bytes[index] = (self.bytes[index] or 0) | (((value >> bit)&1) << (7-self.length%8))
      self.length = self.length+1
    end
  end
  return result
end

local function payload(text, mode, version)
  local buffer = bit_buffer()
  buffer:put(modes[mode+1], 4)
  buffer:put(#text, lengths[version < 10 and 1 or version < 27 and 2 or 3][mode+1])
  if mode == 0 then
    for i = 1, #text do buffer:put(text:byte(i), 8) end
  elseif mode == 1 then
    assert(text:match("^%d+$"), "The string is not a valid number")
    for i = 1, #text, 3 do
      local part = text:sub(i, i+2)
      buffer:put(tonumber(part), #part == 3 and 10 or #part == 2 and 7 or 4)
    end
  else
    local function code(index)
      local value = alphabet:find(text:sub(index,index), 1, true)
      assert(value, "Wrong symbol in alphanumeric representation: Should be [A-Z, 0-9] or space $ % * + - . / :")
      return value-1
    end
    local i = 1
    while i+1 <= #text do
      buffer:put(code(i)*45+code(i+1), 11)
      i = i+2
    end
    if i <= #text then buffer:put(code(i), 6) end
  end
  return buffer
end

local function create_data(buffer, blocks, capacity)
  -- end code
  if buffer.length+4 <= capacity*8 then buffer:put(0,4) end
  -- padding
  while buffer.length%8 ~= 0 do buffer:put(0,1) end
  local pad = 0xEC
  while buffer.length < capacity*8 do
    buffer:put(pad,8)
    pad = pad == 0xEC and 0x11 or 0xEC
  end
  local data, ecc, offset, maxdata, maxecc = {}, {}, 0, 0, 0
  for i, block in ipairs(blocks) do
    local bytes = {}
    for j = 1, block.data do bytes[j] = buffer.bytes[offset+j] end
    data[i] = bytes
    ecc[i] = rs.encode(bytes, block.total-block.data, 285, 0)
    offset = offset+block.data
    maxdata, maxecc = math.max(maxdata,#bytes), math.max(maxecc,#ecc[i])
  end
  local result = {}
  for _, parts in ipairs({data,ecc}) do
    for i = 1, parts == data and maxdata or maxecc do
      for _, block in ipairs(parts) do
        if block[i] ~= nil then result[#result+1] = block[i] end
      end
    end
  end
  return result
end

local function digit(value)
  local result = 0
  while value ~= 0 do result, value = result+1, value >> 1 end
  return result
end

local function bch(value, shift, polynomial)
  local result = value << shift
  while digit(result) >= digit(polynomial) do
    result = result ~ (polynomial << (digit(result)-digit(polynomial)))
  end
  return (value << shift) | result
end

local function make(version, correction, data, mask, test)
  local size = version*4+17
  local result = grid.new(size,size,2)
  result.version, result.mask = version, mask
  local array = result.modules
  local function set(row, col, value) array[row+1][col+1] = value and 1 or 0 end
  local function get(row, col) return array[row+1][col+1] end
  local function probe(row,col)
    for r = -1, 7 do
      for c = -1, 7 do
        if row+r >= 0 and row+r < size and col+c >= 0 and col+c < size then
          set(row+r,col+c, (r>=0 and r<=6 and (c==0 or c==6)) or
            (c>=0 and c<=6 and (r==0 or r==6)) or (r>=2 and r<=4 and c>=2 and c<=4))
        end
      end
    end
  end
  probe(0,0)
  probe(size-7,0)
  probe(0,size-7)
  for _, row in ipairs(tables.positions[version]) do
    for _, col in ipairs(tables.positions[version]) do
      if get(row,col) == 2 then
        for r = -2,2 do
          for c = -2,2 do set(row+r,col+c, math.abs(r)==2 or math.abs(c)==2 or (r==0 and c==0)) end
        end
      end
    end
  end
  for r = 8,size-9 do if get(r,6)==2 then set(r,6,r%2==0) end end
  for c = 8,size-9 do if get(6,c)==2 then set(6,c,c%2==0) end end
  local bits = bch((correction << 3)|mask,10,0x537) ~ 0x5412
  for i = 0,14 do
    local dark = not test and ((bits >> i)&1)==1
    -- vertical
    local row = i<6 and i or i<8 and i+1 or size-15+i
    set(row,8,dark)
    -- horizontal
    local col = i<8 and size-i-1 or i==8 and 7 or 14-i
    set(8,col,dark)
  end
  -- fixed
  set(size-8,8,not test)
  if version >= 7 then
    bits = bch(version,12,0x1F25)
    for i = 0,17 do
      local dark = not test and ((bits >> i)&1)==1
      set(i//3,i%3+size-11,dark)
      set(i%3+size-11,i//3,dark)
    end
  end
  local byte, bit, upward = 1, 7, true
  for column = size-1,1,-2 do
    local col = column <= 6 and column-1 or column
    for index = 0,size-1 do
      local row = upward and size-1-index or index
      for c = 0,1 do
        if get(row,col-c)==2 then
          local dark = byte<=#data and ((data[byte] >> bit)&1)==1 or false
          if masks[mask+1](row,col-c) then dark = not dark end
          set(row,col-c,dark)
          bit = bit-1
          if bit == -1 then byte, bit = byte+1, 7 end
        end
      end
    end
    upward = not upward
  end
  return result
end

local function lost_points(value)
  local size, array, lost, dark = value.width, value.modules, 0, 0
  local function at(y,x) return array[y+1][x+1] end
  for y = 0,size-1 do
    for x = 0,size-1 do
      local cell, same = at(y,x), 0
      dark = dark+cell
      -- LEVEL1
      for dy = -1,1 do
        for dx = -1,1 do
          if (dx~=0 or dy~=0) and x+dx>=0 and x+dx<size and y+dy>=0 and y+dy<size and
              cell==at(y+dy,x+dx) then same = same+1 end
        end
      end
      if same>5 then lost = lost+3+same-5 end
      -- LEVEL2
      if x+1<size and y+1<size and (cell+at(y+1,x)+at(y,x+1)+at(y+1,x+1))%4==0 then lost = lost+3 end
      -- LEVEL3
      local function pattern(dx,dy)
        return cell==1 and at(y+dy,x+dx)==0 and at(y+2*dy,x+2*dx)==1 and
          at(y+3*dy,x+3*dx)==1 and at(y+4*dy,x+4*dx)==1 and
          at(y+5*dy,x+5*dx)==0 and at(y+6*dy,x+6*dx)==1
      end
      if x+6<size and pattern(1,0) then lost = lost+40 end
      if y+6<size and pattern(0,1) then lost = lost+40 end
    end
  end
  -- LEVEL4
  return lost + (math.abs((100*dark)//size//size-50)//5)*10
end

function qrcode.encode(text, options)
  assert(type(text)=="string" and #text>0, "Please enter an input text")
  options = options or {}
  local mode = tonumber(options.mode) or 0
  assert(mode~=3, "Class QRKanji is not implemented")
  assert(mode>=0 and mode<=2 and mode%1==0, "invalid QR mode")
  local version = tonumber(options.version) or 0
  local correction = tonumber(options.correction) or 0
  assert(version>=0 and version<=40 and version%1==0, "invalid QR version")
  assert(levels[correction], "invalid correction level")
  local buffer, blocks, capacity
  local automatic = version==0
  if automatic then version = 1 end
  repeat
    blocks, capacity = blocks_for(version,correction)
    buffer = payload(text,mode,version)
    if buffer.length<=capacity*8 then break end
    assert(automatic and version<40, "The string is too large to represent as QR code")
    version = version+1
  until false
  local data = create_data(buffer,blocks,capacity)
  local best, minimum = 0, math.huge
  for mask = 0,7 do
    local loss = lost_points(make(version,correction,data,mask,true))
    if loss<minimum then best, minimum = mask, loss end
  end
  return make(version,correction,data,best,false)
end

return qrcode
