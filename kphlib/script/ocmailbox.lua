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
-- [47:40], after the mailbox is idle, then the reply once it is idle again.
-- Only those two commands are ever written, with data 0.
--

local nt = require('nt')

local MSR_OC_MAILBOX = 0x150
local RUN_BUSY = 1 << 63
local COMMAND_CAPABILITIES = 0x01
local COMMAND_READ = 0x10
local POLLS_MAX = 100
local POLL_US = 10

-- The planes asked, by index; the rows below are named by group.
local A = { planes = { 0, 1, 2, 3, 4, 5 } }
local B = { planes = { 0, 1, 2, 3, 4 } }
local C = { planes = { 0, 1, 2, 3, 4, 5 } }
local D = { planes = { 0, 2, 4, 5, 6, 7, 8, 9, 10 } }
local E = { planes = { 0, 1, 2, 3, 4, 6, 7, 8 } }
local F = { planes = { 0, 2, 4, 7, 8, 9 } }
local G = { planes = { 0, 1, 2, 6, 7, 8 } }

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
    [0x4e] = B,
    [0x5e] = B,
    [0x55] = B,
    [0x8e] = B,
    [0x9e] = B,
    [0xa5] = B,
    [0xa6] = B,
    [0x66] = B,
    [0x67] = B,
    [0x6a] = B,
    [0x6c] = B,
    [0x7d] = B,
    [0x7e] = B,
    [0x9d] = B,
    [0xa7] = B,
    [0xa8] = B,
    [0x8c] = B,
    [0x8d] = B,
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
    [0x1] = G,
    [0x3] = G,
    [0x6] = G,
    [0x7] = G,
    [0x9] = G,
    [0xa] = G,
  },
  [0x13] = {
    [0x1] = F,
    [0x8] = G,
  },
}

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
  kept.cpu = row
  return row
end

local function read_mailbox()
  local results, failed = ksi.hw.msr_read(string.pack('<I2I2I4', 0, 0, MSR_OC_MAILBOX))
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
local function idle()
  for _ = 1, POLLS_MAX do
    local value, failed = read_mailbox()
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

-- One command with its two parameters: a status, the completion code, the
-- data, and whether the mailbox replied (a completion code is a reply).
local function exchange(command, first, second)
  local value, failed = idle()
  if not value then
    ksi.trace('command 0x%x: the mailbox is not idle: 0x%x', command, failed)
    if failed == nt.STATUS_IO_TIMEOUT then
      return nt.STATUS_DEVICE_BUSY, 0, 0, false
    end
    return failed, 0, 0, false
  end
  local word = RUN_BUSY | (second << 48) | (first << 40) | (command << 32)
  local results
  results, failed = ksi.hw.msr_write(string.pack('<I2I2I4I8', 0, 0, MSR_OC_MAILBOX, word))
  if not results then
    return failed, 0, 0, false
  end
  local status = string.unpack('<i4', results)
  if not nt.NT_SUCCESS(status) then
    ksi.trace('command 0x%x was not written: 0x%x', command, status)
    return status, 0, 0, false
  end
  value, failed = idle()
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

-- One exchange for the plane, its record appended to output; true when the
-- mailbox replied.
local function record(output, command, plane)
  local status, code, data, replied = exchange(command, plane, 0)
  output[#output + 1] = string.pack('<I1I1I1I1i4I4I4', command, plane, 0, 0, status, code, data)
  return replied
end

-- Returns a record <I1I1I1I1i4I4I4> (command, plane, point, 0, status,
-- completion code, data) for each exchange, in the order sent: for each plane
-- of the row, lowest first, the capabilities command, then the read command
-- whatever the first answered. An exchange that ends without a reply is the
-- last one.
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
    if not record(output, COMMAND_CAPABILITIES, plane) then
      break
    end
    if not record(output, COMMAND_READ, plane) then
      break
    end
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end
