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
-- Reads the temperatures and fan speeds of the Lenovo ThinkStations below from
-- the sensor window their Nuvoton embedded controller's firmware publishes in
-- shared memory. The system is found by SMBIOS (system manufacturer LENOVO,
-- the baseboard product); the window's base is read from the controller's
-- shared memory device (LDN 0Fh, SHAW1-5) and the first window that holds
-- plausible readings is kept. ACPI reads the same window when FAAS bit 3 on
-- \WMI1 is set, so then, or when FAAS cannot be read, the window is busy.
--

local nt = require('nt')

local PORTS = { 0x2e, 0x4e }
local ENTER = 0x87
local EXIT = 0xaa
local LDN_SELECT = 0x07
local ID = 0x20
local LDN_SHM = 0x0f
local CHIPS = { [0x0113] = true, [0x0111] = true }
local SHAW = { 0xf4, 0xf8, 0xe0, 0xe4, 0xe8 }
local SHAW_BITS = 32
local PAGE = 0x1000
local WINDOW = 0x100
local FIRST = 0x24
local SPAN = 0x40
local TEMPS = { 0x24, 0x26, 0x28, 0x30, 0x32 }
local FANS = 0x50
local FANS_MAX = 10
local TEMP_MAX = 125
local FAN_MAX = 0x7fff
local NONE = 0xff
local FAN_NONE = 0xffff
local FIRMWARE = '\\WMI1'
local FIRMWARE_OWNS = 0x08
local MILLISECONDS = 500

-- The baseboard products by model number from 0: 0 the P3 Tower Gen 2, 1 the
-- P3 Tower.
local MODELS = { '106F', '1064' }

local kept = {}

-- The bytes of an SMBIOS string trimmed of spaces and tabs, with a to z made
-- upper case.
local function normalized(text)
  local first, last = 1, #text
  while first <= last and (string.byte(text, first) == 0x20 or string.byte(text, first) == 0x09) do
    first = first + 1
  end
  while last >= first and (string.byte(text, last) == 0x20 or string.byte(text, last) == 0x09) do
    last = last - 1
  end
  local bytes = {}
  for i = first, last do
    local b = string.byte(text, i)
    if b >= 0x61 and b <= 0x7a then
      b = b - 0x20
    end
    bytes[#bytes + 1] = string.char(b)
  end
  return table.concat(bytes)
end

-- The strings of the structure at at, whose formatted area ends at ends.
local function structure_strings(smbios, at, length, ends)
  local strings = {}
  local i = at + length
  while i < ends + 1 and string.byte(smbios, i) ~= 0 do
    local stop = string.find(smbios, '\0', i, true)
    strings[#strings + 1] = string.sub(smbios, i, stop - 1)
    i = stop + 1
  end
  return strings
end

-- The manufacturer of the first SMBIOS type 1 structure and the product of the
-- first type 2, each nil when the table has none; nil, nil and the status when
-- the table cannot be read.
local function identity_strings()
  local smbios, failed = ksi.hw.firmware_table('RSMB', 0)
  if not smbios then
    return nil, nil, failed
  end
  if #smbios < 8 then
    return nil
  end
  local last = math.min(#smbios, 8 + string.unpack('<I4', smbios, 5))
  local at = 9
  local manufacturer, product
  while at + 3 <= last and not (manufacturer and product) do
    local kind, length = string.byte(smbios, at, at + 1)
    if length < 4 or at + length - 1 > last then
      break
    end
    local ends = string.find(smbios, '\0\0', at + length, true)
    if not ends or ends > last then
      break
    end
    if kind == 1 and not manufacturer and length >= 5 then
      local strings = structure_strings(smbios, at, length, ends)
      manufacturer = strings[string.byte(smbios, at + 4)] or ''
    elseif kind == 2 and not product and length >= 6 then
      local strings = structure_strings(smbios, at, length, ends)
      product = strings[string.byte(smbios, at + 5)] or ''
    elseif kind == 127 then
      break
    end
    at = ends + 2
  end
  return manufacturer, product
end

-- The model of this workstation, its number from 0: from the table once in a
-- kept script, nil when there is none, or nil and the status when the table
-- cannot be read.
local function model()
  if kept.model ~= nil then
    return kept.model or nil
  end
  local manufacturer, product, unread = identity_strings()
  if unread then
    return nil, unread
  end
  local found = false
  if manufacturer and product and normalized(manufacturer) == 'LENOVO' then
    local board = normalized(product)
    for number, m in ipairs(MODELS) do
      if m == board then
        found = number - 1
      end
    end
  end
  if not ksi.volatile then
    kept.model = found
  end
  return found or nil
end

-- STATUS_SUCCESS when FAAS on the firmware's WMI device reads with bit 3
-- clear; STATUS_DEVICE_BUSY when it is set or cannot be read.
local function firmware_leaves_window()
  local device = nt.acpi.open(FIRMWARE)
  if not device then
    ksi.trace('no %s device', FIRMWARE)
    return nt.STATUS_DEVICE_BUSY
  end
  local output, failed = nt.acpi.eval(device, 'FAAS', MILLISECONDS)
  device:release()
  if not output then
    ksi.trace('FAAS not evaluated: 0x%x', failed)
    return nt.STATUS_DEVICE_BUSY
  end
  local length, count = string.unpack('<I4I4', output, 5)
  if count < 1 or length < 16 then
    ksi.trace('FAAS answered nothing')
    return nt.STATUS_DEVICE_BUSY
  end
  local kind, size = string.unpack('<I2I2', output, 13)
  if kind ~= 0 or (size ~= 4 and size ~= 8) or length < 16 + size then
    ksi.trace('FAAS is not an integer')
    return nt.STATUS_DEVICE_BUSY
  end
  local value = string.unpack(size == 4 and '<I4' or '<i8', output, 17)
  if value & FIRMWARE_OWNS ~= 0 then
    ksi.trace('FAAS 0x%x: the firmware reads the window', value)
    return nt.STATUS_DEVICE_BUSY
  end
  return nt.STATUS_SUCCESS
end

local function config_read(port, register)
  ksi.hw.port_write(port, 1, register)
  return ksi.hw.port_read(port + 1, 1)
end

-- The enabled SHAW bases of the controller at the first port with a chip the
-- table lists, in SHAW order; nil and STATUS_NOT_FOUND when there is none.
local function window_bases()
  local lock <close>, failed = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', failed)
    return nil, failed
  end
  for _, port in ipairs(PORTS) do
    ksi.hw.port_write(port, 1, ENTER)
    ksi.hw.port_write(port, 1, ENTER)
    local chip = (config_read(port, ID) << 8) | config_read(port, ID + 1)
    if CHIPS[chip] then
      ksi.hw.port_write(port, 1, LDN_SELECT)
      ksi.hw.port_write(port + 1, 1, LDN_SHM)
      local bases = {}
      for _, register in ipairs(SHAW) do
        local base = 0
        for b = 0, 3 do
          base = base | (config_read(port, register + b) << (b * 8))
        end
        if base ~= 0 and base ~= 0xffffffff then
          bases[#bases + 1] = base
        end
      end
      ksi.hw.port_write(port, 1, EXIT)
      return bases
    end
    ksi.hw.port_write(port, 1, EXIT)
    ksi.trace('chip 0x%04x at 0x%x', chip, port)
  end
  return nil, nt.STATUS_NOT_FOUND
end

-- Whether the window's bytes from FIRST hold a temperature that isn't NONE and
-- is TEMP_MAX or less, and a fan from 1 to FAN_MAX RPM.
local function plausible(bytes)
  local temperature, fan = false, false
  for _, at in ipairs(TEMPS) do
    local t = string.byte(bytes, at - FIRST + 1)
    if t ~= NONE and t <= TEMP_MAX then
      temperature = true
    end
  end
  for i = 0, FANS_MAX - 1 do
    local rpm = string.unpack('>I2', bytes, FANS - FIRST + 1 + i * 2)
    if rpm >= 1 and rpm <= FAN_MAX then
      fan = true
    end
  end
  return temperature and fan
end

-- The mapping of the first enabled window with plausible readings, and its
-- bytes from FIRST; nil and the first refusal, else STATUS_NOT_FOUND.
local function window()
  local st = firmware_leaves_window()
  if st ~= nt.STATUS_SUCCESS then
    return nil, st
  end
  local bases, failed = window_bases()
  if not bases then
    return nil, failed
  end
  local refused
  for _, base in ipairs(bases) do
    st = nt.check_range(base & -PAGE, (base + WINDOW + PAGE - 1) & -PAGE, SHAW_BITS)
    if st == nt.STATUS_SUCCESS then
      local m, mapFailed = ksi.hw.map(base, WINDOW)
      if m then
        local bytes = ksi.hw.map_read_block(m, FIRST, SPAN)
        if plausible(bytes) then
          return m, bytes
        end
        m:release()
        ksi.trace('window 0x%x is not plausible', base)
      else
        ksi.trace('window 0x%x not mapped: 0x%x', base, mapFailed)
        refused = refused or mapFailed
      end
    else
      refused = refused or st
    end
  end
  return nil, refused or nt.STATUS_NOT_FOUND
end

-- Returns the model number (4 bytes), the five temperatures in degrees C (4
-- bytes each, signed; -1 for none) and the ten fans' speeds in RPM (4 bytes
-- each, FFFFFFFFh for none).
function read(input)
  if
    not ksi.hw.port_read
    or not ksi.hw.port_write
    or not ksi.hw.firmware_table
    or not ksi.hw.map
    or not ksi.hw.devices
  then
    ksi.trace('no port, firmware table, map or device functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local number, unread = model()
  if unread then
    ksi.trace('SMBIOS not read: 0x%x', unread)
    return unread
  end
  if not number then
    ksi.trace('no row for this workstation')
    return nt.STATUS_NOT_SUPPORTED
  end
  local bytes
  if kept.window then
    bytes = ksi.hw.map_read_block(kept.window, FIRST, SPAN)
  else
    local m, found = window()
    if not m then
      return found
    end
    bytes = found
    if ksi.volatile then
      m:release()
    else
      kept.window = m
    end
  end
  local output = { string.pack('<I4', number) }
  for _, at in ipairs(TEMPS) do
    local t = string.byte(bytes, at - FIRST + 1)
    output[#output + 1] = string.pack('<i4', t == NONE and -1 or t)
  end
  for i = 0, FANS_MAX - 1 do
    local rpm = string.unpack('>I2', bytes, FANS - FIRST + 1 + i * 2)
    output[#output + 1] = string.pack('<i4', rpm == FAN_NONE and -1 or rpm)
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end
