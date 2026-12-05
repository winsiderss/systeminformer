--
-- Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
--
-- This file is part of System Informer.
--
-- Authors:
--
--     jxy-s   2026
--

--
-- Reads the Intel overclocking mailbox (MSR 150h) on processor 0:0 of the
-- parts below: for each plane of the part's row, the capabilities command
-- (01h) and the read command (10h), each with run/busy [63] and the plane in
-- [47:40], after the mailbox is idle, then the reply once it is idle again,
-- and where the row has points, the read command with each point in [55:48];
-- then, where the row has regulator fields, the regulators command (04h) and
-- the current limit command (16h) for each regulator address it gives; then
-- the bus clock (05h), ring down-bin (18h), AVX ratio (1Ah) and SVID (12h)
-- commands the model asks. The routine favored sends the favoured core
-- command (1Ch) on each processor it is given. Only those nine commands are
-- ever written, with data 0.
--

local nt = require('nt')

local MSR_OC_MAILBOX = 0x150
local RUN_BUSY = 1 << 63
local COMMAND_CAPABILITIES = 0x01
local COMMAND_REGULATORS = 0x04
local COMMAND_BUS_CLOCK = 0x05
local COMMAND_READ = 0x10
local COMMAND_SVID = 0x12
local COMMAND_CURRENT_LIMIT = 0x16
local COMMAND_RING_DOWN_BIN = 0x18
local COMMAND_AVX_RATIO = 0x1a
local COMMAND_FAVORED = 0x1c
local FAVORED_MAX = 32
local POINTS_MAX = 15
local POINT_PLANE_MAX = 7
local POLLS_MAX = 100
local POLL_US = 10

-- The regulator fields of the 04h reply: the low bit of each 4-bit address
-- and the plane the regulator serves, in the order asked.
local LIMITS_1 = { { 0, 4 }, { 5, 0 }, { 10, 2 }, { 15, 3 }, { 20, 1 } }
local LIMITS_2 = { { 8, 0 }, { 13, 1 } }

-- The planes asked, by index, the regulator fields where they are asked, and
-- whether the points are; the rows below are named by group.
local A = { planes = { 0, 1, 2, 3, 4, 5 } }
local B = { planes = { 0, 1, 2, 3, 4 } }
local BP = { planes = B.planes, points = true }
local B1 = { planes = B.planes, limits = LIMITS_1 }
local B1P = { planes = B.planes, limits = LIMITS_1, points = true }
local C = { planes = { 0, 1, 2, 3, 4, 5 }, limits = LIMITS_2, points = true }
local D = { planes = { 0, 2, 4, 5, 6, 7, 8, 9, 10 }, points = true }
local E = { planes = { 0, 1, 2, 3, 4, 6, 7, 8 }, limits = LIMITS_2, points = true }
local F = { planes = { 0, 2, 4, 7, 8, 9 }, points = true }
local G = { planes = { 0, 1, 2, 6, 7, 8 }, points = true }
local G2 = { planes = G.planes, limits = LIMITS_2, points = true }

-- By family, then model.
local MODELS = {
  [6] = {
    [0x3c] = A,
    [0x3d] = A,
    [0x3f] = A,
    [0x45] = A,
    [0x46] = A,
    [0x47] = A,
    [0x4f] = A,
    [0x56] = A,
    [0x4e] = B1,
    [0x5e] = B1,
    [0x55] = B,
    [0x8e] = B1,
    [0x9e] = B1,
    [0xa5] = B1P,
    [0xa6] = B1,
    [0x66] = B,
    [0x67] = B,
    [0x6a] = B,
    [0x6c] = B,
    [0x7d] = B,
    [0x7e] = B,
    [0x9d] = B,
    [0xa7] = B1P,
    [0xa8] = B,
    [0x8c] = BP,
    [0x8d] = BP,
    [0x97] = C,
    [0x9a] = C,
    [0xbe] = C,
    [0xb7] = C,
    [0xba] = C,
    [0xbf] = C,
    [0xd7] = C,
    [0x8f] = D,
    [0x95] = D,
    [0xcf] = D,
    [0xaa] = E,
    [0xac] = E,
    [0xb5] = E,
    [0xc5] = E,
    [0xc6] = E,
    [0xca] = E,
    [0xbc] = E,
    [0xbd] = E,
    [0xcc] = E,
    [0xe5] = E,
    [0xd5] = E,
    [0xad] = F,
    [0xae] = F,
  },
  [0x12] = {
    [0x1] = G2,
    [0x3] = G2,
    [0x6] = G2,
    [0x7] = G2,
    [0x9] = G2,
    [0xa] = G2,
  },
  [0x13] = {
    [0x1] = F,
    [0x8] = G,
  },
}

-- The last commands asked, in order: by family 6 model where listed here,
-- else none on group A and the bus clock and AVX ratio commands on the rest.
local LAST_6 = {
  [0x4f] = { COMMAND_AVX_RATIO },
  [0x4e] = { COMMAND_BUS_CLOCK },
  [0x5e] = { COMMAND_BUS_CLOCK },
  [0x55] = { COMMAND_BUS_CLOCK, COMMAND_AVX_RATIO, COMMAND_SVID },
  [0x8e] = { COMMAND_BUS_CLOCK, COMMAND_RING_DOWN_BIN },
  [0x9e] = { COMMAND_BUS_CLOCK, COMMAND_RING_DOWN_BIN, COMMAND_AVX_RATIO },
  [0xa5] = { COMMAND_BUS_CLOCK, COMMAND_RING_DOWN_BIN, COMMAND_AVX_RATIO },
  [0xa6] = { COMMAND_BUS_CLOCK },
  [0x66] = { COMMAND_BUS_CLOCK },
  [0x67] = { COMMAND_BUS_CLOCK },
}
local LAST = { COMMAND_BUS_CLOCK, COMMAND_AVX_RATIO }
local LAST_NONE = {}

local kept = {}

-- The row of processor 0:0 when it is an Intel model listed above, else
-- false; nil and a status when CPUID failed.
local function cpu_listed()
  if kept.cpu ~= nil then
    return kept.cpu
  end
  local items = string.pack('<I2I2I4I4', 0, 0, 0, 0) .. string.pack('<I2I2I4I4', 0, 0, 1, 0)
  local results, status = ksi.hw.cpuid(items)
  if not results then
    ksi.trace('cpuid failed: 0x%x', status)
    return nil, status
  end
  local s0, _, b, c, d = string.unpack('<i4I4I4I4I4', results, 1)
  local s1, signature = string.unpack('<i4I4', results, 21)
  if not nt.NT_SUCCESS(s0) then
    ksi.trace('CPUID of processor 0:0 failed: 0x%x', s0)
    return nil, s0
  end
  if not nt.NT_SUCCESS(s1) then
    ksi.trace('CPUID of processor 0:0 failed: 0x%x', s1)
    return nil, s1
  end
  local family = (signature >> 8) & 0xf
  local model = (signature >> 4) & 0xf
  if family == 0xf then
    family = family + ((signature >> 20) & 0xff)
  end
  if family == 6 or family >= 0xf then
    model = model | (((signature >> 16) & 0xf) << 4)
  end
  local models = MODELS[family]
  local intel = string.pack('<I4I4I4', b, d, c) == 'GenuineIntel'
  local row = intel and models ~= nil and models[model] or false
  if not row then
    ksi.trace('family 0x%x model 0x%x not listed', family, model)
  end
  if family == 6 and LAST_6[model] then
    kept.last = LAST_6[model]
  elseif row == A then
    kept.last = LAST_NONE
  else
    kept.last = LAST
  end
  kept.cpu = row
  return row
end

local function read_mailbox(group, number)
  local results, failed = ksi.hw.msr_read(string.pack('<I2I2I4', group, number, MSR_OC_MAILBOX))
  if not results then
    return nil, failed
  end
  local status, _, value = string.unpack('<i4I4I8', results)
  if not nt.NT_SUCCESS(status) then
    return nil, status
  end
  return value
end

-- The mailbox polled until run/busy is clear: its value, or nil and a status.
local function idle(group, number)
  for _ = 1, POLLS_MAX do
    local value, failed = read_mailbox(group, number)
    if not value then
      return nil, failed
    end
    if value & RUN_BUSY == 0 then
      return value
    end
    ksi.stall(POLL_US)
  end
  return nil, nt.STATUS_IO_TIMEOUT
end

-- One command with its two parameters on a processor: a status, the
-- completion code, the data, and whether the mailbox replied (a completion
-- code is a reply).
local function exchange(group, number, command, first, second)
  local value, failed = idle(group, number)
  if not value then
    ksi.trace('command 0x%x: the mailbox is not idle: 0x%x', command, failed)
    if failed == nt.STATUS_IO_TIMEOUT then
      return nt.STATUS_DEVICE_BUSY, 0, 0, false
    end
    return failed, 0, 0, false
  end
  local word = RUN_BUSY | (second << 48) | (first << 40) | (command << 32)
  local results
  results, failed = ksi.hw.msr_write(string.pack('<I2I2I4I8', group, number, MSR_OC_MAILBOX, word))
  if not results then
    return failed, 0, 0, false
  end
  local status = string.unpack('<i4', results)
  if not nt.NT_SUCCESS(status) then
    ksi.trace('command 0x%x was not written: 0x%x', command, status)
    return status, 0, 0, false
  end
  value, failed = idle(group, number)
  if not value then
    ksi.trace('command 0x%x: no reply: 0x%x', command, failed)
    return failed, 0, 0, false
  end
  local code = (value >> 32) & 0xff
  if code ~= 0 then
    ksi.trace('command 0x%x: completion code 0x%x', command, code)
    return nt.STATUS_UNSUCCESSFUL, code, 0, true
  end
  return nt.STATUS_SUCCESS, 0, value & 0xffffffff, true
end

-- One exchange with the first parameter, its record appended to output under
-- the plane; whether the mailbox replied, the status and the data.
local function record(output, command, first, plane)
  local status, code, data, replied = exchange(0, 0, command, first, 0)
  output[#output + 1] = string.pack('<I1I1I1I1i4I4I4', command, plane, 0, 0, status, code, data)
  return replied, status, data
end

-- Returns a record <I1I1I1I1i4I4I4> (command, plane, point, 0, status,
-- completion code, data) for each exchange, in the order sent: for each plane
-- of the row, lowest first, the capabilities command, then the read command
-- whatever the first answered, then, where the row has points and the read
-- command succeeded on a plane up to 7, the read command with points 1 to 15
-- under each point, the first completion code ending them unrecorded; then,
-- where the row has regulator fields, the regulators command (plane 0) and,
-- when it succeeded, the current limit command for each field, under the
-- field's plane; then each command the model asks last, under plane 0. An
-- exchange that ends without a reply is the last one.
function read(input)
  if #input ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  if not ksi.hw.cpuid or not ksi.hw.msr_read or not ksi.hw.msr_write then
    ksi.trace('no CPUID or MSR functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  local row, failed = cpu_listed()
  if row == nil then
    return failed
  end
  if not row then
    return nt.STATUS_NOT_SUPPORTED
  end
  local lock <close>, lockFailed = ksi.lock('mailbox')
  if not lock then
    ksi.trace('the mailbox lock was not taken: 0x%x', lockFailed)
    return lockFailed
  end
  local output = {}
  for _, plane in ipairs(row.planes) do
    if not record(output, COMMAND_CAPABILITIES, plane, plane) then
      return nt.STATUS_SUCCESS, table.concat(output)
    end
    local replied, status = record(output, COMMAND_READ, plane, plane)
    if not replied then
      return nt.STATUS_SUCCESS, table.concat(output)
    end
    if row.points and plane <= POINT_PLANE_MAX and status == nt.STATUS_SUCCESS then
      for point = 1, POINTS_MAX do
        local pointStatus, code, data, pointReplied = exchange(0, 0, COMMAND_READ, plane, point)
        if pointReplied and pointStatus ~= nt.STATUS_SUCCESS then
          break
        end
        output[#output + 1] =
          string.pack('<I1I1I1I1i4I4I4', COMMAND_READ, plane, point, 0, pointStatus, code, data)
        if not pointReplied then
          return nt.STATUS_SUCCESS, table.concat(output)
        end
      end
    end
  end
  if row.limits then
    local replied, status, regulators = record(output, COMMAND_REGULATORS, 0, 0)
    if not replied then
      return nt.STATUS_SUCCESS, table.concat(output)
    end
    if status == nt.STATUS_SUCCESS then
      for _, field in ipairs(row.limits) do
        local address = (regulators >> field[1]) & 0xf
        if not record(output, COMMAND_CURRENT_LIMIT, address, field[2]) then
          return nt.STATUS_SUCCESS, table.concat(output)
        end
      end
    end
  end
  for _, command in ipairs(kept.last) do
    if not record(output, command, 0, 0) then
      break
    end
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- Returns a record <I1I1I1I1i4I4I4> (command 1Ch, plane 0, point 0, 0, status,
-- completion code, data) for each processor of the input, 1 to 32 <I2I2>
-- (group, number), in order: the favoured core command sent on that
-- processor. An exchange that ends without a reply is the last one.
function favored(input)
  if #input == 0 or #input > FAVORED_MAX * 4 or #input % 4 ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  if not ksi.hw.cpuid or not ksi.hw.msr_read or not ksi.hw.msr_write then
    ksi.trace('no CPUID or MSR functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  local row, failed = cpu_listed()
  if row == nil then
    return failed
  end
  if not row or row == A then
    return nt.STATUS_NOT_SUPPORTED
  end
  local lock <close>, lockFailed = ksi.lock('mailbox')
  if not lock then
    ksi.trace('the mailbox lock was not taken: 0x%x', lockFailed)
    return lockFailed
  end
  local output = {}
  for at = 1, #input, 4 do
    local group, number = string.unpack('<I2I2', input, at)
    local status, code, data, replied = exchange(group, number, COMMAND_FAVORED, 0, 0)
    output[#output + 1] =
      string.pack('<I1I1I1I1i4I4I4', COMMAND_FAVORED, 0, 0, 0, status, code, data)
    if not replied then
      break
    end
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end
