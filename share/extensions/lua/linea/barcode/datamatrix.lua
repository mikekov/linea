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

local grid = require("linea.render.module_grid")
local rs = require("linea.barcode.reed_solomon")
local datamatrix = {}
local INVALID_BIT = 2

-- 'id': (nrow, ncol, drow, dcol, reg_row, reg_col, nd, nc, inter)
local symbols = {
  sq10 = {10,10,8,8,1,1,3,5,1}, sq12 = {12,12,10,10,1,1,5,7,1},
  sq14 = {14,14,12,12,1,1,8,10,1}, sq16 = {16,16,14,14,1,1,12,12,1},
  sq18 = {18,18,16,16,1,1,18,14,1}, sq20 = {20,20,18,18,1,1,22,18,1},
  sq22 = {22,22,20,20,1,1,30,20,1}, sq24 = {24,24,22,22,1,1,36,24,1},
  sq26 = {26,26,24,24,1,1,44,28,1}, sq32 = {32,32,14,14,2,2,62,36,1},
  sq36 = {36,36,16,16,2,2,86,42,1}, sq40 = {40,40,18,18,2,2,114,48,1},
  sq44 = {44,44,20,20,2,2,144,56,1}, sq48 = {48,48,22,22,2,2,174,68,1},
  sq52 = {52,52,24,24,2,2,102,42,2}, sq64 = {64,64,14,14,4,4,140,56,2},
  sq72 = {72,72,16,16,4,4,92,36,4}, sq80 = {80,80,18,18,4,4,114,48,4},
  sq88 = {88,88,20,20,4,4,144,56,4}, sq96 = {96,96,22,22,4,4,174,68,4},
  sq104 = {104,104,24,24,4,4,136,56,6}, sq120 = {120,120,18,18,6,6,175,68,6},
  sq132 = {132,132,20,20,6,6,163,62,8},
  -- there are two separate sections of the data matrix with different interleaving
  -- and reed-solomon parameters. this will be handled separately.
  sq144 = {144,144,22,22,6,6,0,0,0},
  rect8x18 = {8,18,6,16,1,1,5,7,1}, rect8x32 = {8,32,6,14,1,2,10,11,1},
  rect12x26 = {12,26,10,24,1,1,16,14,1}, rect12x36 = {12,36,10,16,1,2,22,18,1},
  rect16x36 = {16,36,14,16,1,2,32,24,1}, rect16x48 = {16,48,14,22,1,2,49,28,1},
}

local function encode_to_ascii(text)
  local characters, data = {}, {}
  for _, character in utf8.codes(text) do characters[#characters + 1] = character end
  local i = 1
  while i <= #characters do
    local a, b = characters[i], characters[i + 1]
    -- check for double digits, if the next char is also a digit
    if a >= 48 and a <= 57 and b and b >= 48 and b <= 57 then
      data[#data + 1] = (a - 48) * 10 + b - 48 + 130
      i = i + 2
    else
      -- codeword is ASCII value + 1 (ISO 16022:2006 5.2.3)
      data[#data + 1] = a + 1
      i = i + 1
    end
  end
  return data
end

-- Pad character randomization, to prevent regular patterns appearing
-- in the data matrix
local function partition_data(data, capacity)
  local blocks = {}
  for start = 1, #data, capacity do
    local block = {}
    for i = start, math.min(start + capacity - 1, #data) do block[#block + 1] = data[i] end
    local position, padded = #data, false
    while #block < capacity do
      local value = 129 -- PAD codeword (ISO 16022:2006 5.2.3)
      if padded then
        value = value + ((149 * position) % 253) + 1
        if value > 254 then value = value - 254 end
      end
      block[#block + 1], padded, position = value, true, position + 1
    end
    blocks[#blocks + 1] = block
  end
  return blocks
end

-- eg interleave( [1,2,3,4,5,6], 2 ) -> [1,3,5], [2,4,6]
local function interleave(block, count)
  local blocks = {}
  for i = 1, count do
    local part = {}
    for j = i, #block, count do part[#part + 1] = block[j] end
    blocks[i] = part
  end
  return blocks
end

local function add_ecc(blocks, count)
  for _, block in ipairs(blocks) do
    -- prime modulus polynomial for ECC-200 is 0b100101101 = 301 (ISO 16022:2006 5.7.1)
    local ecc = rs.encode(block, count, 301, 1)
    for _, byte in ipairs(ecc) do block[#block + 1] = byte end
  end
end

local function codewords(text, metrics)
  local nrow, _, _, _, _, _, nd, nc, inter = table.unpack(metrics)
  local size144 = nrow == 144
  local data = partition_data(encode_to_ascii(text), size144 and 1558 or nd * inter)
  local result = {}
  for _, block in ipairs(data) do
    local blocks
    if size144 then
      local first, second = {}, {}
      -- 1558 =156*8 + 155*2
      for i, byte in ipairs(block) do
        local part = i <= 156 * 8 and first or second
        part[#part + 1] = byte
      end
      blocks = interleave(first, 8)
      local last = interleave(second, 2)
      add_ecc(blocks, 62)
      add_ecc(last, 62)
      for _, part in ipairs(last) do blocks[#blocks + 1] = part end
      nd, nc, inter = 155, 62, 10
    else
      blocks = interleave(block, inter)
      add_ecc(blocks, nc)
    end
    local stream = {}
    for j = 0, (size144 and 1558 or nd * inter) - 1 do
      stream[#stream + 1] = blocks[j % inter + 1][j // inter + 1]
    end
    for j = 0, (size144 and 620 or nc * inter) - 1 do
      stream[#stream + 1] = blocks[j % inter + 1][nd + j // inter + 1]
    end
    result[#result + 1] = stream
  end
  return result
end

local function place_bits(data, nrow, ncol)
  local result = grid.new(ncol, nrow, INVALID_BIT)
  local array = result.modules
  local function module(row, col, value)
    if row < 0 then
      row = row + nrow
      col = col + 4 - ((nrow + 4) % 8)
    end
    if col < 0 then
      col = col + ncol
      row = row + 4 - ((ncol + 4) % 8)
    end
    array[row + 1][col + 1] = value
  end
  local character = 1
  local function square(case, row, col)
    local positions
    if case == 0 then
      positions = {{row-1,0},{row-1,1},{row-1,2},{0,col-2},{0,col-1},{1,col-1},{2,col-1},{3,col-1}}
    elseif case == 1 then
      positions = {{row-3,0},{row-2,0},{row-1,0},{0,col-4},{0,col-3},{0,col-2},{0,col-1},{1,col-1}}
    elseif case == 2 then
      positions = {{row-3,0},{row-2,0},{row-1,0},{0,col-2},{0,col-1},{1,col-1},{2,col-1},{3,col-1}}
    elseif case == 3 then
      positions = {{row-1,0},{row-1,col-1},{0,col-3},{0,col-2},{0,col-1},{1,col-3},{1,col-2},{1,col-1}}
    else
      -- "utah" places the 8 bits of a utah-shaped symbol character in ECC200
      positions = {{row-2,col-2},{row-2,col-1},{row-1,col-2},{row-1,col-1},
                   {row-1,col},{row,col-2},{row,col-1},{row,col}}
    end
    for i, position in ipairs(positions) do
      -- the MSB is bit 1, LSB is bit 8
      module(position[1], position[2], (assert(data[character], "missing codeword") >> (8-i)) & 1)
    end
    character = character + 1
  end
  -- Starting in the correct location for character #1, bit 8,...
  local row, col = 4, 0
  repeat
    -- first check for one of the special corner cases, then...
    if row == nrow and col == 0 then square(0, nrow, ncol)
    elseif row == nrow - 2 and col == 0 and ncol % 4 ~= 0 then square(1, nrow, ncol)
    elseif row == nrow - 2 and col == 0 and ncol % 8 == 4 then square(2, nrow, ncol)
    elseif row == nrow + 4 and col == 2 and ncol % 8 == 0 then square(3, nrow, ncol) end
    -- sweep upward diagonally, inserting successive characters,...
    while row >= 0 and col < ncol do
      if row < nrow and col >= 0 and array[row+1][col+1] == INVALID_BIT then square(-1, row, col) end
      row, col = row - 2, col + 2
    end
    row, col = row + 1, col + 3
    -- & then sweep downward diagonally, inserting successive characters,...
    while row < nrow and col >= 0 do
      if row >= 0 and col < ncol and array[row+1][col+1] == INVALID_BIT then square(-1, row, col) end
      row, col = row + 2, col - 2
    end
    row, col = row + 3, col + 1
  until row >= nrow and col >= ncol
  -- Lastly, if the lower righthand corner is untouched, fill in fixed pattern
  if array[nrow][ncol] == INVALID_BIT then
    array[nrow][ncol-1], array[nrow][ncol] = 0, 1
    array[nrow-1][ncol], array[nrow-1][ncol-1] = 0, 1
  end
  return result
end

local function add_finder_pattern(data, metrics)
  local nrow, ncol, drow, dcol, regrow, regcol = table.unpack(metrics)
  local result = grid.new(ncol, nrow)
  local array = result.modules
  for i = 0, regcol - 1 do
    for y = 0, nrow - 1 do
      array[y+1][i*(dcol+2)+1] = 1 -- vertical black bar on left
      array[y+1][i*(dcol+2)+dcol+2] = y % 2 -- alternating blocks
    end
  end
  for i = 0, regrow - 1 do
    for x = 0, ncol - 1 do
      array[i*(drow+2)+drow+2][x+1] = 1 -- horizontal black bar at bottom
      array[i*(drow+2)+1][x+1] = (x+1) % 2 -- alternating blocks
    end
  end
  for y = 0, data.height - 1 do
    for x = 0, data.width - 1 do
      -- offset by 1, plus two for every addition block
      array[y+2+2*(y//drow)][x+2+2*(x//dcol)] = data.modules[y+1][x+1]
    end
  end
  return result
end

function datamatrix.encode(text, symbol)
  assert(type(text) == "string" and #text > 0, "Please enter an input string.")
  local metrics = assert(symbols[symbol], "Invalid symbol size.")
  local result = {}
  for _, stream in ipairs(codewords(text, metrics)) do
    local data = place_bits(stream, metrics[3]*metrics[5], metrics[4]*metrics[6])
    result[#result + 1] = add_finder_pattern(data, metrics)
  end
  return result
end

return datamatrix
