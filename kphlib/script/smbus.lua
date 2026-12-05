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
-- Reads devices on the SMBus of the AMD FCH host and the Intel host. The
-- hosts, how each one's SMBus base is reached, and the reads permitted on
-- each port are listed below. A DDR5 module's temperature sensors at 10h and
-- 30h + slot are read only once the hub at 50h + slot has answered its DDR5
-- type in the same call.
--

local nt = require('nt')

local HOSTS = {
  [0x1022790b] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0x48,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x2c,
        decode_high = 0x2d,
        enable_mask = 0x1,
        base_mask = 0xffe0,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
      {
        gate_min = 0x49,
        gate_max = 0x50,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x0,
        decode_high = 0x1,
        enable_mask = 0x10,
        base_mask = 0xff00,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
      {
        gate_min = 0x51,
        gate_max = 0x71,
        pm = 0x2,
        flags = 0x0,
        pm_length = 0x8,
        pm_base = 0xfed80300,
        decode_low = 0x0,
        decode_high = 0x1,
        enable_mask = 0x10,
        base_mask = 0xff00,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0x0,
        data_port = 0x0,
      },
    },
    reads = {
      [0] = {
        { 0x18, 0x1f, 0x00, 0x07, false, true },
        { 0x50, 0x57, 0x00, 0xff, true, true },
        { 0x48, 0x4f, 0x04, 0x06, true, false },
        { 0x48, 0x4f, 0x08, 0x0f, true, false },
        { 0x48, 0x4f, 0x1a, 0x1b, true, false },
        { 0x48, 0x4f, 0x20, 0x2f, true, false },
        { 0x48, 0x4f, 0x30, 0x33, true, false },
        { 0x48, 0x4f, 0x3b, 0x3d, true, false },
      },
    },
  },
  [0x1022780b] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0x1e,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x2c,
        decode_high = 0x2d,
        enable_mask = 0x1,
        base_mask = 0xffe0,
        select = 0x2e,
        select_mask = 0x6,
        select_shift = 0x1,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
      {
        gate_min = 0x1f,
        gate_max = 0x40,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x2c,
        decode_high = 0x2d,
        enable_mask = 0x1,
        base_mask = 0xffe0,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
      {
        gate_min = 0x41,
        gate_max = 0xff,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x0,
        decode_high = 0x1,
        enable_mask = 0x10,
        base_mask = 0xff00,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
    },
    reads = {
      [0] = {
        { 0x18, 0x1f, 0x00, 0x07, false, true },
        { 0x50, 0x57, 0x00, 0xff, true, true },
      },
    },
  },
  [0x1d94790b] = {
    layouts = {
      {
        gate_min = 0x49,
        gate_max = 0x59,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x0,
        decode_high = 0x1,
        enable_mask = 0x10,
        base_mask = 0xff00,
        select = 0x2,
        select_mask = 0x18,
        select_shift = 0x3,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
    },
    reads = {
      [0] = {
        { 0x18, 0x1f, 0x00, 0x07, false, true },
        { 0x50, 0x57, 0x00, 0xff, true, true },
        { 0x48, 0x4f, 0x04, 0x06, true, false },
        { 0x48, 0x4f, 0x08, 0x0f, true, false },
        { 0x48, 0x4f, 0x1a, 0x1b, true, false },
        { 0x48, 0x4f, 0x20, 0x2f, true, false },
        { 0x48, 0x4f, 0x30, 0x33, true, false },
        { 0x48, 0x4f, 0x3b, 0x3d, true, false },
      },
    },
  },
  [0x10024385] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0x3f,
        pm = 0x3,
        flags = 0x2,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x90,
        decode_high = 0x91,
        enable_mask = 0x0,
        base_mask = 0xfff0,
        select = 0x0,
        select_mask = 0x0,
        select_shift = 0x0,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0xd2,
        en_mask = 0x1,
        index_port = 0x0,
        data_port = 0x0,
      },
      {
        gate_min = 0x40,
        gate_max = 0xff,
        pm = 0x1,
        flags = 0x0,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x2c,
        decode_high = 0x2d,
        enable_mask = 0x1,
        base_mask = 0xffe0,
        select = 0x2c,
        select_mask = 0x6,
        select_shift = 0x1,
        select_alt = 0x2e,
        choose = 0x2f,
        choose_mask = 0x1,
        en_reg = 0x0,
        en_mask = 0x0,
        index_port = 0xcd6,
        data_port = 0xcd7,
      },
    },
    reads = {
      [0] = {
        { 0x18, 0x1f, 0x00, 0x07, false, true },
        { 0x50, 0x57, 0x00, 0xff, true, true },
      },
    },
  },
  [0x10024353] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0xff,
        pm = 0x3,
        flags = 0x2,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x90,
        decode_high = 0x91,
        enable_mask = 0x0,
        base_mask = 0xfff0,
        select = 0x0,
        select_mask = 0x0,
        select_shift = 0x0,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0xd2,
        en_mask = 0x1,
        index_port = 0x0,
        data_port = 0x0,
      },
    },
    reads = {
      [0] = {
        { 0x50, 0x57, 0x00, 0xff, true, true },
      },
    },
  },
  [0x10024363] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0xff,
        pm = 0x3,
        flags = 0x2,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x90,
        decode_high = 0x91,
        enable_mask = 0x0,
        base_mask = 0xfff0,
        select = 0x0,
        select_mask = 0x0,
        select_shift = 0x0,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0xd2,
        en_mask = 0x1,
        index_port = 0x0,
        data_port = 0x0,
      },
    },
    reads = {
      [0] = {
        { 0x50, 0x57, 0x00, 0xff, true, true },
      },
    },
  },
  [0x10024372] = {
    layouts = {
      {
        gate_min = 0x0,
        gate_max = 0xff,
        pm = 0x3,
        flags = 0x2,
        pm_length = 0x0,
        pm_base = 0x0,
        decode_low = 0x90,
        decode_high = 0x91,
        enable_mask = 0x0,
        base_mask = 0xfff0,
        select = 0x0,
        select_mask = 0x0,
        select_shift = 0x0,
        select_alt = 0x0,
        choose = 0x0,
        choose_mask = 0x0,
        en_reg = 0xd2,
        en_mask = 0x1,
        index_port = 0x0,
        data_port = 0x0,
      },
    },
    reads = {
      [0] = {
        { 0x50, 0x57, 0x00, 0xff, true, true },
      },
    },
  },
}

local I801_DEVICES = {
  [0x80863b30] = true,
  [0x80861c22] = true,
  [0x80861e22] = true,
  [0x80868c22] = true,
  [0x80869c22] = true,
  [0x80868ca2] = true,
  [0x80869ca2] = true,
  [0x80860f12] = true,
  [0x80862292] = true,
  [0x8086a123] = true,
  [0x80869d23] = true,
  [0x80865ad4] = true,
  [0x8086a2a3] = true,
  [0x8086a323] = true,
  [0x80869da3] = true,
  [0x808634a3] = true,
  [0x808638a3] = true,
  [0x808602a3] = true,
  [0x808606a3] = true,
  [0x8086a3a3] = true,
  [0x80864b23] = true,
  [0x8086a0a3] = true,
  [0x808643a3] = true,
  [0x80864da3] = true,
  [0x80867aa3] = true,
  [0x808651a3] = true,
  [0x808654a3] = true,
  [0x80867a23] = true,
  [0x80867e22] = true,
  [0x8086ae22] = true,
  [0x80867f23] = true,
  [0x80867722] = true,
  [0x8086e322] = true,
  [0x8086e422] = true,
  [0x80864d22] = true,
  [0x80866e23] = true,
  [0x808631d4] = true,
  [0x80861d22] = true,
  [0x80868d22] = true,
  [0x8086a1a3] = true,
  [0x8086a223] = true,
  [0x80861bc9] = true,
  [0x80865796] = true,
  [0x80865827] = true,
  [0x80862330] = true,
  [0x808623b0] = true,
  [0x80861f3c] = true,
  [0x808619df] = true,
  [0x808618df] = true,
  [0x80862930] = true,
  [0x80863a30] = true,
  [0x80863a60] = true,
}

-- The Intel hosts whose enable and I/O space firmware may leave clear.
local I801_ENABLE = {
  [0x80863b30] = true,
  [0x80861c22] = true,
  [0x80861d22] = true,
  [0x80862330] = true,
  [0x808623b0] = true,
  [0x808618df] = true,
  [0x80862930] = true,
  [0x80863a30] = true,
  [0x80863a60] = true,
  [0x80861e22] = true,
  [0x80868c22] = true,
  [0x80869c22] = true,
  [0x80868ca2] = true,
  [0x80869ca2] = true,
  [0x80868d22] = true,
  [0x80869d23] = true,
  [0x8086a123] = true,
  [0x8086a2a3] = true,
  [0x8086a1a3] = true,
  [0x8086a223] = true,
  [0x80869da3] = true,
  [0x8086a323] = true,
  [0x808602a3] = true,
  [0x808606a3] = true,
  [0x8086a3a3] = true,
  [0x808634a3] = true,
  [0x8086a0a3] = true,
  [0x808643a3] = true,
  [0x80867aa3] = true,
  [0x808651a3] = true,
  [0x808654a3] = true,
  [0x80867a23] = true,
  [0x80861bc9] = true,
  [0x80867e22] = true,
  [0x80867722] = true,
  [0x80867f23] = true,
  [0x8086ae22] = true,
  [0x8086e322] = true,
  [0x8086e422] = true,
  [0x80864d22] = true,
  [0x80866e23] = true,
}

-- An SCH5027 hardware monitor at 2Ch-2Eh: identification, configuration,
-- voltages, temperatures and fans, as bytes.
local I801_READS = {
  [0] = {
    { 0x2c, 0x2e, 0x3d, 0x40, true, false },
    { 0x2c, 0x2e, 0x7f, 0x7f, true, false },
    { 0x2c, 0x2e, 0x20, 0x2f, true, false },
    { 0x2c, 0x2e, 0x84, 0x89, true, false },
    { 0x2c, 0x2e, 0x99, 0x9a, true, false },
    { 0x18, 0x1f, 0x00, 0x07, false, true },
    { 0x50, 0x57, 0x00, 0xff, true, true },
    { 0x48, 0x4f, 0x04, 0x06, true, false },
    { 0x48, 0x4f, 0x08, 0x0f, true, false },
    { 0x48, 0x4f, 0x1a, 0x1b, true, false },
    { 0x48, 0x4f, 0x20, 0x2f, true, false },
    { 0x48, 0x4f, 0x30, 0x33, true, false },
    { 0x48, 0x4f, 0x3b, 0x3d, true, false },
  },
}

-- PMBus controllers on port 0 of every host: first and last address, first and
-- last command, then whether a byte, word, block, paged word or paged byte read
-- is permitted.
local PMBUS_READS = {
  { 0x20, 0x20, 0x98, 0x98, true, false, false, false, false },
  { 0x20, 0x20, 0x99, 0x9a, false, false, true, false, false },
  { 0x20, 0x20, 0xad, 0xad, false, false, true, false, false },
  { 0x20, 0x20, 0x20, 0x20, false, false, false, false, true },
  { 0x20, 0x20, 0x88, 0x8d, false, false, false, true, false },
  { 0x20, 0x20, 0x96, 0x97, false, false, false, true, false },
  { 0x2b, 0x2b, 0x98, 0x98, true, false, false, false, false },
  { 0x2b, 0x2b, 0x99, 0x9a, false, false, true, false, false },
  { 0x2b, 0x2b, 0xad, 0xad, false, false, true, false, false },
  { 0x2b, 0x2b, 0x20, 0x20, false, false, false, false, true },
  { 0x2b, 0x2b, 0x88, 0x8d, false, false, false, true, false },
  { 0x2b, 0x2b, 0x96, 0x97, false, false, false, true, false },
  { 0x40, 0x47, 0x98, 0x98, true, false, false, false, false },
  { 0x40, 0x47, 0x99, 0x9a, false, false, true, false, false },
  { 0x40, 0x47, 0xad, 0xad, false, false, true, false, false },
  { 0x40, 0x47, 0x20, 0x20, false, false, false, false, true },
  { 0x40, 0x47, 0x88, 0x8f, false, false, false, true, false },
  { 0x40, 0x47, 0x96, 0x97, false, false, false, true, false },
  { 0x60, 0x67, 0x98, 0x98, true, false, false, false, false },
  { 0x60, 0x67, 0x99, 0x9a, false, false, true, false, false },
  { 0x60, 0x67, 0xad, 0xad, false, false, true, false, false },
  { 0x60, 0x67, 0x20, 0x20, false, false, false, false, true },
  { 0x60, 0x67, 0x88, 0x8f, false, false, false, true, false },
  { 0x60, 0x67, 0x96, 0x97, false, false, false, true, false },
  { 0x70, 0x77, 0x98, 0x98, true, false, false, false, false },
  { 0x70, 0x77, 0x99, 0x9a, false, false, true, false, false },
  { 0x70, 0x77, 0xad, 0xad, false, false, true, false, false },
  { 0x70, 0x77, 0x20, 0x20, false, false, false, false, true },
  { 0x70, 0x77, 0x88, 0x8d, false, false, false, true, false },
  { 0x70, 0x77, 0x96, 0x97, false, false, false, true, false },
}
-- The temperature sensors beside a DDR5 module's hub, in the form above: byte
-- 00h and word 31h at 10h-17h and 30h-37h.
local MODULE_SENSOR_READS = {
  { 0x10, 0x17, 0x00, 0x00, true, false, false, false, false },
  { 0x10, 0x17, 0x31, 0x31, false, true, false, false, false },
  { 0x30, 0x37, 0x00, 0x00, true, false, false, false, false },
  { 0x30, 0x37, 0x31, 0x31, false, true, false, false, false },
}
local PAGE_MAX = 3
local PMBUS_DEVICES = {
  { 0x33, '\x81' },
  { 0x33, 'TIShP' },
  { false, 'TI\x53\x67\x60' },
  { false, 'TI\x53\x6c\x70' },
}
-- PMBUS_REVISION of a regulator no line names, and whether it may have a
-- second page.
local GENERIC_REVISIONS = { [0x12] = false, [0x33] = true }
local GENERIC_PAGE_MAX = 1
local GENERIC = 'generic'
local GENERIC_PAGED = 'paged'
local PUT_BACK_TRIES = 10
-- Module socket bus switches: maker, models, address, channel per 8 sockets.
local MUXES = {
  { 'Supermicro', { 'H11SS', 'H12SS' }, 0x74, { 0x01, 0x02 } },
  { 'Supermicro', { 'H11DS', 'H12DS' }, 0x74, { 0x01, 0x02, 0x04, 0x08 } },
  { 'ASRock', { 'TRX40 Creator', 'TRX40 Taichi' }, 0x71, { 0x01, 0x02 } },
}
local GROUP_MAX = 4
local RECEIVE_BYTE = 6
local NAME_MAX = 512
local PMBUS_PAGE = 0x00
local HUB_PAGE = 5
local HUB_FIRST = 0x50
local HUB_LAST = 0x57
local HUB_MR11 = 0x0b
local HUB_PAGE_MASK = 0x07
local HUB_WIDE = 0x08
local HUB_TYPE = 0x1851
local SPD_WRITE_DISABLE = 0x10

local KIND_FCH = 1
local KIND_INTEL = 2

local CONFIG = 0x02
local VIEW = 0x02
local PAIR = 0x01
local FLAG_KEEP_PORT = 0x01
local FLAG_NO_SEMAPHORE = 0x02
local LEGACY_IO_END = 0x100
local WAIT_MS = 35
local IN_USE_WAIT_MS = 5
local STALE_MIN = 10000000
local PMBUS_MISSES_MAX = 3
local PAGE = 0x1000

local HST_STS = 0x00
local HST_CNT = 0x02
local HST_CMD = 0x03
local HST_ADD = 0x04
local HST_DAT0 = 0x05
local HST_DAT1 = 0x06
local HST_BLOCK = 0x07
local AUX_CTL = 0x0d
local BLOCK_MAX = 32
local SMB_CTL = 0x08

local OK = 0
local MOVED = 1
local NOT_READY = 2
local UNSUPPORTED = 3

local kept = {}

local function address_bits()
  if kept.bits then
    return kept.bits
  end
  local results, status = ksi.hw.cpuid(
    string.pack('<I2I2I4I4', 0, 0, 0x80000000, 0) .. string.pack('<I2I2I4I4', 0, 0, 0x80000008, 0)
  )
  if not results then
    ksi.trace('cpuid failed: 0x%x', status)
    return nil, status
  end
  local s0, maximum = string.unpack('<i4I4', results, 1)
  local s1, eax = string.unpack('<i4I4', results, 21)
  if
    nt.NT_SUCCESS(s0)
    and maximum >= 0x80000008
    and nt.NT_SUCCESS(s1)
    and eax & 0xff >= 32
    and eax & 0xff < 64
  then
    kept.bits = eax & 0xff
    return kept.bits
  end
  if nt.NT_SUCCESS(s0) and nt.NT_SUCCESS(s1) then
    kept.bits = 36
  end
  return 36
end

-- The first baseboard structure's Manufacturer and Product strings, or nil.
local function baseboard_strings()
  local smbios = ksi.hw.firmware_table('RSMB', 0)
  if not smbios or #smbios < 8 then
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
    if not ends or ends > last then
      return nil
    end
    if kind == 2 then
      if length < 6 then
        return nil
      end
      local strings = {}
      local i = at + length
      while i < ends + 1 and string.byte(smbios, i) ~= 0 do
        local stop = string.find(smbios, '\0', i, true)
        strings[#strings + 1] = string.sub(smbios, i, stop - 1)
        i = stop + 1
      end
      local manufacturer, product = string.byte(smbios, at + 4, at + 5)
      return strings[manufacturer] or '', strings[product] or ''
    end
    if kind == 127 then
      return nil
    end
    at = ends + 2
  end
  return nil
end

-- The first string of a UTF-16 property, as text; nil past NAME_MAX bytes.
local function text_of(bytes)
  if not bytes or #bytes > NAME_MAX then
    return nil
  end
  local chars = {}
  for i = 1, #bytes - 1, 2 do
    local low, high = string.byte(bytes, i, i + 1)
    if low == 0 and high == 0 then
      break
    end
    if high ~= 0 or low < 0x20 or low > 0x7e then
      return nil
    end
    chars[#chars + 1] = string.char(low)
  end
  return table.concat(chars)
end

-- The board's bus switch row, false for none (or SP3); nil when not tested.
local function mux_row(s)
  if s.kind == KIND_INTEL then
    return false
  end
  if kept.mux ~= nil then
    return kept.mux
  end
  local manufacturer, product = baseboard_strings()
  local row = false
  for _, m in ipairs(MUXES) do
    if manufacturer and string.find(manufacturer, m[1], 1, true) then
      for _, model in ipairs(m[2]) do
        if not row and string.find(product, model, 1, true) then
          row = m
        end
      end
    end
  end
  if row then
    local results, failed = ksi.hw.cpuid(string.pack('<I2I2I4I4', 0, 0, 0x80000001, 0))
    if not results then
      ksi.trace('cpuid failed: 0x%x', failed)
      return nil
    end
    local st, _, ebx = string.unpack('<i4I4I4', results)
    if not nt.NT_SUCCESS(st) then
      return nil
    end
    if ebx >> 28 == 4 then
      local devices = ksi.hw.devices and ksi.hw.devices('\\Driver\\pci')
      if not devices then
        ksi.trace('the PCI devices were not listed')
        return nil
      end
      for _, device in ipairs(devices) do
        local id = text_of((ksi.hw.device_property_data(device, nt.DEVPKEY_Device_HardwareIds)))
        if id and string.find(string.upper(id), 'VEN_1022&DEV_148C', 1, true) then
          row = false
        end
        device:release()
      end
    end
  end
  if not ksi.volatile then
    kept.mux = row
  end
  return row
end

local function poll(every, spins, sleep, timeout, body)
  local limit = ksi.time() + timeout * 10000
  local round = 0
  while true do
    local late = ksi.time() >= limit
    if body(late) or late then
      return
    end
    if round < spins or sleep == 0 then
      ksi.stall(every)
    else
      ksi.sleep(sleep)
    end
    round = round + 1
  end
end

-- The revision, the layout whose gate holds the revision dword, and for a
-- layout in configuration space the base and enable registers.
local function read_host(s)
  local rev = ksi.hw.pci_read(s.device, 0x08, 1)
  if not rev or rev == 0xff then
    return NOT_READY
  end
  local index
  for i, l in ipairs(s.host.layouts) do
    local g = ksi.hw.pci_read(s.device, 0x08, 4)
    if not g or g == 0xffffffff then
      return NOT_READY
    end
    local f = g & 0xff
    if f >= l.gate_min and f <= l.gate_max then
      index = i
      break
    end
  end
  if not index then
    return UNSUPPORTED
  end
  local l = s.host.layouts[index]
  local cb, hc = 0, 0
  if l.pm == 3 then
    cb = ksi.hw.pci_read(s.device, l.decode_low, 2)
    if not cb or cb == 0xffff then
      return NOT_READY
    end
    hc = ksi.hw.pci_read(s.device, l.en_reg, 1)
    if not hc or hc == 0xff then
      return NOT_READY
    end
  end
  return OK, rev, index, cb, hc
end

-- The isa lock, unless the read already holds it for the whole transaction.
local function isa_lock(s)
  if s.isa_held then
    return nil
  end
  local lock, failed = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%x', failed)
    error(failed)
  end
  return lock
end

-- One PM register through the pair, under the isa lock; the index is checked
-- around the data access and put back only while it is still ours.
local function pair_in(s, reg)
  local lock <close> = isa_lock(s)
  local port = s.index_port
  local orig = ksi.hw.port_read(port, 1)
  local state = { done = false }
  local putback <close> = setmetatable({}, {
    __close = function(_, err)
      if err and not state.done and orig ~= reg and ksi.hw.port_read(port, 1) == reg then
        ksi.hw.port_write(port, 1, orig)
      end
    end,
  })
  ksi.hw.port_write(port, 1, reg)
  local idx = ksi.hw.port_read(port, 1)
  if idx == 0xff then
    state.done = true
    return NOT_READY, 0
  end
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  local t = ksi.hw.port_read(port + 1, 1)
  idx = ksi.hw.port_read(port, 1)
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  ksi.hw.port_write(port, 1, orig)
  state.done = true
  return OK, t
end

local function pair_modify(s, reg, mask, bits)
  local lock <close> = isa_lock(s)
  local port = s.index_port
  local orig = ksi.hw.port_read(port, 1)
  local state = { done = false }
  local putback <close> = setmetatable({}, {
    __close = function(_, err)
      if err and not state.done and orig ~= reg and ksi.hw.port_read(port, 1) == reg then
        ksi.hw.port_write(port, 1, orig)
      end
    end,
  })
  ksi.hw.port_write(port, 1, reg)
  local idx = ksi.hw.port_read(port, 1)
  if idx == 0xff then
    state.done = true
    return NOT_READY, 0
  end
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  local old = ksi.hw.port_read(port + 1, 1)
  idx = ksi.hw.port_read(port, 1)
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  ksi.hw.port_write(port + 1, 1, (old & ~mask) | (bits & mask))
  idx = ksi.hw.port_read(port, 1)
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  local t = ksi.hw.port_read(port + 1, 1)
  idx = ksi.hw.port_read(port, 1)
  if idx ~= reg then
    state.done = true
    return MOVED, 0
  end
  ksi.hw.port_write(port, 1, orig)
  state.done = true
  return OK, t
end

local function pm_in(s, reg)
  if s.view then
    return OK, ksi.hw.map_read(s.view, reg, 1)
  end
  return pair_in(s, reg)
end

-- The SMBus base from the PM decode registers: low, high, low, high again.
local function pm_decode(s)
  local l = s.layout
  local st, lo = pm_in(s, l.decode_low)
  if st ~= OK then
    return st, 0
  end
  local hi
  st, hi = pm_in(s, l.decode_high)
  if st ~= OK then
    return st, 0
  end
  local lo2
  st, lo2 = pm_in(s, l.decode_low)
  if st ~= OK then
    return st, 0
  end
  local hi2
  st, hi2 = pm_in(s, l.decode_high)
  if st ~= OK then
    return st, 0
  end
  if lo ~= lo2 or hi ~= hi2 then
    return MOVED, 0
  end
  if lo == 0xff and hi == 0xff then
    return NOT_READY, 0
  end
  local base = ((hi << 8) | lo) & l.base_mask
  if lo & l.enable_mask == 0 then
    return NOT_READY, base
  end
  return OK, base
end

local function select_port(s, to)
  local l = s.layout
  local bits = (to << l.select_shift) & l.select_mask
  local chk
  if s.view then
    local v = ksi.hw.map_read(s.view, s.pm_select, 1)
    ksi.hw.map_write(s.view, s.pm_select, 1, (v & ~l.select_mask) | bits)
    chk = ksi.hw.map_read(s.view, s.pm_select, 1)
  else
    local st
    st, chk = pair_modify(s, s.pm_select, l.select_mask, bits)
    if st ~= OK then
      return st
    end
  end
  if chk & l.select_mask ~= bits then
    return MOVED
  end
  return OK
end

local function restore_port(s)
  local l = s.layout
  local st, sel = pm_in(s, s.pm_select)
  if st ~= OK then
    return st
  end
  if (sel & l.select_mask) >> l.select_shift ~= s.port then
    return OK
  end
  return select_port(s, s.original_port)
end

-- The host reads as it did when it was opened.
local function confirm(s)
  local l = s.layout
  if s.pm_open then
    local st, b = pm_decode(s)
    if st ~= OK then
      return st
    end
    if b ~= s.pm_base then
      return NOT_READY
    end
    local sel
    st, sel = pm_in(s, s.pm_select)
    if st ~= OK then
      return st
    end
    if (sel & l.select_mask) >> l.select_shift ~= s.port then
      return NOT_READY
    end
  end
  local st, rev, index, cb, hc = read_host(s)
  if st ~= OK or rev ~= s.revision or index ~= s.index or cb ~= s.cbase or hc ~= s.hostc then
    return NOT_READY
  end
  return OK
end

local function host_in(s, reg)
  return ksi.hw.port_read(s.base + reg, 1)
end

local function host_out(s, reg, value)
  ksi.hw.port_write(s.base + reg, 1, value & 0xff)
end

-- Runs a step to its end even when the call reaches a limit meanwhile.
local function uninterrupted(step)
  local run <close> = setmetatable({}, {
    __close = function(_, failed)
      if failed == nil then
        step()
      end
    end,
  })
end

-- Forgets what is kept for a locator, then releases it.
local function forget(locator)
  local k = kept[locator]
  kept[locator] = nil
  if k.view then
    k.view:release()
  end
  k.device:release()
end

-- The PCI function the input names, its row and its layout.
local function session(locator)
  local segment, bus = locator >> 16, (locator >> 8) & 0xff
  local slot, fn = (locator >> 3) & 0x1f, locator & 0x7
  local k = kept[locator]
  local device, ids, failed
  if k then
    ids = ksi.hw.pci_read(k.device, 0, 4)
    if ids and ids == k.ids then
      device = k.device
    else
      ksi.trace('the function kept for 0x%x changed', locator)
      forget(locator)
      k = nil
    end
  end
  if not device then
    local status
    device, status = nt.pci.open(segment, bus, slot, fn)
    if not device then
      ksi.trace('no PCI function at 0x%x: 0x%x', locator, status)
      return nil, status
    end
    ids, failed = ksi.hw.pci_read(device, 0, 4)
    if not ids then
      ksi.trace('IDs of 0x%x not read: 0x%x', locator, failed)
      device:release()
      return nil, nt.STATUS_DEVICE_NOT_READY
    end
  end
  local key = ((ids & 0xffff) << 16) | (ids >> 16)
  local s
  if I801_DEVICES[key] then
    s = { device = device, kind = KIND_INTEL, vendor = ids & 0xffff, id = ids >> 16 }
  else
    local host = HOSTS[key]
    if not host then
      ksi.trace('no row for PCI %04x:%04x', ids & 0xffff, ids >> 16)
      device:release()
      return nil, nt.STATUS_NOT_SUPPORTED
    end
    s = { device = device, kind = KIND_FCH, host = host, vendor = ids & 0xffff, id = ids >> 16 }
    local st, rev, index, cb, hc = read_host(s)
    if st ~= OK then
      ksi.trace('host 0x%x not read: %d', locator, st)
      if k then
        forget(locator)
      else
        device:release()
      end
      return nil, st == UNSUPPORTED and nt.STATUS_NOT_SUPPORTED or nt.STATUS_DEVICE_NOT_READY
    end
    s.revision, s.index, s.cbase, s.hostc = rev, index, cb, hc
    s.layout = host.layouts[index]
    if k and k.view and k.view_index ~= index then
      local view = k.view
      k.view = nil
      view:release()
    end
  end
  if not k and not ksi.volatile and not nt.is_device_removable(device) then
    k = { device = device, ids = ids }
    kept[locator] = k
  end
  s.kept = k
  return s
end

local function pm_failed(st, reg)
  if st == MOVED then
    ksi.trace('PM index moved at 0x%x', reg)
    return nt.STATUS_RETRY
  end
  ksi.trace('PM pair not ready at 0x%x', reg)
  return nt.STATUS_DEVICE_NOT_READY
end

-- The mapped view of the PM registers, behind the general check.
local function map_view(s)
  local l = s.layout
  local k = s.kept
  if k and k.view then
    return k.view
  end
  local first = l.pm_base & ~(PAGE - 1)
  local last = (l.pm_base + l.pm_length + PAGE - 1) & ~(PAGE - 1)
  local bits, failed = address_bits()
  if not bits then
    return nil, failed
  end
  local st = nt.check_range(first, last, bits)
  if not nt.NT_SUCCESS(st) then
    ksi.trace('PM view 0x%x refused: 0x%x', l.pm_base, st)
    return nil, st
  end
  local m, mapFailed = ksi.hw.map(l.pm_base, l.pm_length, true)
  if not m then
    ksi.trace('PM view 0x%x not mapped: 0x%x', l.pm_base, mapFailed)
    return nil, mapFailed
  end
  if k then
    k.view, k.view_index = m, s.index
  end
  return m
end

-- Releases a view the host does not keep.
local function close_view(s, m)
  if not (s.kept and s.kept.view == m) then
    m:release()
  end
end

-- Releases a view, kept or not.
local function drop_view(s, m)
  if s.kept and s.kept.view == m then
    s.kept.view = nil
  end
  m:release()
end

-- Reaches the PM registers the layout names and finds the SMBus base.
local function open_host(s)
  local l = s.layout
  if l.pm == 3 then
    if s.hostc & l.en_mask == 0 then
      ksi.trace('host disabled: 0x%x', s.hostc)
      return nt.STATUS_DEVICE_NOT_READY
    end
    s.base = s.cbase & l.base_mask
  else
    if l.pm == 2 then
      local m, failed = map_view(s)
      if not m then
        return failed
      end
      s.view = m
    else
      if l.data_port ~= l.index_port + 1 then
        ksi.trace('PM pair 0x%x 0x%x', l.index_port, l.data_port)
        return nt.STATUS_DEVICE_CONFIGURATION_ERROR
      end
      s.index_port = l.index_port
      if l.en_mask ~= 0 then
        local st, gate = pair_in(s, l.en_reg)
        if st ~= OK then
          return pm_failed(st, l.en_reg)
        end
        if gate ~= 0xff and gate & l.en_mask == l.en_mask then
          local m, failed = map_view(s)
          if not m then
            return failed
          end
          local agreed = true
          for _, r in ipairs({
            l.decode_low,
            l.decode_high,
            l.en_reg,
          }) do
            local vv = ksi.hw.map_read(m, r, 1)
            local pv
            st, pv = pair_in(s, r)
            if st ~= OK then
              drop_view(s, m)
              return pm_failed(st, r)
            end
            if vv == 0xff or vv ~= pv then
              agreed = false
              break
            end
          end
          if agreed then
            s.view = m
          else
            drop_view(s, m)
          end
        end
      end
    end
    s.pm_open = true
    s.pm_select = l.select
    if l.choose_mask ~= 0 then
      local st, ch = pm_in(s, l.choose)
      if st ~= OK then
        return pm_failed(st, l.choose)
      end
      if ch & l.choose_mask ~= 0 then
        s.pm_select = l.select_alt
      end
    end
    local st, base = pm_decode(s)
    if st ~= OK then
      return pm_failed(st, l.decode_low)
    end
    s.pm_base = base
    s.base = base
  end
  if s.base == 0 then
    ksi.trace('SMBus base 0')
    return nt.STATUS_DEVICE_NOT_READY
  end
  if s.base < LEGACY_IO_END then
    ksi.trace('SMBus base 0x%x', s.base)
    return nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  return nt.STATUS_SUCCESS
end

local function i801_host(s)
  local c = ksi.hw.pci_read(s.device, 0x04, 2)
  if not c or c == 0xffff then
    return nil
  end
  local b = ksi.hw.pci_read(s.device, 0x20, 4)
  if not b or b == 0xffffffff then
    return nil
  end
  local h = ksi.hw.pci_read(s.device, 0x40, 1)
  if not h then
    return nil
  end
  return c, b, h
end

local function i801_confirm(s)
  local c, b, h = i801_host(s)
  return c ~= nil and c == s.cmd and b == s.bar and h == s.hostc
end

local function i801_open(s)
  if s.cmd & 0x01 == 0 or s.hostc & 0x01 == 0 then
    ksi.trace('host disabled: 0x%x 0x%x', s.cmd, s.hostc)
    return nt.STATUS_DEVICE_NOT_READY
  end
  if s.hostc & 0x04 ~= 0 or s.bar & 0x01 == 0 or s.bar & ~0xffe1 ~= 0 then
    ksi.trace('host BAR 0x%x HOSTC 0x%x', s.bar, s.hostc)
    return nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  s.base = s.bar & 0xffe0
  if s.base == 0 then
    ksi.trace('SMBus base 0')
    return nt.STATUS_DEVICE_NOT_READY
  end
  if s.base < LEGACY_IO_END then
    ksi.trace('SMBus base 0x%x', s.base)
    return nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  return nt.STATUS_SUCCESS
end

-- Sets the mask in a configuration register firmware left clear: read again
-- under the pci lock, written only when clear, read back. Not put back.
local function enable(s, offset, width, mask)
  local lock <close>, failed = ksi.lock('pci')
  if not lock then
    ksi.trace('the pci lock was not taken: 0x%x', failed)
    return nil, failed
  end
  local value
  value, failed = ksi.hw.pci_read(s.device, offset, width)
  if not value then
    ksi.trace('enable at 0x%x not read: 0x%x', offset, failed)
    return nil, failed
  end
  if value & mask ~= 0 then
    return value
  end
  local written
  written, failed = ksi.hw.pci_write(s.device, offset, width, value | mask)
  if not written then
    ksi.trace('enable at 0x%x not written: 0x%x', offset, failed)
    return nil, failed
  end
  value, failed = ksi.hw.pci_read(s.device, offset, width)
  if not value then
    ksi.trace('enable at 0x%x not read back: 0x%x', offset, failed)
    return nil, failed
  end
  return value
end

-- Returns the host's IDs, revision, kind (1 for the AMD FCH, 2 for the Intel
-- host) and SMBus base.
function identify(input)
  if #input ~= 4 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local lock <close>, failed = ksi.lock('smbus')
  if not lock then
    ksi.trace('the smbus lock was not taken: 0x%x', failed)
    return failed
  end
  local s, refused = session(string.unpack('<I4', input))
  if not s then
    return refused
  end
  local closer <close> = (not s.kept) and s.device or nil
  if s.kind == KIND_INTEL then
    s.cmd, s.bar, s.hostc = i801_host(s)
    if not s.cmd then
      ksi.trace('host configuration reads all ones')
      return nt.STATUS_DEVICE_NOT_READY
    end
    local bar = s.bar
    if
      I801_ENABLE[(s.vendor << 16) | s.id]
      and bar & 0x01 ~= 0
      and bar & ~0xffe1 == 0
      and bar & 0xffe0 >= LEGACY_IO_END
    then
      if s.cmd & 0x01 == 0 then
        s.cmd, failed = enable(s, 0x04, 2, 0x0001)
        if not s.cmd then
          return failed
        end
      end
      if s.hostc & 0x01 == 0 and s.cmd & 0x01 ~= 0 and s.hostc & 0x04 == 0 then
        s.hostc, failed = enable(s, 0x40, 1, 0x01)
        if not s.hostc then
          return failed
        end
      end
    end
    local st = i801_open(s)
    if not nt.NT_SUCCESS(st) then
      return st
    end
    local revision = ksi.hw.pci_read(s.device, 0x08, 1)
    if not revision then
      ksi.trace('host revision not read')
      return nt.STATUS_DEVICE_NOT_READY
    end
    return nt.STATUS_SUCCESS,
      string.pack('<I2I2I4I4I4I4', s.vendor, s.id, revision, KIND_INTEL, s.base, 0)
  end
  local l = s.layout
  if l.pm == 3 and s.hostc & l.en_mask == 0 and s.cbase & l.base_mask >= LEGACY_IO_END then
    s.hostc, failed = enable(s, l.en_reg, 1, l.en_mask)
    if not s.hostc then
      return failed
    end
  end
  local st = open_host(s)
  if s.view then
    close_view(s, s.view)
  end
  if not nt.NT_SUCCESS(st) then
    return st
  end
  local mux = mux_row(s)
  local groups = 0
  if mux then
    groups = #mux[4]
  end
  return nt.STATUS_SUCCESS,
    string.pack('<I2I2I4I4I4I4', s.vendor, s.id, s.revision, 1, s.base, groups)
end

-- For a read that ends inside a transfer: a transfer of ours still running is
-- killed, KILL is not left set and the status bits in clear are cleared.
local function settle(s, clear)
  if
    s.sent
    and host_in(s, HST_STS) & 0x01 ~= 0
    and host_in(s, HST_ADD) == s.sent
    and host_in(s, HST_CMD) == s.sent_command
  then
    s.killing = true
    host_out(s, HST_CNT, (host_in(s, HST_CNT) & ~0x40) | 0x02)
    poll(25, 0, 0, 1, function()
      return host_in(s, HST_STS) & 0x01 == 0
    end)
  end
  if s.killing then
    host_out(s, HST_CNT, host_in(s, HST_CNT) & ~0x42)
    local sts = host_in(s, HST_STS)
    if sts & clear ~= 0 then
      host_out(s, HST_STS, sts & clear)
    end
  end
end

-- The transaction up to the end of the wait; a transfer that does not end
-- is killed.
local function transact(s, hs, c, n, d)
  local sts = host_in(s, HST_STS)
  if sts & 0x01 ~= 0 then
    ksi.trace('the host is busy: 0x%x', sts)
    return nt.STATUS_RETRY
  end
  if sts & 0x1e ~= 0 then
    host_out(s, HST_STS, sts & 0x1e)
    sts = host_in(s, HST_STS)
    if sts & 0x1e ~= 0 then
      ksi.trace('host status 0x%x does not clear', sts)
      return nt.STATUS_DEVICE_NOT_READY
    end
  end
  host_out(s, HST_ADD, hs)
  host_out(s, HST_CMD, c)
  if d then
    host_out(s, HST_DAT0, d)
  end
  host_out(s, HST_CNT, n)
  s.sent, s.sent_command = hs, c
  host_out(s, HST_CNT, n | 0x40)
  ksi.stall(250)
  local done = false
  poll(25, 80, 1, WAIT_MS, function()
    sts = host_in(s, HST_STS)
    done = sts & 0x01 == 0 and sts & 0x1e ~= 0
    return done
  end)
  if not done then
    local k = host_in(s, HST_CNT)
    s.killing = true
    host_out(s, HST_CNT, (k & ~0x40) | 0x02)
    ksi.sleep(1)
    k = host_in(s, HST_CNT)
    host_out(s, HST_CNT, k & ~0x42)
    s.killing = false
    s.sent = nil
    k = host_in(s, HST_STS)
    if k & 0x1e ~= 0 then
      host_out(s, HST_STS, k & 0x1e)
    end
    ksi.trace('transaction to 0x%x timed out', hs)
    return nt.STATUS_IO_TIMEOUT
  end
  s.sent = nil
  return nt.STATUS_SUCCESS, sts
end

-- The transaction after the data reads: a collision, the clear, the errors.
local function finish(s, hs, c, n, sts)
  local a2 = host_in(s, HST_ADD)
  local c2 = host_in(s, HST_CMD)
  local n2 = host_in(s, HST_CNT)
  if a2 ~= hs or c2 ~= c or n2 & 0x1c ~= n then
    ksi.trace("another agent's transaction on the host")
    return nt.STATUS_RETRY, true
  end
  if sts & 0x1e ~= 0 then
    host_out(s, HST_STS, sts & 0x1e)
  end
  if sts & 0x18 ~= 0 then
    ksi.trace('transaction to 0x%x failed: 0x%x', hs, sts)
    return nt.STATUS_RETRY, true
  end
  if sts & 0x04 ~= 0 then
    ksi.trace('no device answered at 0x%x', hs)
    return nt.STATUS_NO_SUCH_DEVICE, false
  end
  return nt.STATUS_SUCCESS, false
end

-- Puts the port select back (five tries 1 ms apart) and releases the
-- semaphore; true when the port was not put back.
local function release(s)
  local bad = false
  if s.port_changed then
    local rs = MOVED
    for _ = 1, 5 do
      rs = restore_port(s)
      if rs ~= MOVED then
        break
      end
      ksi.sleep(1)
    end
    bad = rs ~= OK
    s.port_changed = false
  end
  if s.layout.flags & FLAG_NO_SEMAPHORE == 0 then
    local ctl = host_in(s, SMB_CTL)
    host_out(s, SMB_CTL, ctl | 0x20)
  end
  return bad
end

-- A finished block transaction's bytes (the count in HST_DAT0), or nil.
local function block_bytes(s)
  local count = host_in(s, HST_DAT0)
  if count < 1 or count > BLOCK_MAX then
    return nil
  end
  host_in(s, HST_CNT)
  local bytes = {}
  for i = 1, count do
    bytes[i] = string.char(host_in(s, HST_BLOCK))
  end
  return table.concat(bytes)
end

-- An Intel block read byte by byte (32-byte buffer off): the bytes or nil, the
-- final host status and a status. LAST_BYTE is set before the last byte is
-- taken.
local function i801_block_bytes(s, hs)
  local bytes = {}
  local count
  while true do
    local sts = 0
    local ready = false
    poll(25, 80, 1, WAIT_MS, function()
      sts = host_in(s, HST_STS)
      ready = sts & 0x80 ~= 0 or (sts & 0x01 == 0 and sts & 0x1e ~= 0)
      return ready
    end)
    if not ready then
      local k = host_in(s, HST_CNT)
      s.killing = true
      host_out(s, HST_CNT, (k & ~0x40) | 0x02)
      ksi.sleep(1)
      host_out(s, HST_CNT, host_in(s, HST_CNT) & ~0x42)
      s.killing = false
      ksi.trace('block from 0x%x timed out', hs)
      return nil, 0, nt.STATUS_IO_TIMEOUT
    end
    if sts & 0x80 == 0 then
      return count and #bytes == count and table.concat(bytes) or nil, sts, nt.STATUS_SUCCESS
    end
    if not count then
      count = host_in(s, HST_DAT0)
      if count < 1 or count > BLOCK_MAX then
        s.killing = true
        host_out(s, HST_CNT, 0x14 | 0x02)
        ksi.sleep(1)
        host_out(s, HST_CNT, 0x14)
        s.killing = false
        sts = host_in(s, HST_STS)
        if sts & 0x9e ~= 0 then
          host_out(s, HST_STS, sts & 0x9e)
        end
        ksi.trace('block count %d from 0x%x', count, hs)
        return nil, 0, nt.STATUS_DEVICE_DATA_ERROR
      end
    end
    bytes[#bytes + 1] = string.char(host_in(s, HST_BLOCK))
    if #bytes == count - 1 then
      host_out(s, HST_CNT, 0x14 | 0x20)
    end
    host_out(s, HST_STS, 0x80)
  end
end

-- Kills the transfer running on the host and clears its status bits.
local function i801_kill(s)
  local k = host_in(s, HST_CNT)
  s.killing = true
  host_out(s, HST_CNT, (k & ~0x40) | 0x02)
  ksi.sleep(1)
  k = host_in(s, HST_CNT)
  host_out(s, HST_CNT, k & ~0x42)
  s.killing = false
  k = host_in(s, HST_STS)
  if k & 0x9e ~= 0 then
    host_out(s, HST_STS, k & 0x9e)
  end
end

local function i801_transact(s, hs, c, n, d)
  local sts = host_in(s, HST_STS)
  if sts & 0x01 ~= 0 then
    ksi.trace('the host is busy: 0x%x', sts)
    s.collided = true
    return nt.STATUS_RETRY
  end
  if sts & 0x9e ~= 0 then
    host_out(s, HST_STS, sts & 0x9e)
    sts = host_in(s, HST_STS)
    if sts & 0x9e ~= 0 then
      ksi.trace('host status 0x%x does not clear', sts)
      return nt.STATUS_DEVICE_NOT_READY
    end
  end
  s.started = true
  host_out(s, HST_ADD, hs)
  host_out(s, HST_CMD, c)
  if d then
    host_out(s, HST_DAT0, d)
  end
  s.sent, s.sent_command = hs, c
  host_out(s, HST_CNT, n | 0x40)
  ksi.stall(25)
  local done = false
  poll(25, 80, 1, WAIT_MS, function()
    sts = host_in(s, HST_STS)
    done = sts & 0x01 == 0 and sts & 0x1e ~= 0
    return done
  end)
  if not done then
    i801_kill(s)
    s.sent = nil
    ksi.trace('transaction to 0x%x timed out', hs)
    return nt.STATUS_IO_TIMEOUT
  end
  s.sent = nil
  return nt.STATUS_SUCCESS, sts
end

local function i801_finish(s, hs, c, n, sts)
  local a2 = host_in(s, HST_ADD)
  local c2 = host_in(s, HST_CMD)
  local n2 = host_in(s, HST_CNT)
  if a2 ~= hs or c2 ~= c or n2 & 0x1c ~= n then
    ksi.trace("another agent's transaction on the host")
    s.collided = true
    return nt.STATUS_RETRY, true
  end
  if sts & 0x9e ~= 0 then
    host_out(s, HST_STS, sts & 0x9e)
  end
  if sts & 0x18 ~= 0 then
    ksi.trace('transaction to 0x%x failed: 0x%x', hs, sts)
    return nt.STATUS_RETRY, true
  end
  if sts & 0x04 ~= 0 then
    ksi.trace('no device answered at 0x%x', hs)
    return nt.STATUS_NO_SUCH_DEVICE, false
  end
  return nt.STATUS_SUCCESS, false
end

local function i801_release(s)
  local clear = 0
  if s.started and not s.collided then
    clear = 0x9e
  end
  host_out(s, HST_STS, 0x40 | clear)
end

local function permitted(lines, address, command, protocol)
  for _, line in ipairs(lines) do
    if
      address >= line[1]
      and address <= line[2]
      and command >= line[3]
      and command <= line[4]
      and (
        (protocol == 0 and line[5])
        or (protocol == 1 and line[6])
        or (protocol == 2 and line[7])
        or (protocol == 3 and line[8])
        or (protocol == 4 and line[9])
      )
    then
      return true
    end
  end
  return false
end

-- Whether a hub page entry is permitted: a hub's address and MR11, with the
-- byte read of MR11 and the word read of the type on the port's lines.
local function hub_allowed(lines, e)
  return e[3] == HUB_PAGE
    and lines ~= nil
    and e[1] >= HUB_FIRST
    and e[1] <= HUB_LAST
    and e[2] == HUB_MR11
    and permitted(lines, e[1], HUB_MR11, 0)
    and permitted(lines, e[1], 0x00, 1)
end

-- Whether an entry is a module temperature sensor's on a port whose lines
-- permit the slot's hub; such an entry is marked with the hub to test first.
local function sensor_allowed(lines, e)
  if lines == nil or not permitted(MODULE_SENSOR_READS, e[1], e[2], e[3]) then
    return false
  end
  local hub = HUB_FIRST + (e[1] & 0x07)
  if not permitted(lines, hub, 0x00, 1) then
    return false
  end
  e.hub = hub
  return true
end

-- The isa lock for the whole transaction when the PM registers are reached
-- through the pair; false when they are not.
local function pair_lock(s)
  if s.pm_open and not s.view then
    return ksi.lock('isa')
  end
  return false
end

-- One FCH transfer (a byte write with data, or a receive byte): a status, the
-- value, whether the read stops and a block's bytes.
local function fch_xfer(s, address, command, protocol, data)
  local hs = (address << 1) | (data and 0 or 1)
  local cnt = protocol == 2 and 0x14
    or protocol == 1 and 0x0c
    or protocol == RECEIVE_BYTE and 0x04
    or 0x08
  local es, sts = transact(s, hs, command, cnt, data)
  if not nt.NT_SUCCESS(es) then
    return es, 0, true
  end
  local v, block = 0, nil
  if data then
    v = 0
  elseif protocol == 2 then
    block = sts & 0x1c == 0 and block_bytes(s) or nil
  else
    v = host_in(s, HST_DAT0)
    if protocol == 1 then
      v = v | (host_in(s, HST_DAT1) << 8)
    end
  end
  local abort
  es, abort = finish(s, hs, command, cnt, sts)
  if nt.NT_SUCCESS(es) and protocol == 2 and not block then
    es = nt.STATUS_DEVICE_DATA_ERROR
  end
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  return es, v, false, block
end

-- One transfer on the Intel host, as fch_xfer.
local function i801_xfer(s, address, command, protocol, data)
  local hs = (address << 1) | (data and 0 or 1)
  local cnt = protocol == 2 and 0x14 or protocol == 1 and 0x0c or 0x08
  local es, sts, block
  if protocol == 2 and host_in(s, AUX_CTL) & 0x02 == 0 then
    sts = host_in(s, HST_STS)
    if sts & 0x01 ~= 0 then
      return nt.STATUS_RETRY, 0, true
    end
    if sts & 0x9e ~= 0 then
      host_out(s, HST_STS, sts & 0x9e)
      sts = host_in(s, HST_STS)
      if sts & 0x9e ~= 0 then
        ksi.trace('host status 0x%x does not clear', sts)
        return nt.STATUS_DEVICE_NOT_READY, 0, true
      end
    end
    s.started = true
    host_out(s, HST_ADD, hs)
    host_out(s, HST_CMD, command)
    s.sent, s.sent_command = hs, command
    host_out(s, HST_CNT, cnt | 0x40)
    block, sts, es = i801_block_bytes(s, hs)
    s.sent = nil
  else
    es, sts = i801_transact(s, hs, command, cnt, data)
  end
  if not nt.NT_SUCCESS(es) then
    -- A block killed for its count leaves the host free: the read goes on.
    return es, 0, es ~= nt.STATUS_DEVICE_DATA_ERROR
  end
  local v = 0
  if data then
    v = 0
  elseif protocol == 2 then
    if host_in(s, AUX_CTL) & 0x02 ~= 0 then
      block = block_bytes(s)
    end
  else
    v = host_in(s, HST_DAT0)
    if protocol == 1 then
      v = v | (host_in(s, HST_DAT1) << 8)
    end
  end
  local abort
  es, abort = i801_finish(s, hs, command, cnt, sts)
  if nt.NT_SUCCESS(es) and protocol == 2 and not block then
    es = nt.STATUS_DEVICE_DATA_ERROR
  end
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  return es, v, false, block
end

-- What a device no line names is: GENERIC_PAGED, GENERIC, or false; nil, a
-- status and the stop flag when a read met contention.
local function generic(s, a, xfer, revision)
  if GENERIC_REVISIONS[revision] == nil then
    return false
  end
  for _, command in ipairs({ 0x99, 0x9a }) do
    local st, count, stop = xfer(s, a, command, 0)
    if st == nt.STATUS_RETRY or stop then
      return nil, st, stop
    end
    if nt.NT_SUCCESS(st) and count == revision then
      return false
    end
  end
  if not GENERIC_REVISIONS[revision] then
    return GENERIC
  end
  local ps, page, pstop = xfer(s, a, PMBUS_PAGE, 0)
  if ps == nt.STATUS_RETRY or pstop then
    return nil, ps, pstop
  end
  if not nt.NT_SUCCESS(ps) or page > GENERIC_PAGE_MAX then
    return GENERIC
  end
  local ms, mode, mstop = xfer(s, a, 0x20, 0)
  if ms == nt.STATUS_RETRY or mstop then
    return nil, ms, mstop
  end
  if not nt.NT_SUCCESS(ms) or mode == 0xff or (mode >> 5) > 3 then
    return GENERIC
  end
  local vs, vout, vstop = xfer(s, a, 0x8b, 1)
  if vs == nt.STATUS_RETRY or vstop then
    return nil, vs, vstop
  end
  if not nt.NT_SUCCESS(vs) or vout == 0 or vout > 0xfeff then
    return GENERIC
  end
  return GENERIC_PAGED
end

-- Whether the device at an address answers as a listed PMBus controller (true),
-- as a regulator no line names (GENERIC_PAGED or GENERIC) or as neither
-- (false); nil and a status when it does not answer. A state keeps the answer:
-- listed at once, otherwise after PMBUS_MISSES_MAX identifications in a row,
-- since one block not read looks the same. A state that is not kept gets only
-- true or false. A kept false expires on a back-off and is judged again.
local function pmbus_identified(s, a, xfer)
  local key = s.pmbus_port * 0x100 + a
  local held = s.pmbus[key]
  if held == false and s.negatives[key] and not nt.backing_off(s.negatives[key]) then
    held = nil
    s.pmbus[key] = nil
  end
  if held ~= nil and type(held) ~= 'number' then
    return held
  end
  local rs, revision, abort = xfer(s, a, 0x98, 0)
  if not nt.NT_SUCCESS(rs) then
    return nil, rs, abort
  end
  -- A block not read is empty; contention leaves the device unknown.
  local blocks = {}
  for i, command in ipairs({ 0x99, 0x9a, 0xad }) do
    local bs, _, babort, block = xfer(s, a, command, 2)
    if bs == nt.STATUS_RETRY or babort then
      return nil, bs, babort
    end
    blocks[i] = nt.NT_SUCCESS(bs) and block or ''
  end
  local device = blocks[3]
  if string.byte(device, #device) == 0 then
    device = string.sub(device, 1, #device - 1)
  end
  local known = blocks[1] == 'RI' and blocks[2] == '\x6c\x00'
  for _, d in ipairs(PMBUS_DEVICES) do
    if (not d[1] or d[1] == revision) and device == d[2] then
      known = true
    end
  end
  if known then
    s.pmbus[key] = true
    s.negatives[key] = nil
    return true
  end
  local misses = (held or 0) + 1
  if misses < PMBUS_MISSES_MAX then
    s.pmbus[key] = misses
    return false
  end
  if not s.kept then
    s.pmbus[key] = false
    return false
  end
  local answer, gs, gstop = generic(s, a, xfer, revision)
  if answer == nil then
    return nil, gs, gstop
  end
  s.pmbus[key] = answer
  if answer == false then
    s.negatives[key] = nt.backoff(s.negatives[key])
  else
    s.negatives[key] = nil
  end
  if answer then
    local pages = 1
    if answer == GENERIC_PAGED then
      pages = 2
    end
    ksi.trace('0x%x answers as a regulator of revision 0x%x, pages %d', a, revision, pages)
  end
  return answer
end

-- A read on the entry's page; the old page is put back, also on unwind, unless
-- another agent moved it (a retry).
local function paged(s, entries, first, last, xfer, output)
  local e = entries[first]
  local a = e[1]
  local function all(status)
    for i = first, last do
      output[i] = { status, 0 }
    end
  end
  local key = s.pmbus_port * 0x100 + a
  local known, refused, stops = pmbus_identified(s, a, xfer)
  if known == nil then
    all(refused)
    return stops
  end
  if not known then
    ksi.trace('0x%x is not a listed PMBus controller', a)
    all(nt.STATUS_ACCESS_DENIED)
    return false
  end
  -- Each entry's status and value, cancelled after a stop.
  local function readings()
    local stop = false
    for i = first, last do
      if stop then
        output[i] = { nt.STATUS_CANCELLED, 0 }
      else
        local kind = 0
        if entries[i][3] == 3 then
          kind = 1
        end
        local vs, value
        vs, value, stop = xfer(s, a, entries[i][2], kind)
        if not nt.NT_SUCCESS(vs) then
          value = 0
        end
        output[i] = { vs, value }
      end
    end
    return stop
  end
  if known == GENERIC then
    if e[4] ~= 0 then
      all(nt.STATUS_ACCESS_DENIED)
      return false
    end
    return readings()
  end
  if known == GENERIC_PAGED and e[4] > GENERIC_PAGE_MAX then
    all(nt.STATUS_ACCESS_DENIED)
    return false
  end
  local es, original, abort = xfer(s, a, PMBUS_PAGE, 0)
  if not nt.NT_SUCCESS(es) then
    all(es)
    return abort
  end
  local pending = false
  -- A transfer cut short by a limit leaves the host busy for a while.
  local function settled(...)
    local st, v
    for _ = 1, PUT_BACK_TRIES do
      st, v = xfer(s, a, PMBUS_PAGE, 0, ...)
      if st ~= nt.STATUS_RETRY then
        break
      end
      ksi.stall(100)
    end
    return st, v
  end
  local function put_back()
    local ws = settled(original)
    local rs, back = settled()
    pending = false
    return nt.NT_SUCCESS(ws) and nt.NT_SUCCESS(rs) and back == original
  end
  local guard <close> = setmetatable({}, {
    __close = function()
      if pending and not put_back() and known == GENERIC_PAGED then
        s.pmbus[key] = GENERIC
      end
    end,
  })
  if original ~= e[4] then
    pending = true
    local written, _, writeAbort = xfer(s, a, PMBUS_PAGE, 0, e[4])
    es, abort = written, writeAbort
    local now
    if nt.NT_SUCCESS(es) then
      es, now, abort = xfer(s, a, PMBUS_PAGE, 0)
    end
    if not nt.NT_SUCCESS(es) or now ~= e[4] then
      ksi.trace('0x%x did not take page %d', a, e[4])
      local back = put_back()
      local failure = es
      if nt.NT_SUCCESS(es) then
        failure = nt.STATUS_DEVICE_DATA_ERROR
      end
      if known == GENERIC_PAGED and ((failure ~= nt.STATUS_RETRY and not abort) or not back) then
        s.pmbus[key] = GENERIC
      end
      all(failure)
      return abort
    end
  end
  local stop = readings()
  local cs, current = xfer(s, a, PMBUS_PAGE, 0)
  if nt.NT_SUCCESS(cs) and current ~= e[4] then
    ksi.trace('another agent moved 0x%x to page %d', a, current)
    if known == GENERIC_PAGED and pending then
      local moved = (s.moved[key] or 0) + 1
      if moved >= PMBUS_MISSES_MAX then
        s.moved[key] = nil
        s.pmbus[key] = GENERIC
      else
        s.moved[key] = moved
      end
    end
    pending = false
    all(nt.STATUS_RETRY)
    return false
  end
  if known == GENERIC_PAGED and pending and nt.NT_SUCCESS(cs) then
    s.moved[key] = nil
  end
  if pending and not put_back() then
    ksi.trace('page %d of 0x%x not put back', original, a)
    if known == GENERIC_PAGED then
      s.pmbus[key] = GENERIC
    end
    all(nt.STATUS_DEVICE_CONFIGURATION_ERROR)
    return true
  end
  if not nt.NT_SUCCESS(cs) then
    all(cs)
    return true
  end
  return stop
end

-- A DDR5 hub found off page 0 written back to page 0: a status, the value
-- (MR11 at the end, MR11 as found in bits 15:8, bit 16 when the hub was moved
-- and its type read after) and whether the read stops.
local function hub_page(s, a, xfer)
  local es, found, abort = xfer(s, a, HUB_MR11, 0)
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  local same = found | (found << 8)
  if found & HUB_PAGE_MASK == 0 or found & HUB_WIDE ~= 0 then
    return es, same, false
  end
  if s.kind == KIND_INTEL and s.hostc & SPD_WRITE_DISABLE ~= 0 then
    return es, same, false
  end
  local id
  es, id, abort = xfer(s, a, 0x00, 1)
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  if id == 0 then
    local more
    es, more, abort = xfer(s, a, 0x03, 1)
    if not nt.NT_SUCCESS(es) then
      return es, 0, abort
    end
    if more ~= 0 then
      return es, same, false
    end
  elseif id ~= HUB_TYPE then
    return es, same, false
  end
  local armed = true
  local guard <close> = setmetatable({}, {
    __close = function()
      if armed then
        xfer(s, a, HUB_MR11, 0, found)
      end
    end,
  })
  local ws, _, wabort = xfer(s, a, HUB_MR11, 0, found & ~HUB_PAGE_MASK)
  if not nt.NT_SUCCESS(ws) then
    armed = false
    return ws, 0, wabort
  end
  local now
  es, now, abort = xfer(s, a, HUB_MR11, 0)
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  if now & HUB_PAGE_MASK ~= 0 then
    armed = false
    return es, now | (found << 8), false
  end
  es, id, abort = xfer(s, a, 0x00, 1)
  if not nt.NT_SUCCESS(es) then
    return es, 0, abort
  end
  armed = false
  if id ~= HUB_TYPE then
    ws, _, wabort = xfer(s, a, HUB_MR11, 0, found)
    if not nt.NT_SUCCESS(ws) then
      return ws, 0, wabort
    end
    return ws, same, false
  end
  return es, now | (found << 8) | 0x10000, false
end

-- Entry i's transfer, or the paged entries of one address and page from i on
-- under one select: each status and value (a block's byte count) in output,
-- whether the read stops and the last entry done.
local function transfer(s, entries, i, xfer, output)
  local e = entries[i]
  if e[3] == 3 or e[3] == 4 then
    local last = i
    while last < #entries do
      local n = entries[last + 1]
      if not n.allowed or (n[3] ~= 3 and n[3] ~= 4) or n[1] ~= e[1] or n[4] ~= e[4] then
        break
      end
      last = last + 1
    end
    return paged(s, entries, i, last, xfer, output), last
  end
  if e[3] == HUB_PAGE then
    local es, value, abort = hub_page(s, e[1], xfer)
    output[i] = { es, value }
    return abort, i
  end
  if e.hub then
    if s.hubs[e.hub] == nil then
      local ts, id, tabort = xfer(s, e.hub, 0x00, 1)
      if not nt.NT_SUCCESS(ts) then
        output[i] = { ts, 0 }
        return tabort, i
      end
      s.hubs[e.hub] = id == HUB_TYPE
    end
    if not s.hubs[e.hub] then
      output[i] = { nt.STATUS_ACCESS_DENIED, 0 }
      return false, i
    end
  end
  local es, value, abort, block = xfer(s, e[1], e[2], e[3])
  if block then
    e.block = block
    value = #block
  end
  output[i] = { es, value }
  return abort, i
end

-- A status and a value per entry (a block's byte count), then each block's
-- bytes in entry order.
local function packed(entries, output)
  local records = {}
  local blocks = {}
  for i, o in ipairs(output) do
    records[i] = string.pack('<i4I4', o[1], o[2])
    if nt.NT_SUCCESS(o[1]) and entries[i].block then
      blocks[#blocks + 1] = entries[i].block
    end
  end
  return table.concat(records) .. table.concat(blocks)
end

-- The host status found at entry: nil to go on, or STATUS_RETRY. A block read
-- left with a byte waiting is killed once seen unchanged a second apart.
local function i801_abandoned(s, sts)
  local k = s.kept
  if sts & 0x81 ~= 0x81 then
    if k then
      k.abandoned = nil
    end
    if sts & 0x01 ~= 0 then
      return nt.STATUS_RETRY
    end
    return nil
  end
  if not k then
    return nt.STATUS_RETRY
  end
  local address = host_in(s, HST_ADD)
  local count = host_in(s, HST_DAT0)
  local a = k.abandoned
  if not (a and a.address == address and a.count == count) then
    k.abandoned = { time = ksi.time(), address = address, count = count }
    return nt.STATUS_RETRY
  end
  if ksi.time() - a.time < STALE_MIN then
    return nt.STATUS_RETRY
  end
  ksi.trace('a block read to 0x%x left with %d bytes is killed', address, count)
  i801_kill(s)
  k.abandoned = nil
  if host_in(s, HST_STS) & 0x01 ~= 0 then
    return nt.STATUS_RETRY
  end
  return nil
end

local function i801_read(s, entries, port)
  s.cmd, s.bar, s.hostc = i801_host(s)
  if not s.cmd then
    ksi.trace('host configuration reads all ones')
    return nt.STATUS_DEVICE_NOT_READY
  end
  local lines = I801_READS[port]
  local allowed = 0
  for _, e in ipairs(entries) do
    e.allowed = lines and permitted(lines, e[1], e[2], e[3])
      or (port == 0 and permitted(PMBUS_READS, e[1], e[2], e[3]))
      or hub_allowed(lines, e)
      or sensor_allowed(lines, e)
    if e.allowed then
      allowed = allowed + 1
    else
      ksi.trace('0x%x command 0x%x protocol %d is not permitted', e[1], e[2], e[3])
    end
  end
  if allowed == 0 then
    local denied = {}
    for i = 1, #entries do
      denied[i] = string.pack('<i4I4', nt.STATUS_ACCESS_DENIED, 0)
    end
    return nt.STATUS_SUCCESS, table.concat(denied)
  end
  local st = i801_open(s)
  if not nt.NT_SUCCESS(st) then
    return st
  end

  local putback <close> = setmetatable({}, {
    __close = function()
      if s.owned or s.killing then
        settle(s, 0)
      end
      if s.owned or (s.claim and s.claim & 0x40 == 0) then
        i801_release(s)
      end
    end,
  })
  poll(25, 80, 1, IN_USE_WAIT_MS, function()
    uninterrupted(function()
      s.claim = host_in(s, HST_STS)
    end)
    return s.claim & 0x40 == 0
  end)
  if s.claim & 0x40 ~= 0 then
    local refused = i801_abandoned(s, host_in(s, HST_STS))
    if refused then
      ksi.trace('the host is in use')
      return refused
    end
    ksi.trace('the host was left in use')
    s.owned = true
  else
    s.owned = true
    local refused = i801_abandoned(s, host_in(s, HST_STS))
    if refused then
      ksi.trace('the host is busy')
      return refused
    end
  end

  local output = {}
  local stopped
  local i = 1
  while i <= #entries do
    local e = entries[i]
    local last = i
    if not e.allowed then
      output[i] = { nt.STATUS_ACCESS_DENIED, 0 }
    elseif stopped then
      output[i] = { nt.STATUS_CANCELLED, 0 }
    elseif not i801_confirm(s) then
      ksi.trace('the host changed before entry %d', i)
      output[i] = { nt.STATUS_RETRY, 0 }
      stopped = true
    else
      stopped, last = transfer(s, entries, i, i801_xfer, output)
    end
    i = last + 1
  end

  if not i801_confirm(s) then
    ksi.trace('the host changed during the read')
    for _, o in ipairs(output) do
      if nt.NT_SUCCESS(o[1]) or o[1] == nt.STATUS_NO_SUCH_DEVICE then
        o[1], o[2] = nt.STATUS_DEVICE_NOT_READY, 0
      end
    end
  end

  return nt.STATUS_SUCCESS, packed(entries, output)
end

-- Reads bytes, words and blocks from devices on the host's SMBus port.
function read(input)
  if #input < 12 or (#input - 8) % 4 ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local locator, word = string.unpack('<I4I4', input)
  local port, group = word & 0xff, word >> 8
  if group > GROUP_MAX then
    ksi.trace('group %d', group)
    return nt.STATUS_INVALID_PARAMETER
  end
  local entries = {}
  for i = 1, (#input - 8) // 4 do
    local address, command, protocol, page = string.unpack('<I1I1I1I1', input, 9 + (i - 1) * 4)
    if
      address > 0x7f
      or protocol > 5
      or page > ((protocol == 3 or protocol == 4) and PAGE_MAX or 0)
    then
      ksi.trace('entry %d malformed', i)
      return nt.STATUS_INVALID_PARAMETER
    end
    entries[i] = { address, command, protocol, page }
  end

  local lock <close>, failed = ksi.lock('smbus')
  if not lock then
    ksi.trace('the smbus lock was not taken: 0x%x', failed)
    return failed
  end

  local s, refused = session(locator)
  if not s then
    return refused
  end
  local closer <close> = (not s.kept) and s.device or nil
  local mux
  if group ~= 0 then
    mux = mux_row(s)
    if not mux or group > #mux[4] or port ~= 0 then
      ksi.trace('group %d on port %d has no bus switch channel', group, port)
      return nt.STATUS_INVALID_PARAMETER
    end
  end
  s.pmbus_port = port
  s.hubs = {}
  s.pmbus = {}
  s.moved = {}
  s.negatives = {}
  if s.kept then
    s.kept.pmbus = s.kept.pmbus or {}
    s.pmbus = s.kept.pmbus
    s.kept.moved = s.kept.moved or {}
    s.moved = s.kept.moved
    s.kept.negatives = s.kept.negatives or {}
    s.negatives = s.kept.negatives
  end
  if s.kind == KIND_INTEL then
    return i801_read(s, entries, port)
  end
  s.port = port

  local lines = s.host.reads[port]
  local allowed = 0
  for _, e in ipairs(entries) do
    if mux then
      e.allowed = (e[1] >= 0x18 and e[1] <= 0x1f or e[1] >= 0x48 and e[1] <= 0x57)
          and (lines and permitted(lines, e[1], e[2], e[3]) or hub_allowed(lines, e))
        or sensor_allowed(lines, e)
    else
      e.allowed = lines and permitted(lines, e[1], e[2], e[3])
        or (lines and port == 0 and permitted(PMBUS_READS, e[1], e[2], e[3]))
        or hub_allowed(lines, e)
        or sensor_allowed(lines, e)
    end
    if e.allowed then
      allowed = allowed + 1
    else
      ksi.trace('0x%x command 0x%x protocol %d is not permitted', e[1], e[2], e[3])
    end
  end
  if allowed == 0 then
    local denied = {}
    for i = 1, #entries do
      denied[i] = string.pack('<i4I4', nt.STATUS_ACCESS_DENIED, 0)
    end
    return nt.STATUS_SUCCESS, table.concat(denied)
  end

  local view <close> = setmetatable({}, {
    __close = function()
      if s.view then
        close_view(s, s.view)
      end
    end,
  })
  local st = open_host(s)
  if not nt.NT_SUCCESS(st) then
    return st
  end

  local l = s.layout
  local isa <close>, isaFailed = pair_lock(s)
  if isa == nil then
    ksi.trace('the isa lock was not taken: 0x%x', isaFailed)
    return isaFailed
  end
  s.isa_held = isa ~= false
  local putback <close> = setmetatable({}, {
    __close = function(_, err)
      if err and s.owned then
        settle(s, 0x1e)
      end
      if err and (s.owned or (s.requested and host_in(s, SMB_CTL) & 0x10 ~= 0)) then
        release(s)
      end
    end,
  })
  local found, moved
  -- The bus switch written back to the channel found and read back.
  local function mux_put_back()
    local back
    for try = 1, PUT_BACK_TRIES do
      if try > 1 then
        ksi.stall(100)
      end
      local ws = fch_xfer(s, mux[3], 0x00, 0, found)
      local rs, now = fch_xfer(s, mux[3], 0x00, RECEIVE_BYTE)
      back = nt.NT_SUCCESS(ws) and nt.NT_SUCCESS(rs) and now == found
      if back then
        break
      end
    end
    moved = false
    return back
  end
  local muxback <close> = setmetatable({}, {
    __close = function()
      if moved then
        mux_put_back()
      end
    end,
  })
  if l.flags & FLAG_NO_SEMAPHORE == 0 then
    local ctl = host_in(s, SMB_CTL)
    if ctl & 0x10 ~= 0 then
      ksi.trace('the host semaphore is taken')
      return nt.STATUS_RETRY
    end
    local granted = false
    for _ = 1, 5 do
      s.requested = true
      host_out(s, SMB_CTL, ctl | 0x10)
      ctl = host_in(s, SMB_CTL)
      if ctl & 0x10 ~= 0 then
        granted = true
        break
      end
      ksi.sleep(1)
    end
    if not granted then
      ksi.trace('the host semaphore was not granted')
      s.requested = false
      return nt.STATUS_RETRY
    end
  end
  s.owned = true

  local status = nt.STATUS_SUCCESS
  local keep = false
  local acquired = false
  repeat
    local sts = host_in(s, HST_STS)
    if sts & 0x01 ~= 0 then
      ksi.trace('the host is busy')
      status = nt.STATUS_RETRY
      break
    end
    if s.pm_open then
      local sel
      st, sel = pm_in(s, s.pm_select)
      if st ~= OK then
        keep = st == NOT_READY
        status = pm_failed(st, s.pm_select)
        break
      end
      s.original_port = (sel & l.select_mask) >> l.select_shift
      if s.original_port ~= port then
        if l.flags & FLAG_KEEP_PORT ~= 0 then
          keep = true
          ksi.trace('the row keeps port %d', s.original_port)
          status = nt.STATUS_NOT_SUPPORTED
          break
        end
        s.port_changed = true
        st = select_port(s, port)
        if st ~= OK then
          keep = st == NOT_READY
          status = pm_failed(st, s.pm_select)
          break
        end
      end
    end
    sts = host_in(s, HST_STS)
    if sts & 0x01 ~= 0 then
      ksi.trace('the host is busy')
      status = nt.STATUS_RETRY
      break
    end
    acquired = true
  until true

  local output = {}
  local function all(to)
    for i, e in ipairs(entries) do
      if e.allowed then
        output[i] = { to, 0 }
      end
    end
  end
  local failed
  local value = mux and mux[4][group]
  if acquired and mux then
    failed, found = fch_xfer(s, mux[3], 0x00, RECEIVE_BYTE)
    if nt.NT_SUCCESS(failed) then
      failed = nil
      if found ~= value then
        moved = true
        local ws = fch_xfer(s, mux[3], 0x00, 0, value)
        local now
        if nt.NT_SUCCESS(ws) then
          ws, now = fch_xfer(s, mux[3], 0x00, RECEIVE_BYTE)
        end
        if not nt.NT_SUCCESS(ws) or now ~= value then
          ksi.trace('the bus switch did not take channel 0x%x', value)
          mux_put_back()
          failed = ws
          if nt.NT_SUCCESS(ws) then
            failed = nt.STATUS_DEVICE_DATA_ERROR
          end
        end
      end
    end
  end
  if failed then
    for i, e in ipairs(entries) do
      output[i] = { failed, 0 }
      if not e.allowed then
        output[i][1] = nt.STATUS_ACCESS_DENIED
      end
    end
  elseif acquired then
    local stopped
    local i = 1
    while i <= #entries do
      local e = entries[i]
      local last = i
      if not e.allowed then
        output[i] = { nt.STATUS_ACCESS_DENIED, 0 }
      elseif stopped then
        output[i] = { nt.STATUS_CANCELLED, 0 }
      elseif (not s.pm_open or s.view) and confirm(s) ~= OK then
        ksi.trace('the host changed before entry %d', i)
        output[i] = { nt.STATUS_RETRY, 0 }
        stopped = true
      else
        stopped, last = transfer(s, entries, i, fch_xfer, output)
      end
      i = last + 1
    end

    if mux then
      local ms, now = fch_xfer(s, mux[3], 0x00, RECEIVE_BYTE)
      if nt.NT_SUCCESS(ms) and now ~= value then
        ksi.trace('another agent moved the bus switch to 0x%x', now)
        moved = false
        all(nt.STATUS_RETRY)
      elseif moved and not mux_put_back() then
        ksi.trace('the bus switch was not put back to 0x%x', found)
        all(nt.STATUS_DEVICE_CONFIGURATION_ERROR)
      elseif not nt.NT_SUCCESS(ms) then
        all(ms)
      end
    end

    local cs = confirm(s)
    if cs ~= OK then
      ksi.trace('the host changed during the read')
      local to = cs == MOVED and nt.STATUS_RETRY or nt.STATUS_DEVICE_NOT_READY
      for _, o in ipairs(output) do
        if nt.NT_SUCCESS(o[1]) or o[1] == nt.STATUS_NO_SUCH_DEVICE then
          o[1], o[2] = to, 0
        end
      end
    end
  end

  local bad = release(s)
  s.owned = false
  if bad and not keep then
    ksi.trace('the port select was not put back')
    status = nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  if not nt.NT_SUCCESS(status) then
    return status
  end

  return nt.STATUS_SUCCESS, packed(entries, output)
end
