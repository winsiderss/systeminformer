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
-- Reads replies of the Intel PCU mailbox (MSR 607h interface, 608h data) on
-- processor 0:0 of the client parts below: for each command asked, once the
-- mailbox is idle, the data word written and read back, the command with
-- run/busy [31], and the reply once it is idle again. Only the commands below
-- are ever written, each with data 0; and command 04h, which reads one
-- register of the SVID regulator at address 0, with data 70h | register << 16
-- for a register of SVID_REGISTERS.
--

local nt = require('nt')

local MSR_INTERFACE = 0x607
local MSR_DATA = 0x608
local RUN_BUSY = 1 << 31
local POLLS_MAX = 100
local POLL_US = 10
local COMMANDS = { [0] = 0x2e, 0x12e, 0x22e, 0x19 }
local SVID_COMMAND = 0x04
local SVID_GET_REGISTER = 0x70
local SVID_REGISTERS_MAX = 10
local SVID_REGISTERS = {
  [0x00] = true,
  [0x05] = true,
  [0x06] = true,
  [0x0d] = true,
  [0x0e] = true,
  [0x15] = true,
  [0x16] = true,
  [0x17] = true,
  [0x21] = true,
  [0x50] = true,
}

-- By family, then model.
local MODELS = {
  [6] = {
    [0x4e] = true,
    [0x5e] = true,
    [0x8e] = true,
    [0x9e] = true,
    [0xa5] = true,
    [0xa6] = true,
    [0x66] = true,
    [0x67] = true,
    [0x7d] = true,
    [0x7e] = true,
    [0xa7] = true,
    [0xa8] = true,
    [0x8c] = true,
    [0x8d] = true,
    [0x97] = true,
    [0x9a] = true,
    [0xbe] = true,
    [0xb7] = true,
    [0xbf] = true,
    [0xba] = true,
    [0xd7] = true,
    [0xaa] = true,
    [0xac] = true,
    [0xb5] = true,
    [0xc5] = true,
    [0xc6] = true,
    [0xca] = true,
    [0xbc] = true,
    [0xbd] = true,
    [0xcc] = true,
    [0xe5] = true,
    [0xd5] = true,
  },
  [0x12] = {
    [0x1] = true,
    [0x3] = true,
    [0x6] = true,
    [0xa] = true,
    [0x9] = true,
    [0x7] = true,
  },
}

local kept = {}

-- True when processor 0:0 is an Intel model listed above; nil and a status
-- when CPUID failed.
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
  local listed = string.pack('<I4I4I4', b, d, c) == 'GenuineIntel'
    and models ~= nil
    and models[model] == true
  if not listed then
    ksi.trace('family 0x%x model 0x%x not listed', family, model)
  end
  kept.cpu = listed
  return listed
end

local function msr_read(index)
  local results, failed = ksi.hw.msr_read(string.pack('<I2I2I4', 0, 0, index))
  if not results then
    return nil, failed
  end
  local status, _, value = string.unpack('<i4I4I8', results)
  if not nt.NT_SUCCESS(status) then
    return nil, status
  end
  return value
end

local function msr_write(index, value)
  local results, failed = ksi.hw.msr_write(string.pack('<I2I2I4I8', 0, 0, index, value))
  if not results then
    return failed
  end
  return (string.unpack('<i4', results))
end

-- The interface register polled until run/busy is clear: its value, or nil
-- and a status.
local function idle()
  for _ = 1, POLLS_MAX do
    local value, failed = msr_read(MSR_INTERFACE)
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

-- One command with its data word: a status, the completion code and the data.
local function exchange(command, word)
  local value, failed = idle()
  if not value then
    ksi.trace('command 0x%x: the mailbox is not idle: 0x%x', command, failed)
    if failed == nt.STATUS_IO_TIMEOUT then
      return nt.STATUS_DEVICE_BUSY, 0, 0
    end
    return failed, 0, 0
  end
  local status = msr_write(MSR_DATA, word)
  if not nt.NT_SUCCESS(status) then
    return status, 0, 0
  end
  local data
  data, failed = msr_read(MSR_DATA)
  if not data then
    return failed, 0, 0
  end
  if data & 0xffffffff ~= word then
    ksi.trace('command 0x%x: the data register reads 0x%x', command, data)
    return nt.STATUS_DEVICE_NOT_READY, 0, 0
  end
  status = msr_write(MSR_INTERFACE, RUN_BUSY | command)
  if not nt.NT_SUCCESS(status) then
    ksi.trace('command 0x%x was not written: 0x%x', command, status)
    return status, 0, 0
  end
  value, failed = idle()
  if not value then
    ksi.trace('command 0x%x: no reply: 0x%x', command, failed)
    return failed, 0, 0
  end
  local code = value & 0xff
  if code ~= 0 then
    ksi.trace('command 0x%x: completion code 0x%x', command, code)
    return nt.STATUS_UNSUCCESSFUL, code, 0
  end
  data, failed = msr_read(MSR_DATA)
  if not data then
    return failed, 0, 0
  end
  return nt.STATUS_SUCCESS, 0, data & 0xffffffff
end

-- Input <I4 mask of COMMANDS indices; output <i4I4I4 status, completion code,
-- data per index set, lowest first. After a mailbox found busy or a reply that
-- did not come, the rest answer STATUS_DEVICE_BUSY untouched.
function read(input)
  if #input ~= 4 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local mask = string.unpack('<I4', input)
  if mask == 0 or mask >> (#COMMANDS + 1) ~= 0 then
    ksi.trace('mask 0x%x', mask)
    return nt.STATUS_INVALID_PARAMETER
  end
  if not ksi.hw.cpuid or not ksi.hw.msr_read or not ksi.hw.msr_write then
    ksi.trace('no CPUID or MSR functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  local listed, failed = cpu_listed()
  if listed == nil then
    return failed
  end
  if not listed then
    return nt.STATUS_NOT_SUPPORTED
  end
  local lock <close>, lockFailed = ksi.lock('mailbox')
  if not lock then
    ksi.trace('the mailbox lock was not taken: 0x%x', lockFailed)
    return lockFailed
  end
  local output = {}
  local stopped = false
  for i = 0, #COMMANDS do
    if mask & (1 << i) ~= 0 then
      local status, code, data = nt.STATUS_DEVICE_BUSY, 0, 0
      if not stopped then
        status, code, data = exchange(COMMANDS[i], 0)
        stopped = status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_IO_TIMEOUT
      end
      output[#output + 1] = string.pack('<i4I4I4', status, code, data)
    end
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- Input 1 to SVID_REGISTERS_MAX bytes, each a register of SVID_REGISTERS;
-- output <i4I4I4 status, completion code, reply per register, in input order.
-- After a mailbox found busy or a reply that did not come, the rest answer
-- STATUS_DEVICE_BUSY untouched.
function svid(input)
  if #input < 1 or #input > SVID_REGISTERS_MAX then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  for i = 1, #input do
    local register = string.byte(input, i)
    if not SVID_REGISTERS[register] then
      ksi.trace('register 0x%x', register)
      return nt.STATUS_INVALID_PARAMETER
    end
  end
  if not ksi.hw.cpuid or not ksi.hw.msr_read or not ksi.hw.msr_write then
    ksi.trace('no CPUID or MSR functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  local listed, failed = cpu_listed()
  if listed == nil then
    return failed
  end
  if not listed then
    return nt.STATUS_NOT_SUPPORTED
  end
  local lock <close>, lockFailed = ksi.lock('mailbox')
  if not lock then
    ksi.trace('the mailbox lock was not taken: 0x%x', lockFailed)
    return lockFailed
  end
  local output = {}
  local stopped = false
  for i = 1, #input do
    local status, code, data = nt.STATUS_DEVICE_BUSY, 0, 0
    if not stopped then
      local word = SVID_GET_REGISTER | (string.byte(input, i) << 16)
      status, code, data = exchange(SVID_COMMAND, word)
      stopped = status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_IO_TIMEOUT
    end
    output[#output + 1] = string.pack('<i4I4I4', status, code, data)
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end
