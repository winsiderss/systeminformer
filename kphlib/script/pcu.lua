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
-- for a register of SVID_REGISTERS or 2Ah. The routine server writes the data
-- (8Ch) and interface (90h) registers of a server package's power control
-- unit function: command 04h only, to an address of the model's row, with
-- data 07h | register << 16 for a register of SVID_REGISTERS or 2Ah.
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
local SVID_SERVER_GET_REGISTER = 0x07
local SVID_SERVER_SLEW = 0x2a
local SVID_ADDRESS_MAX = 31
local INTEL = 0x8086
local PCU_DEVICE = 30
local PCU_FUNCTION = 1
local MSR_REGISTERS = { interface = MSR_INTERFACE, data = MSR_DATA }
local PCU_REGISTERS = { interface = 0x90, data = 0x8c }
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

-- By family 6 model, the server parts: the power control unit's device ID,
-- the MSR with the package's buses and its valid bit, the regulator addresses.
local SERVERS = {
  [0x55] = { id = 0x2081, msr = 0x300, valid = 63, addresses = { 0, 1, 16, 18 } },
  [0x3f] = { id = 0x2f99, msr = 0x300, valid = 31, addresses = { 0 } },
  [0x4f] = { id = 0x6f99, msr = 0x300, valid = 31, addresses = { 0 } },
  [0x6a] = { id = 0x3459, msr = 0x128, addresses = { 0, 1, 16, 18 } },
  [0x8f] = { id = 0x3259, msr = 0x128, addresses = { 0, 16 } },
  [0xcf] = { id = 0x3259, msr = 0x128, addresses = { 0, 16 } },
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
  kept.server = string.pack('<I4I4I4', b, d, c) == 'GenuineIntel' and family == 6 and SERVERS[model]
    or false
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

-- The mailbox of processor 0:0: MSR 607h and 608h.
local MSR_TRANSPORT = {
  read = function(which)
    return msr_read(MSR_REGISTERS[which])
  end,
  write = function(which, value)
    return msr_write(MSR_REGISTERS[which], value)
  end,
}

-- The mailbox of a power control unit function: configuration 90h and 8Ch.
local function pci_transport(device)
  return {
    read = function(which)
      local value, failed = ksi.hw.pci_read(device, PCU_REGISTERS[which], 4)
      if not value then
        return nil, nt.pci.refused(device, failed)
      end
      return value
    end,
    write = function(which, value)
      local written, failed = ksi.hw.pci_write(device, PCU_REGISTERS[which], 4, value)
      if not written then
        return nt.pci.refused(device, failed)
      end
      return nt.STATUS_SUCCESS
    end,
  }
end

-- The interface register polled until run/busy is clear: its value, or nil
-- and a status.
local function idle(transport)
  for _ = 1, POLLS_MAX do
    local value, failed = transport.read('interface')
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
local function exchange(transport, command, word)
  local value, failed = idle(transport)
  if not value then
    ksi.trace('command 0x%x: the mailbox is not idle: 0x%x', command, failed)
    if failed == nt.STATUS_IO_TIMEOUT then
      return nt.STATUS_DEVICE_BUSY, 0, 0
    end
    return failed, 0, 0
  end
  local status = transport.write('data', word)
  if not nt.NT_SUCCESS(status) then
    return status, 0, 0
  end
  local data
  data, failed = transport.read('data')
  if not data then
    return failed, 0, 0
  end
  if data & 0xffffffff ~= word then
    ksi.trace('command 0x%x: the data register reads 0x%x', command, data)
    return nt.STATUS_DEVICE_NOT_READY, 0, 0
  end
  status = transport.write('interface', RUN_BUSY | command)
  if not nt.NT_SUCCESS(status) then
    ksi.trace('command 0x%x was not written: 0x%x', command, status)
    return status, 0, 0
  end
  value, failed = idle(transport)
  if not value then
    ksi.trace('command 0x%x: no reply: 0x%x', command, failed)
    return failed, 0, 0
  end
  local code = value & 0xff
  if code ~= 0 then
    ksi.trace('command 0x%x: completion code 0x%x', command, code)
    return nt.STATUS_UNSUCCESSFUL, code, 0
  end
  data, failed = transport.read('data')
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
        status, code, data = exchange(MSR_TRANSPORT, COMMANDS[i], 0)
        stopped = status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_IO_TIMEOUT
      end
      output[#output + 1] = string.pack('<i4I4I4', status, code, data)
    end
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- Input 1 to SVID_REGISTERS_MAX bytes, each a register of SVID_REGISTERS or
-- 2Ah; output <i4I4I4 status, completion code, reply per register, in input
-- order.
-- After a mailbox found busy or a reply that did not come, the rest answer
-- STATUS_DEVICE_BUSY untouched.
function svid(input)
  if #input < 1 or #input > SVID_REGISTERS_MAX then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  for i = 1, #input do
    local register = string.byte(input, i)
    if not SVID_REGISTERS[register] and register ~= SVID_SERVER_SLEW then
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
      status, code, data = exchange(MSR_TRANSPORT, SVID_COMMAND, word)
      stopped = status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_IO_TIMEOUT
    end
    output[#output + 1] = string.pack('<i4I4I4', status, code, data)
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- The header bytes a function is identified by.
local function header_key(header)
  return string.sub(header, 1, 4) .. string.sub(header, 9, 12) .. string.sub(header, 15, 15)
end

-- The power control unit function of the package of a processor: the bus in
-- byte 1 of the row's MSR read on that processor, valid by the row's bit, then
-- the function at device 30 function 1 there, which must be the row's.
-- Outside volatile mode both are kept by processor and the function's header
-- checked at each call. Returns the function and whether it is kept, or nil
-- and a status.
local function server_function(row, group, number)
  local key = (group << 16) | number
  kept.servers = kept.servers or {}
  local k = kept.servers[key]
  if k then
    local header = ksi.hw.pci_read_block(k.device, 0, 16)
    if header and header_key(header) == k.key then
      return k.device, true
    end
    ksi.trace('the function kept for %d:%d changed', group, number)
    kept.servers[key] = nil
    k.device:release()
  end
  local results, failed = ksi.hw.msr_read(string.pack('<I2I2I4', group, number, row.msr))
  if not results then
    return nil, failed
  end
  local status, _, value = string.unpack('<i4I4I8', results)
  if not nt.NT_SUCCESS(status) then
    ksi.trace('MSR 0x%x of %d:%d not read: 0x%x', row.msr, group, number, status)
    return nil, status
  end
  if row.valid and (value >> row.valid) & 1 == 0 then
    ksi.trace('MSR 0x%x of %d:%d is not valid: 0x%x', row.msr, group, number, value)
    return nil, nt.STATUS_NOT_SUPPORTED
  end
  local bus = (value >> 8) & 0xff
  local device, openFailed = nt.pci.open(0, bus, PCU_DEVICE, PCU_FUNCTION)
  if not device then
    ksi.trace('no power control unit on bus 0x%x: 0x%x', bus, openFailed)
    if openFailed == nt.STATUS_NOT_FOUND then
      return nil, nt.STATUS_NOT_SUPPORTED
    end
    return nil, openFailed
  end
  local header, readFailed = ksi.hw.pci_read_block(device, 0, 16)
  if not header then
    ksi.trace('configuration header on bus 0x%x not read: 0x%x', bus, readFailed)
    local refused = nt.pci.refused(device, readFailed)
    device:release()
    return nil, refused
  end
  local vendor, id = string.unpack('<I2I2', header, 1)
  if vendor ~= INTEL or id ~= row.id then
    ksi.trace('PCI %04x:%04x on bus 0x%x', vendor, id, bus)
    device:release()
    return nil, nt.STATUS_NOT_SUPPORTED
  end
  if ksi.volatile then
    return device, false
  end
  kept.servers[key] = { device = device, key = header_key(header) }
  return device, true
end

-- Input <I2I2 the group and number of a processor of the package, then per
-- regulator one byte its address, one byte a count of 1 to SVID_REGISTERS_MAX
-- and that many bytes, each a register of SVID_REGISTERS or 2Ah; a regulator
-- is given once. Output as svid's, one regulator's replies after another's,
-- through the package's power control unit function.
function server(input)
  local asked = 0
  local at = 5
  repeat
    local address, count = string.byte(input, at, at + 1)
    if not count or count < 1 or count > SVID_REGISTERS_MAX or at + 1 + count > #input then
      ksi.trace('input of %d bytes', #input)
      return nt.STATUS_INVALID_PARAMETER
    end
    if address > SVID_ADDRESS_MAX or asked & (1 << address) ~= 0 then
      ksi.trace('address %d', address)
      return nt.STATUS_INVALID_PARAMETER
    end
    asked = asked | (1 << address)
    for i = at + 2, at + 1 + count do
      local register = string.byte(input, i)
      if not SVID_REGISTERS[register] and register ~= SVID_SERVER_SLEW then
        ksi.trace('register 0x%x', register)
        return nt.STATUS_INVALID_PARAMETER
      end
    end
    at = at + 2 + count
  until at > #input
  local group, number = string.unpack('<I2I2', input)
  if
    not ksi.hw.cpuid
    or not ksi.hw.msr_read
    or not ksi.hw.pci_open
    or not ksi.hw.pci_read
    or not ksi.hw.pci_write
  then
    ksi.trace('no CPUID, MSR or PCI functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  local listed, failed = cpu_listed()
  if listed == nil then
    return failed
  end
  local row = kept.server
  if not row then
    return nt.STATUS_NOT_SUPPORTED
  end
  local present = 0
  for _, a in ipairs(row.addresses) do
    present = present | (1 << a)
  end
  if asked & ~present ~= 0 then
    ksi.trace('addresses 0x%x are not read on this model', asked & ~present)
    return nt.STATUS_NOT_SUPPORTED
  end
  local device, isKept = server_function(row, group, number)
  if not device then
    return isKept
  end
  local closer <close> = (not isKept) and device or nil
  local lock <close>, lockFailed = ksi.lock('mailbox')
  if not lock then
    ksi.trace('the mailbox lock was not taken: 0x%x', lockFailed)
    return lockFailed
  end
  local transport = pci_transport(device)
  local output = {}
  local stopped = false
  at = 5
  repeat
    local address, count = string.byte(input, at, at + 1)
    local command = SVID_COMMAND | (address << 8)
    for i = at + 2, at + 1 + count do
      local status, code, data = nt.STATUS_DEVICE_BUSY, 0, 0
      if not stopped then
        local word = SVID_SERVER_GET_REGISTER | (string.byte(input, i) << 16)
        status, code, data = exchange(transport, command, word)
        stopped = status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_IO_TIMEOUT
      end
      output[#output + 1] = string.pack('<i4I4I4', status, code, data)
    end
    at = at + 2 + count
  until at > #input
  return nt.STATUS_SUCCESS, table.concat(output)
end
