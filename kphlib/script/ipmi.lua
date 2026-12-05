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
-- Carries IPMI requests to the BMC's KCS interface at the I/O ports of the
-- first SMBIOS IPMI device record (type 38) of KCS type. The routine request
-- writes that record's command and data ports, for the eight requests of
-- REQUESTS only (Get Device ID; the SDR repository's info, reserve and get;
-- the device SDRs' info, reserve and get; Get Sensor Reading), and only on a
-- machine with no ACPI IPMI device (IPI0001). The routine identify reads the
-- status port only.
--

local nt = require('nt')

local KCS = 1
local OBF = 0x01
local IBF = 0x02
local STATE = 0xc0
local STATE_IDLE = 0x00
local STATE_READ = 0x40
local STATE_WRITE = 0x80
local WRITE_START = 0x61
local WRITE_END = 0x62
local READ_BYTE = 0x68
local FLOATING = 0xff
local ANSWER_MAX = 80
local LIMIT_MS = 500
local WAIT_US = 50
local WAIT_SPINS = 88
local LUN_MAX = 3
local PORT_LIMIT = 0x10000
local SPACINGS = { [0] = 1, 4, 16 }

-- By NetFn, then command: the data length of each request carried.
local REQUESTS = {
  [0x06] = { [0x01] = 0 },
  [0x0a] = { [0x20] = 0, [0x22] = 0, [0x23] = 6 },
  [0x04] = { [0x20] = 0, [0x21] = 6, [0x22] = 0, [0x2d] = 1 },
}

local kept = {}

-- The data port and the spacing to the command/status port of the first
-- SMBIOS type 38 structure of KCS type with an I/O base below 10000h; nil when
-- there is none or the table cannot be read.
local function kcs_record()
  local smbios, failed = ksi.hw.firmware_table('RSMB', 0)
  if not smbios then
    ksi.trace('SMBIOS not read: 0x%08x', failed)
    return nil
  end
  if #smbios < 8 then
    return nil
  end
  local last = math.min(#smbios, 8 + string.unpack('<I4', smbios, 5))
  local at = 9
  while at + 3 <= last do
    local kind, length = string.byte(smbios, at, at + 1)
    if length < 4 or at + length - 1 > last then
      return nil
    end
    local ends = string.find(smbios, '\0\0', at + length, true)
    if not ends or ends + 1 > last then
      return nil
    end
    if kind == 38 and length >= 0x10 and string.byte(smbios, at + 4) == KCS then
      local base = string.unpack('<i8', smbios, at + 8)
      if base > 0 and base < PORT_LIMIT and base & 1 == 1 then
        if length < 0x12 then
          return base & 0xfffe, 1
        end
        local modifier = string.byte(smbios, at + 0x10)
        local spacing = SPACINGS[modifier >> 6]
        if not spacing then
          ksi.trace('register spacing %d', modifier >> 6)
          return nil
        end
        return (base & 0xfffe) | ((modifier >> 4) & 1), spacing
      end
    end
    if kind == 127 then
      return nil
    end
    at = ends + 2
  end
  return nil
end

-- The KCS ports, found once and kept; nil on a machine with an ACPI IPMI
-- device, without a usable record, or where the status port floats.
local function interface()
  if kept.ports ~= nil then
    return kept.ports or nil
  end
  kept.ports = false
  if
    not ksi.hw.firmware_table
    or not ksi.hw.port_read
    or not ksi.hw.port_write
    or not ksi.hw.devices
    or not ksi.hw.device_property_data
  then
    ksi.trace('no firmware table, port or device functions')
    return nil
  end
  local device, missing = nt.acpi.find('IPI0001')
  if device then
    device:release()
    ksi.trace('an ACPI IPMI device is present')
    return nil
  end
  if missing ~= nt.STATUS_NOT_FOUND then
    ksi.trace('ACPI devices not listed: 0x%08x', missing)
    return nil
  end
  local data, spacing = kcs_record()
  if not data then
    ksi.trace('no KCS record')
    return nil
  end
  local command = data + spacing
  if command >= PORT_LIMIT then
    return nil
  end
  if ksi.hw.port_read(command, 1) == FLOATING then
    ksi.trace('KCS status at 0x%04x reads 0xff', command)
    return nil
  end
  kept.ports = { data = data, command = command }
  return kept.ports
end

-- The status once masked it is want: spins, then sleeps, until the limit; nil
-- past it.
local function wait(ports, limit, mask, want)
  local round = 0
  while true do
    local status = ksi.hw.port_read(ports.command, 1)
    if (status & mask) == want then
      return status
    end
    if ksi.time() >= limit then
      ksi.trace('KCS status 0x%02x, waiting for 0x%02x under 0x%02x', status, want, mask)
      return nil
    end
    if round < WAIT_SPINS then
      ksi.stall(WAIT_US)
    else
      ksi.sleep(1)
    end
    round = round + 1
  end
end

-- After a write: input taken, still in the write state, output cleared.
local function written(ports, limit)
  local status = wait(ports, limit, IBF, 0)
  if not status or (status & STATE) ~= STATE_WRITE then
    return false
  end
  if (status & OBF) ~= 0 then
    ksi.hw.port_read(ports.data, 1)
  end
  return true
end

-- The KCS write and read transfers of one message; the answer, or nil.
local function exchange(ports, message)
  local limit = ksi.time() + LIMIT_MS * 10000
  local status = wait(ports, limit, IBF, 0)
  if not status then
    return nil
  end
  if (status & OBF) ~= 0 then
    ksi.hw.port_read(ports.data, 1)
  end
  ksi.hw.port_write(ports.command, 1, WRITE_START)
  if not written(ports, limit) then
    return nil
  end
  for i = 1, #message - 1 do
    ksi.hw.port_write(ports.data, 1, string.byte(message, i))
    if not written(ports, limit) then
      return nil
    end
  end
  ksi.hw.port_write(ports.command, 1, WRITE_END)
  if not written(ports, limit) then
    return nil
  end
  ksi.hw.port_write(ports.data, 1, string.byte(message, #message))
  status = wait(ports, limit, IBF, 0)
  if not status then
    return nil
  end
  local answer = {}
  while (status & STATE) == STATE_READ do
    if not wait(ports, limit, OBF, OBF) then
      return nil
    end
    answer[#answer + 1] = string.char(ksi.hw.port_read(ports.data, 1))
    if #answer > ANSWER_MAX then
      ksi.trace('answer longer than %d bytes', ANSWER_MAX)
      return nil
    end
    ksi.hw.port_write(ports.data, 1, READ_BYTE)
    status = wait(ports, limit, IBF, 0)
    if not status then
      return nil
    end
  end
  if (status & STATE) ~= STATE_IDLE then
    ksi.trace('KCS state 0x%02x after the read', status)
    return nil
  end
  if not wait(ports, limit, OBF, OBF) then
    return nil
  end
  ksi.hw.port_read(ports.data, 1)
  return table.concat(answer)
end

-- Input: none. Output: the data port and the command/status port.
function identify(input)
  if #input ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local ports = interface()
  if not ports then
    return nt.STATUS_NOT_SUPPORTED
  end
  return nt.STATUS_SUCCESS, string.pack('<I2I2', ports.data, ports.command)
end

-- Input: NetFn, LUN, command, data length, then the data. Output: the
-- completion code, then the answer's data.
function request(input)
  if #input < 4 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local netfn, lun, command, length = string.unpack('<BBBB', input)
  local commands = REQUESTS[netfn]
  if not commands or commands[command] ~= length or #input ~= 4 + length or lun > LUN_MAX then
    ksi.trace('request %02x %02x of %d bytes at LUN %d refused', netfn, command, length, lun)
    return nt.STATUS_INVALID_PARAMETER
  end
  local ports = interface()
  if not ports then
    return nt.STATUS_NOT_SUPPORTED
  end
  local lock <close>, failed = ksi.lock('ipmi')
  if not lock then
    ksi.trace('the ipmi lock was not taken: 0x%08x', failed)
    return failed
  end
  local message = string.char((netfn << 2) | lun, command) .. string.sub(input, 5)
  local answer = exchange(ports, message)
  if not answer then
    return nt.STATUS_IO_DEVICE_ERROR
  end
  if
    #answer < 3
    or string.byte(answer, 1) ~= (((netfn | 1) << 2) | lun)
    or string.byte(answer, 2) ~= command
  then
    ksi.trace('an answer of %d bytes to another request', #answer)
    return nt.STATUS_IO_DEVICE_ERROR
  end
  return nt.STATUS_SUCCESS, string.sub(answer, 3)
end
