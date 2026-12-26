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
-- Identifies a Super I/O chip at a configuration port and reads its hardware
-- monitor registers. The chips and registers each row permits are listed
-- below.
--

local nt = require('nt')

local FAMILY_NUVOTON = 1
local FAMILY_NCT668X = 2
local FAMILY_ITE = 3
local FAMILY_FINTEK = 4
local FAMILY_SMSC = 5
local FAMILY_SCH56XX = 6

-- Slots 2 and 3 are the SMSC strap ports, probed only where the firmware
-- reserves them (claimed).
local SLOTS = { [0] = 0x2e, [1] = 0x4e, [2] = 0x162e, [3] = 0x164e }
local STRAPS = { [0x162e] = true, [0x164e] = true }

local CHASSIS = { { 0x01, 0x07 }, { 0x0f, 0x1d } }

local BASE_MIN = 0x0100
local BASE_LAST = 0x0ccf

local EXIT_NONE = 0
local EXIT_KEY_AA = 1
local EXIT_CONFIG_02 = 2

local BANK = 0x4e
local PAGE_FREE = 0xff
local PAGE_WAIT = 600000
local MAILBOX_READ = 0x02
local MAILBOX_SPINS = 64
local MAILBOX_NAPS = 32
local EC_RESTORE_MAX = 3
-- The SMBus host of the monitor's logical device, at its second base.
local MASTER_BASE_REGISTER = 0x62
local MASTER_EXTENT = 0x10
local MASTER_DATA = 0x00
local MASTER_OPERATION = 0x02
local MASTER_INDEX = 0x03
local MASTER_CONTROL = 0x04
local MASTER_ADDRESS = 0x05
local MASTER_ERROR = 0x09
local MASTER_STATUS = 0x0e
local MASTER_READ_BYTE = 0x00
local MASTER_READ_WORD = 0x01
local MASTER_WRITE_BYTE = 0x08
local MASTER_START = 0x80
local MASTER_RESET = 0x40
local MASTER_EMPTY = 0x01
local MASTER_FULL = 0x02
local MASTER_ACTIVE = 0x04
local MASTER_NO_ACK = 0x20
local MASTER_WAIT_MAX = 35
local MASTER_SPIN = 25
local MASTER_SPINS_MAX = 80
local MASTER_DRAIN_MAX = 32
local STALE_MIN = 10000000
local REQUEST_CONTROL = 0x0460
local REQUEST_OPERATION = 0x0463
local REQUEST_ADDRESS = 0x0465
local REQUEST_COMMAND = 0x0466
local REQUEST_DATA_OUT = 0x0470
local REQUEST_DATA = 0x04b0
local REQUEST_RESULT = 0x0402
local REQUEST_PREPARE = 0x88
local REQUEST_START = 0xc0
local REQUEST_PREPARING = 0x08
local REQUEST_RUNNING = 0x40
local REQUEST_READ_BYTE = 0x82
local REQUEST_READ_WORD = 0x83
local REQUEST_READ_BLOCK = 0x84
local REQUEST_WRITE_BYTE = 0x02
local REQUEST_PREPARE_MAX = 10
local REQUEST_WAIT_MAX = 35
local REQUEST_SPIN = 100
local REQUEST_SPINS_MAX = 20
local REQUEST_BLOCK_MAX = 32
-- The only paged registers written, with the values each may take (true: any).
local REQUEST_WRITES = {
  [REQUEST_CONTROL] = { [REQUEST_PREPARE] = true, [REQUEST_START] = true },
  [REQUEST_OPERATION] = {
    [REQUEST_READ_BYTE] = true,
    [REQUEST_READ_WORD] = true,
    [REQUEST_READ_BLOCK] = true,
    [REQUEST_WRITE_BYTE] = true,
  },
  [REQUEST_ADDRESS] = true,
  [REQUEST_COMMAND] = true,
  [REQUEST_DATA_OUT] = true,
}
local BUS_MASTER = 1
local BUS_REQUEST = 2
local BUS_PAGE = 0x00
local BUS_PAGE_MAX = 3
local BUS_MISSES_MAX = 3
local BUS_ADDRESSES_MAX = 4
local BUS_PUT_BACK_TRIES = 10
-- Reads by host kind: commands, then byte, word, block, paged word and byte.
local BUS_READS = {
  [BUS_MASTER] = {
    { 0x98, 0x98, true, false, false, false, false },
    { 0x99, 0x9a, false, true, false, false, false },
    { 0xad, 0xad, false, true, false, false, false },
    { 0x20, 0x20, false, false, false, false, true },
    { 0x88, 0x8f, false, false, false, true, false },
    { 0x96, 0x97, false, false, false, true, false },
  },
  [BUS_REQUEST] = {
    { 0x98, 0x98, true, false, false, false, false },
    { 0x99, 0x9a, false, false, true, false, false },
    { 0xad, 0xad, false, false, true, false, false },
    { 0x20, 0x20, false, false, false, false, true },
    { 0x88, 0x8f, false, false, false, true, false },
    { 0x96, 0x97, false, false, false, true, false },
  },
}
-- Regulators by word (a block's count and first byte); false takes any.
local BUS_WORD_DEVICES = {
  { false, 0x5202, 0x6c02, false },
  { 0x33, false, false, { 0x8101, 0x8102 } },
}
-- Regulators by IC_DEVICE_ID block, with the revision when it must match.
local BUS_DEVICES = {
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
-- Boards with a chip bus: board list, kind, chip family and IDs, addresses.
local BUS_BOARDS = {
  {
    maker = 'ASROCK',
    products = { 'B550 STEEL LEGEND' },
    kind = BUS_MASTER,
    family = FAMILY_NUVOTON,
    first = 0xd428,
    last = 0xd42f,
    addresses = { 0x60 },
  },
  {
    maker = 'ASROCK',
    products = { 'Z690 EXTREME' },
    kind = BUS_MASTER,
    family = FAMILY_NUVOTON,
    first = 0xd428,
    last = 0xd42f,
    addresses = { 0x60, 0x61 },
  },
  {
    maker = 'MICRO-STAR',
    products = { 'MEG Z790 GODLIKE MAX (MS-7D85)' },
    kind = BUS_REQUEST,
    family = FAMILY_NCT668X,
    first = 0xd590,
    last = 0xd59f,
    addresses = { 0x60 },
  },
}
-- A count of FFh raises the divisor a step, 1.5 s apart, and halves the limit.
local DIVISOR_MAX = 7
local DIVISOR_INTERVAL = 15000000
local DIVISOR_ORDER = { 0x005d, 0x004c, 0x0047, 0x004b, 0x0059 }
local LIMIT_MIN = 2
local LIMIT_NONE = 0xff
local MODE_SPEED_CRUISE = 2
local DIVISOR_EXCLUDED = {
  maker = 'ASUS',
  contains = true,
  products = { 'P7P55', 'SABERTOOTH 55', 'P7H57', 'P7F7' },
}

local kept = {}
-- The EC access bits a call cleared and could not set again, by port; kept
-- apart from the identification, which a failed call forgets.
local owed = {}

local function ite_monitor()
  return {
    ids = { { 0x58, 0x90, 0x7f } },
    bank = { 0x06, 0xe0 },
    reads = {
      { 0x00, 0x2 },
      { 0x06, 0x1 },
      { 0x0b, 0x5 },
      { 0x13, 0x8 },
      { 0x1e, 0x2 },
      { 0x20, 0x10 },
      { 0x4c, 0x2 },
      { 0x51, 0x1 },
      { 0x56, 0x4 },
      { 0x60, 0x20 },
      { 0x80, 0x4 },
      { 0x92, 0x3 },
      { 0xa0, 0x10 },
    },
  }
end

local NOISE_BOARDS = {
  maker = 'GIGABYTE',
  products = {
    'X870E AORUS MASTER',
    'X870E AORUS PRO',
    'X870E AORUS PRO ICE',
    'X870E AORUS XTREME AI TOP',
    'X870 AORUS ELITE WIFI7',
    'X870 AORUS ELITE WIFI7 ICE',
    'X570 AORUS MASTER',
    'X570 AORUS PRO',
    'X570 AORUS ULTRA',
    'B550 AORUS MASTER',
    'Z790 AORUS PRO X WIFI7',
    'Z690 AORUS PRO',
    'Z690 AORUS MASTER',
  },
}

-- Input 3 becomes the noise sensor; 23h is refused if the write does not hold.
local NOISE_INPUT = {
  ldn = 0x07,
  reg = 0x2c,
  mask = 0x01,
  set = false,
  boards = NOISE_BOARDS,
  denies = 0x23,
}

local ITE_ROWS = {
  {
    chips = {
      0x8705,
      0x8712,
      0x8716,
      0x8718,
      0x8720,
      0x8721,
      0x8726,
      0x8728,
      0x8732,
      0x8771,
      0x8772,
      0x8781,
      0x8782,
      0x8783,
      0x8786,
      0x8603,
      0x8613,
      0x8620,
      0x8622,
      0x8623,
      0x8625,
      0x8628,
      0x8631,
      0x8638,
      0x8637,
      0x8655,
      0x8665,
      0x8686,
      0x8688,
      0x8606,
      0x8607,
      0x8736,
      0x8738,
      0x8785,
    },
    ldn = 0x04,
    exit = EXIT_CONFIG_02,
    bank_mask = 0,
    monitor = ite_monitor,
  },
  {
    chips = {
      0x8689,
      0x8696,
      0x8698,
    },
    ldn = 0x04,
    exit = EXIT_CONFIG_02,
    bank_mask = 0,
    -- BAh, and 7Ah of bank 2 (the bank in the high byte).
    monitor = function()
      local monitor = ite_monitor()
      monitor.reads[#monitor.reads + 1] = { 0xba, 0x1 }
      monitor.reads[#monitor.reads + 1] = { 0x027a, 0x1 }
      return monitor
    end,
  },
  {
    chips = { 0x8790 },
    ldn = 0x04,
    exit = EXIT_NONE,
    bank_mask = 0,
    monitor = ite_monitor,
  },
  {
    chips = { 0x8733, 0x8695 },
    ldn = 0x04,
    exit = EXIT_NONE,
    bank_mask = 0,
    monitor = ite_monitor,
    config_sets = { NOISE_INPUT },
  },
}

-- The ITE chips whose monitor register 06h selects a bank in bits 7:5.
local ITE_BANKED = {
  [0x8625] = true,
  [0x8655] = true,
  [0x8665] = true,
  [0x8686] = true,
  [0x8688] = true,
  [0x8689] = true,
  [0x8696] = true,
  [0x8698] = true,
}

-- The bits of LDN 04h register F3h through which the embedded controller
-- reaches the monitor, by ITE chip.
local ITE_EC_ACCESS = {
  [0x8622] = 0x06,
  [0x8625] = 0x06,
  [0x8686] = 0x06,
  [0x8688] = 0x06,
  [0x8689] = 0x06,
  [0x8696] = 0x06,
  [0x8698] = 0x06,
  [0x8655] = 0x04,
  [0x8665] = 0x04,
}

local ASROCK_BOARDS = {
  maker = 'ASROCK',
  products = {
    'Z270M PRO4',
    'H270M PRO4',
    'B250M PRO4',
    'H270M PERFORMANCE',
    'Z370M PRO4',
  },
}

-- The monitor device switched on where firmware leaves it off.
local MONITOR_ENABLE = {
  ldn = 0x0b,
  reg = 0x30,
  mask = 0x01,
  set = true,
  boards = ASROCK_BOARDS,
}

-- The monitor's I/O space unlocked.
local IO_UNLOCK = {
  reg = 0x28,
  mask = 0x10,
  set = false,
  ids = { 0xc8, 0xc9, 0xca, 0xd1, 0xd3, 0xd4, 0xd8 },
}

local function w83627thf_monitor()
  return {
    ids = {
      { 0x804f, 0x5c, 0x5c },
      { 0x004f, 0xa3, 0xa3 },
    },
    reads = {
      { 0x004f, 0x1 },
      { 0x804f, 0x1 },
      { 0x0000, 0x5 },
      { 0x0010, 0x3 },
      { 0x0018, 0x1 },
      { 0x0020, 0x1e },
      { 0x0040, 0x1 },
      { 0x0047, 0x5 },
      { 0x0056, 0x4 },
      { 0x005d, 0x1 },
      { 0x0076, 0x1 },
      { 0x0150, 0x7 },
      { 0x0250, 0x7 },
      { 0x0453, 0x1 },
      { 0x0459, 0x3 },
      { 0x0550, 0x2 },
      { 0x0554, 0x4 },
    },
  }
end

local function w836_monitor()
  return {
    ids = {
      { 0x804f, 0x5c, 0x5c },
      { 0x004f, 0xa3, 0xa3 },
    },
    reads = {
      { 0x004f, 0x1 },
      { 0x804f, 0x1 },
      { 0x0000, 0x18 },
      { 0x0020, 0x20 },
      { 0x0047, 0x6 },
      { 0x0059, 0x1 },
      { 0x005d, 0x1 },
      { 0x0060, 0xd },
      { 0x007c, 0x3 },
      { 0x0150, 0x7 },
      { 0x0250, 0x7 },
      { 0x0454, 0x3 },
      { 0x0459, 0x3 },
      { 0x0550, 0x4 },
      { 0x062b, 0x4 },
    },
  }
end

-- Fan inputs: count, divisor fields, limit, output mode and input test.
local W836_FAN1 = {
  count = 0x0028,
  low = { 0x0047, 0x30, 4 },
  high = { 0x005d, 0x20 },
  limit = 0x003b,
  mode = { 0x0004, 2 },
}
local W836_FAN2 = {
  count = 0x0029,
  low = { 0x0047, 0xc0, 6 },
  high = { 0x005d, 0x40 },
  limit = 0x003c,
  mode = { 0x0004, 4 },
}
local W836_FAN3 = {
  count = 0x002a,
  low = { 0x004b, 0xc0, 6 },
  high = { 0x005d, 0x80 },
  limit = 0x003d,
  mode = { 0x0012, 1 },
}
local W836_FAN4 = {
  count = 0x003f,
  low = { 0x0059, 0x03, 0 },
  high = { 0x004c, 0x80 },
  limit = 0x003e,
  mode = { 0x0062, 4 },
  present = { 0x0047, 0x04, 0x04 },
  pin = 4,
}
local W836_HG_FAN4 = {
  count = 0x003f,
  low = { 0x0059, 0x03, 0 },
  high = { 0x004c, 0x80 },
  limit = 0x003e,
  present = { 0x0047, 0x04, 0x04 },
  pin = 4,
}
local W836_FAN5 = {
  count = 0x0553,
  low = { 0x0059, 0x0c, 2 },
  high = { 0x0059, 0x80 },
  limit = 0x055c,
  present = { 0x0047, 0x02, 0x00 },
  pin = 5,
}
local W836_FANS = { W836_FAN1, W836_FAN2, W836_FAN3, W836_FAN4, W836_FAN5 }
-- The configuration bits that make fan pins 4 and 5 inputs.
local W836_PINS = { [4] = { 0x29, 0x06, 0x00 }, [5] = { 0x24, 0x02, 0x00 } }
local W836_HG_PINS = { [4] = { 0x27, 0x40, 0x40 }, [5] = { 0x27, 0x20, 0x20 } }
local W836_CONTROL = { 0x0047, 0x01 }

-- The global configuration registers identify returns, by chip ID, each with
-- its mask and its place in the field.
local NCT5525_CONFIG = {}
for _, first in ipairs({ 0xd290, 0xd2b0 }) do
  for id = first, first + 7 do
    NCT5525_CONFIG[id] = { { 0x1b, 0x03, 0 }, { 0x2a, 0x01, 2 } }
  end
end

local NUVOTON_ROWS = {
  {
    chips = {
      0xc450,
      0xc451,
      0xc452,
      0xc453,
      0xc454,
      0xc455,
      0xc456,
      0xc457,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x80fe, 0x5c, 0x5c },
          { 0x00fe, 0xa3, 0xa3 },
        },
        reads = {
          { 0x00fe, 0x1 },
          { 0x80fe, 0x1 },
          { 0x0000, 0x1c },
          { 0x0020, 0x6 },
          { 0x0030, 0x6 },
          { 0x004a, 0x3 },
          { 0x0051, 0x4 },
          { 0x0059, 0x10 },
          { 0x006b, 0x1 },
          { 0x007d, 0x1 },
          { 0x0090, 0x14 },
          { 0x00b0, 0xd },
          { 0x00c0, 0x18 },
          { 0x00e0, 0x6 },
          { 0x00f3, 0x1 },
          { 0x00f6, 0x1 },
          { 0x0110, 0xe },
          { 0x0120, 0xe },
          { 0x0130, 0xe },
          { 0x0160, 0xe },
          { 0x0170, 0xe },
          { 0x0180, 0xe },
          { 0x0204, 0x2 },
          { 0x0300, 0xa },
          { 0x0311, 0x3 },
          { 0x0318, 0x2 },
          { 0x0460, 0x4 },
        },
      }
    end,
  },
  {
    chips = {
      0xd280,
      0xd281,
      0xd282,
      0xd283,
      0xd284,
      0xd285,
      0xd286,
      0xd287,
      0xd2a0,
      0xd2a1,
      0xd2a2,
      0xd2a3,
      0xd2a4,
      0xd2a5,
      0xd2a6,
      0xd2a7,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x80fe, 0x5c, 0x5c },
          { 0x00fe, 0xa3, 0xa3 },
        },
        reads = {
          { 0x00fe, 0x1 },
          { 0x80fe, 0x1 },
          { 0x0000, 0x1c },
          { 0x0020, 0xa },
          { 0x0030, 0xa },
          { 0x004a, 0x3 },
          { 0x0051, 0x4 },
          { 0x0059, 0x4 },
          { 0x006b, 0x1 },
          { 0x0076, 0x1 },
          { 0x0090, 0x14 },
          { 0x00b0, 0xd },
          { 0x00c0, 0x18 },
          { 0x00d8, 0x2 },
          { 0x00e0, 0xa },
          { 0x00f3, 0x1 },
          { 0x00f5, 0x2 },
          { 0x0110, 0xe },
          { 0x0120, 0xe },
          { 0x0130, 0xe },
          { 0x0160, 0xe },
          { 0x0170, 0xe },
          { 0x0180, 0xe },
          { 0x0190, 0xe },
          { 0x01a0, 0xe },
          { 0x01d0, 0x8 },
          { 0x01e0, 0x8 },
          { 0x0204, 0x2 },
          { 0x0300, 0xa },
          { 0x0311, 0x3 },
          { 0x0318, 0x2 },
          { 0x0460, 0x4 },
        },
      }
    end,
  },
  {
    chips = {
      0xd290,
      0xd291,
      0xd292,
      0xd293,
      0xd294,
      0xd295,
      0xd296,
      0xd297,
      0xd2b0,
      0xd2b1,
      0xd2b2,
      0xd2b3,
      0xd2b4,
      0xd2b5,
      0xd2b6,
      0xd2b7,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    config_read = NCT5525_CONFIG,
    monitor = function()
      return {
        ids = {
          { 0x80fe, 0x5c, 0x5c },
          { 0x00fe, 0xa3, 0xa3 },
        },
        reads = {
          { 0x00fe, 0x1 },
          { 0x80fe, 0x1 },
          { 0x0001, 0x3 },
          { 0x0005, 0x5 },
          { 0x0010, 0x3 },
          { 0x0018, 0x2 },
          { 0x0020, 0x4 },
          { 0x0028, 0x2 },
          { 0x004a, 0x2 },
          { 0x0059, 0x4 },
          { 0x00b0, 0x3 },
          { 0x0110, 0x1 },
          { 0x0120, 0x1 },
          { 0x01a9, 0x1 },
        },
      }
    end,
  },
  {
    chips = {
      0xb470,
      0xb471,
      0xb472,
      0xb473,
      0xb474,
      0xb475,
      0xb476,
      0xb477,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0004, 0x1 },
          { 0x0011, 0x1 },
          { 0x0012, 0x1 },
          { 0x0020, 0x8 },
          { 0x005d, 0x2 },
          { 0x0073, 0x6 },
          { 0x0150, 0x7 },
          { 0x0250, 0x7 },
          { 0x0454, 0x3 },
          { 0x0459, 0x3 },
          { 0x0506, 0x2 },
          { 0x0550, 0x3 },
          { 0x0621, 0xe },
          { 0x0630, 0xa },
          { 0x0641, 0x4 },
          { 0x0656, 0xa },
          { 0x0661, 0x4 },
          { 0x0669, 0x2 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xc330,
      0xc331,
      0xc332,
      0xc333,
      0xc334,
      0xc335,
      0xc336,
      0xc337,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0004, 0x1 },
          { 0x0011, 0x1 },
          { 0x0020, 0x8 },
          { 0x005d, 0x2 },
          { 0x0073, 0x6 },
          { 0x0150, 0x7 },
          { 0x0250, 0x7 },
          { 0x0401, 0x4 },
          { 0x0409, 0x10 },
          { 0x0454, 0x3 },
          { 0x0459, 0x3 },
          { 0x0460, 0x4 },
          { 0x0550, 0x3 },
          { 0x0621, 0xe },
          { 0x0630, 0xa },
          { 0x0644, 0x6 },
          { 0x0656, 0xa },
          { 0x0720, 0x1 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xc560,
      0xc561,
      0xc562,
      0xc563,
      0xc564,
      0xc565,
      0xc566,
      0xc567,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0011, 0x1 },
          { 0x0013, 0x1 },
          { 0x0015, 0x1 },
          { 0x0027, 0x1 },
          { 0x005d, 0x2 },
          { 0x0073, 0xc },
          { 0x0150, 0x2 },
          { 0x0409, 0x10 },
          { 0x0459, 0x3 },
          { 0x0460, 0x4 },
          { 0x0470, 0x2 },
          { 0x0480, 0xf },
          { 0x0490, 0x7 },
          { 0x04b0, 0xc },
          { 0x04c0, 0x10 },
          { 0x0568, 0x1 },
          { 0x0621, 0x6 },
          { 0x0720, 0x1 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
          { 0x0800, 0xa },
          { 0x0821, 0xc },
          { 0x0834, 0x2 },
          { 0x0900, 0xa },
          { 0x0921, 0xc },
          { 0x0934, 0x2 },
          { 0x0a00, 0xa },
          { 0x0a21, 0xc },
          { 0x0a34, 0x2 },
          { 0x0b00, 0xa },
          { 0x0b21, 0xc },
          { 0x0b34, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xc800,
      0xc801,
      0xc802,
      0xc803,
      0xc804,
      0xc805,
      0xc806,
      0xc807,
      0xc910,
      0xc911,
      0xc912,
      0xc913,
      0xc914,
      0xc915,
      0xc916,
      0xc917,
      0xd120,
      0xd121,
      0xd122,
      0xd123,
      0xd124,
      0xd125,
      0xd126,
      0xd127,
      0xd350,
      0xd351,
      0xd352,
      0xd353,
      0xd354,
      0xd355,
      0xd356,
      0xd357,
      0xd420,
      0xd421,
      0xd422,
      0xd423,
      0xd424,
      0xd425,
      0xd426,
      0xd427,
      0xd450,
      0xd451,
      0xd452,
      0xd453,
      0xd454,
      0xd455,
      0xd456,
      0xd457,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0011, 0x1 },
          { 0x0013, 0x1 },
          { 0x0015, 0x1 },
          { 0x0017, 0x1 },
          { 0x0027, 0x1 },
          { 0x0029, 0x1 },
          { 0x005d, 0x2 },
          { 0x0073, 0xc },
          { 0x0150, 0x2 },
          { 0x0409, 0x10 },
          { 0x0459, 0x3 },
          { 0x0460, 0x4 },
          { 0x0470, 0x2 },
          { 0x0480, 0xf },
          { 0x048f, 0x1 },
          { 0x0490, 0x7 },
          { 0x04b0, 0xc },
          { 0x04c0, 0x10 },
          { 0x04f0, 0x1 },
          { 0x0568, 0x1 },
          { 0x0621, 0x6 },
          { 0x045d, 0x1 },
          { 0x04a0, 0x1 },
          { 0x0670, 0x9 },
          { 0x0720, 0x2 },
          { 0x0c26, 0x5 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
          { 0x0800, 0xa },
          { 0x0821, 0xc },
          { 0x0834, 0x2 },
          { 0x0900, 0xa },
          { 0x0921, 0xc },
          { 0x0934, 0x2 },
          { 0x0a00, 0xa },
          { 0x0a21, 0xc },
          { 0x0a34, 0x2 },
          { 0x0b00, 0xa },
          { 0x0b21, 0xc },
          { 0x0b34, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xd428,
      0xd429,
      0xd42a,
      0xd42b,
      0xd42c,
      0xd42d,
      0xd42e,
      0xd42f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0011, 0x1 },
          { 0x0013, 0x1 },
          { 0x0015, 0x1 },
          { 0x0017, 0x1 },
          { 0x0027, 0x1 },
          { 0x0029, 0x1 },
          { 0x005d, 0x2 },
          { 0x0073, 0xc },
          { 0x00fb, 0x1 },
          { 0x0150, 0x2 },
          { 0x0400, 0x9 },
          { 0x0409, 0x10 },
          { 0x0419, 0x2 },
          { 0x0459, 0x3 },
          { 0x0460, 0x4 },
          { 0x0470, 0x2 },
          { 0x0480, 0xf },
          { 0x048f, 0x1 },
          { 0x04b0, 0xc },
          { 0x04c0, 0x10 },
          { 0x0568, 0x1 },
          { 0x0621, 0x6 },
          { 0x045d, 0x1 },
          { 0x0490, 0x7 },
          { 0x04a0, 0x3 },
          { 0x04f4, 0x2 },
          { 0x0670, 0xb },
          { 0x0720, 0x2 },
          { 0x0c26, 0x6 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
          { 0x0800, 0xa },
          { 0x0821, 0xc },
          { 0x0834, 0x2 },
          { 0x0900, 0xa },
          { 0x0921, 0xc },
          { 0x0934, 0x2 },
          { 0x0a00, 0xa },
          { 0x0a21, 0xc },
          { 0x0a34, 0x2 },
          { 0x0b00, 0xa },
          { 0x0b21, 0xc },
          { 0x0b34, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xd800,
      0xd801,
      0xd802,
      0xd803,
      0xd804,
      0xd805,
      0xd806,
      0xd807,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0xff,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0011, 0x1 },
          { 0x0013, 0x1 },
          { 0x0015, 0x1 },
          { 0x0017, 0x1 },
          { 0x0027, 0x1 },
          { 0x0029, 0x1 },
          { 0x005d, 0x2 },
          { 0x0073, 0xc },
          { 0x0150, 0x2 },
          { 0x0400, 0x9 },
          { 0x0409, 0x10 },
          { 0x0419, 0x2 },
          { 0x04f4, 0x2 },
          { 0x0720, 0x2 },
          { 0x0459, 0x3 },
          { 0x0460, 0x4 },
          { 0x0470, 0x6 },
          { 0x0480, 0xf },
          { 0x04b0, 0xc },
          { 0x04c0, 0x10 },
          { 0x0568, 0x1 },
          { 0x05b0, 0x7 },
          { 0x0621, 0x6 },
          { 0x045d, 0x1 },
          { 0x048f, 0x1 },
          { 0x0490, 0x7 },
          { 0x04a0, 0x3 },
          { 0x0670, 0xb },
          { 0x0c26, 0x6 },
          { 0x0100, 0xa },
          { 0x0121, 0xc },
          { 0x0134, 0x2 },
          { 0x0200, 0xa },
          { 0x0221, 0xc },
          { 0x0234, 0x2 },
          { 0x0300, 0xa },
          { 0x0321, 0xc },
          { 0x0334, 0x2 },
          { 0x0800, 0xa },
          { 0x0821, 0xc },
          { 0x0834, 0x2 },
          { 0x0900, 0xa },
          { 0x0921, 0xc },
          { 0x0934, 0x2 },
          { 0x0a00, 0xa },
          { 0x0a21, 0xc },
          { 0x0a34, 0x2 },
          { 0x0b00, 0xa },
          { 0x0b21, 0xc },
          { 0x0b34, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0x8850,
      0x8851,
      0x8852,
      0x8853,
      0x8854,
      0x8855,
      0x8856,
      0x8857,
      0x8858,
      0x8859,
      0x885a,
      0x885b,
      0x885c,
      0x885d,
      0x885e,
      0x885f,
      0x8860,
      0x8861,
      0x8862,
      0x8863,
      0x8864,
      0x8865,
      0x8866,
      0x8867,
      0x8868,
      0x8869,
      0x886a,
      0x886b,
      0x886c,
      0x886d,
      0x886e,
      0x886f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    fans = W836_FANS,
    pins = W836_PINS,
    control = W836_CONTROL,
    kind = { 0x0058, 0xa1 },
    monitor = w836_monitor,
  },
  {
    chips = {
      0xa020,
      0xa021,
      0xa022,
      0xa023,
      0xa024,
      0xa025,
      0xa026,
      0xa027,
      0xa028,
      0xa029,
      0xa02a,
      0xa02b,
      0xa02c,
      0xa02d,
      0xa02e,
      0xa02f,
      0xb070,
      0xb071,
      0xb072,
      0xb073,
      0xb074,
      0xb075,
      0xb076,
      0xb077,
      0xb078,
      0xb079,
      0xb07a,
      0xb07b,
      0xb07c,
      0xb07d,
      0xb07e,
      0xb07f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    fans = W836_FANS,
    pins = W836_PINS,
    control = W836_CONTROL,
    monitor = w836_monitor,
  },
  {
    chips = {
      0xa230,
      0xa231,
      0xa232,
      0xa233,
      0xa234,
      0xa235,
      0xa236,
      0xa237,
      0xa238,
      0xa239,
      0xa23a,
      0xa23b,
      0xa23c,
      0xa23d,
      0xa23e,
      0xa23f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    fans = { W836_FAN1, W836_FAN2 },
    monitor = w836_monitor,
  },
  {
    chips = {
      0xa510,
      0xa511,
      0xa512,
      0xa513,
      0xa514,
      0xa515,
      0xa516,
      0xa517,
      0xa518,
      0xa519,
      0xa51a,
      0xa51b,
      0xa51c,
      0xa51d,
      0xa51e,
      0xa51f,
      0xb350,
      0xb351,
      0xb352,
      0xb353,
      0xb354,
      0xb355,
      0xb356,
      0xb357,
      0xb358,
      0xb359,
      0xb35a,
      0xb35b,
      0xb35c,
      0xb35d,
      0xb35e,
      0xb35f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    fans = { W836_FAN1, W836_FAN2, W836_FAN3, W836_HG_FAN4, W836_FAN5 },
    pins = W836_HG_PINS,
    control = W836_CONTROL,
    monitor = w836_monitor,
  },
  {
    chips = {
      0x5210,
      0x5211,
      0x5212,
      0x5213,
      0x5214,
      0x5215,
      0x5216,
      0x5217,
      0x5218,
      0x5219,
      0x521a,
      0x521b,
      0x521c,
      0x521d,
      0x521e,
      0x521f,
      0x5230,
      0x5231,
      0x5232,
      0x5233,
      0x5234,
      0x5235,
      0x5236,
      0x5237,
      0x5238,
      0x5239,
      0x523a,
      0x523b,
      0x523c,
      0x523d,
      0x523e,
      0x523f,
      0x5240,
      0x5241,
      0x5242,
      0x5243,
      0x5244,
      0x5245,
      0x5246,
      0x5247,
      0x5248,
      0x5249,
      0x524a,
      0x524b,
      0x524c,
      0x524d,
      0x524e,
      0x524f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = function()
      return {
        ids = {
          { 0x804f, 0x5c, 0x5c },
          { 0x004f, 0xa3, 0xa3 },
        },
        reads = {
          { 0x004f, 0x1 },
          { 0x804f, 0x1 },
          { 0x0020, 0x1e },
          { 0x0040, 0x1 },
          { 0x0047, 0x5 },
          { 0x0056, 0x8 },
          { 0x0076, 0x1 },
          { 0x0150, 0x7 },
          { 0x0250, 0x7 },
          { 0x0453, 0x1 },
          { 0x0459, 0x3 },
          { 0x0550, 0x2 },
          { 0x0554, 0x4 },
        },
      }
    end,
  },
  {
    chips = {
      0x8280,
      0x8281,
      0x8282,
      0x8283,
      0x8284,
      0x8285,
      0x8286,
      0x8287,
      0x8288,
      0x8289,
      0x828a,
      0x828b,
      0x828c,
      0x828d,
      0x828e,
      0x828f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    sets = { { 0x005d, 0x01 } },
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = w83627thf_monitor,
  },
  {
    chips = {
      0x8540,
      0x8541,
      0x8542,
      0x8543,
      0x8544,
      0x8545,
      0x8546,
      0x8547,
      0x8548,
      0x8549,
      0x854a,
      0x854b,
      0x854c,
      0x854d,
      0x854e,
      0x854f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    bank_mask = 0x87,
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    monitor = w83627thf_monitor,
  },
}
local NCT668X_ROWS = {
  {
    chips = {
      0xc730,
      0xc731,
      0xc732,
      0xc733,
      0xc734,
      0xc735,
      0xc736,
      0xc737,
      0xc738,
      0xc739,
      0xc73a,
      0xc73b,
      0xc73c,
      0xc73d,
      0xc73e,
      0xc73f,
      0xd440,
      0xd441,
      0xd442,
      0xd443,
      0xd444,
      0xd445,
      0xd446,
      0xd447,
      0xd448,
      0xd449,
      0xd44a,
      0xd44b,
      0xd44c,
      0xd44d,
      0xd44e,
      0xd44f,
      0xd590,
      0xd591,
      0xd592,
      0xd593,
      0xd594,
      0xd595,
      0xd596,
      0xd597,
      0xd598,
      0xd599,
      0xd59a,
      0xd59b,
      0xd59c,
      0xd59d,
      0xd59e,
      0xd59f,
    },
    ldn = 0x0b,
    exit = EXIT_KEY_AA,
    active = true,
    bank_mask = 0x00,
    config_sets = { MONITOR_ENABLE, IO_UNLOCK },
    customer = 0x0602,
    monitor = function()
      return {
        ids = {},
        reads = {
          { 0x0100, 0x40 },
          { 0x0140, 0x20 },
          { 0x0160, 0x10 },
          { 0x0180, 0x1 },
          { 0x01a0, 0x20 },
          { 0x01c0, 0x10 },
          { 0x01d0, 0x10 },
          { 0x0604, 0x6 },
          { 0x080f, 0x1 },
          { 0x0840, 0x6 },
          { 0x0850, 0x4 },
          { 0x0a00, 0x1 },
          { 0x0c93, 0x1 },
          { 0x0cf8, 0x1 },
          { 0x0e00, 0x6 },
        },
      }
    end,
  },
}

local FINTEK_ROWS = {
  {
    chips = {
      0x0901,
      0x1001,
      0x0601,
      0x1106,
      0x0814,
      0x1007,
      0x0541,
      0x0723,
      0x0909,
      0x1005,
      0x0581,
      0x1210,
      0x0704,
      0x1010,
      0x1806,
      0x1502,
    },
    ldn = 0x04,
    exit = EXIT_KEY_AA,
    active = true,
    bank_mask = 0x00,
    config_id = { 0x23, 0x1934 },
    monitor = function()
      return {
        ids = {},
        reads = {
          { 0x0001, 0x1 },
          { 0x0003, 0x1 },
          { 0x0020, 0xb },
          { 0x0069, 0x1 },
          { 0x006b, 0x5 },
          { 0x0070, 0x7 },
          { 0x0078, 0x7 },
          { 0x0094, 0x1 },
          { 0x0096, 0x1 },
          { 0x0098, 0x2 },
          { 0x00a0, 0x40 },
        },
      }
    end,
  },
  {
    chips = {
      0x0507,
      0x0903,
    },
    ldn = 0x02,
    exit = EXIT_KEY_AA,
    active = true,
    bank_mask = 0x00,
    config_id = { 0x23, 0x1934 },
    monitor = function()
      return {
        ids = {},
        reads = {
          { 0x0001, 0x1 },
          { 0x0020, 0xb },
          { 0x0069, 0x1 },
          { 0x006b, 0x5 },
          { 0x0070, 0x6 },
          { 0x0094, 0x1 },
          { 0x0096, 0x1 },
          { 0x0098, 0x2 },
          { 0x00a0, 0x40 },
        },
      }
    end,
  },
  {
    chips = {
      0x0406,
      0x0341,
    },
    ldn = 0x04,
    exit = EXIT_KEY_AA,
    active = true,
    bank_mask = 0x00,
    config_id = { 0x23, 0x1934 },
    config_read = { [0x0341] = { { 0x29, 0x03, 0 } } },
    monitor = function()
      return {
        ids = {},
        reads = {
          { 0x0000, 0x2 },
          { 0x0010, 0xe },
          { 0x0020, 0x10 },
          { 0x0040, 0x1a },
          { 0x0060, 0xc },
          { 0x0070, 0xc },
          { 0x0080, 0xc },
          { 0x00a0, 0xa },
          { 0x00b0, 0xa },
          { 0x00c0, 0xa },
        },
      }
    end,
  },
}
local SMSC_ROWS = {
  {
    chips = {
      0x7c,
      0x7d,
      0x7f,
    },
    ldn = 0x0a,
    exit = EXIT_KEY_AA,
    active = false,
    bank_mask = 0x00,
    monitor = function()
      return {
        ids = {
          { 0x003e, 0x5c, 0x5c },
          { 0x003d, 0x8c, 0x8c },
        },
        reads = {
          { 0x0020, 0xe },
          { 0x0030, 0x3 },
          { 0x003d, 0x2 },
          { 0x0040, 0x1 },
          { 0x0084, 0x5 },
          { 0x0099, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0x86,
    },
    ldn = 0x0a,
    exit = EXIT_KEY_AA,
    active = false,
    bank_mask = 0x00,
    monitor = function()
      return {
        ids = {
          { 0x003e, 0x5c, 0x5c },
          { 0x003d, 0x8e, 0x8e },
        },
        reads = {
          { 0x001f, 0xf },
          { 0x0030, 0x3 },
          { 0x003d, 0x2 },
          { 0x0040, 0x1 },
          { 0x0084, 0x6 },
          { 0x0099, 0x2 },
        },
      }
    end,
  },
}

local SCH56XX_ROWS = {
  {
    chips = {
      0xc6,
    },
    ldn = 0x0c,
    exit = EXIT_KEY_AA,
    bank_mask = 0x00,
    monitor = function()
      return {
        ids = {
          { 0x003c, 0xa5, 0xa5 },
          { 0x003e, 0x5c, 0x5c },
          { 0x003f, 0xa0, 0xa0 },
        },
        reads = {
          { 0x0022, 0xa },
          { 0x002c, 0x8 },
          { 0x0040, 0x1 },
          { 0x00e1, 0x6 },
          { 0x0180, 0x3 },
          { 0x0189, 0x2 },
        },
      }
    end,
  },
  {
    chips = {
      0xc7,
    },
    ldn = 0x0c,
    exit = EXIT_KEY_AA,
    bank_mask = 0x00,
    monitor = function()
      return {
        ids = {
          { 0x0780, 0x54, 0x54 },
          { 0x0781, 0x48, 0x48 },
          { 0x0782, 0x53, 0x53 },
        },
        reads = {
          { 0x0022, 0xa },
          { 0x002c, 0x8 },
          { 0x0062, 0x8 },
          { 0x0085, 0x8 },
          { 0x0180, 0x2 },
          { 0x0189, 0x1 },
          { 0x0790, 0x10 },
          { 0x0880, 0x8 },
        },
      }
    end,
  },
}

local function answers(id)
  return (id ~= 0) and (id ~= 0xffff)
end

local function ite_key(s)
  ksi.hw.port_write(s.port, 1, 0x87)
  ksi.hw.port_write(s.port, 1, 0x01)
  ksi.hw.port_write(s.port, 1, 0x55)
  ksi.hw.port_write(s.port, 1, s.port == 0x2e and 0x55 or 0xaa)
end

local function nuvoton_key(s)
  ksi.hw.port_write(s.port, 1, 0x87)
  ksi.hw.port_write(s.port, 1, 0x87)
end

local function smsc_key(s)
  ksi.hw.port_write(s.port, 1, 0x55)
end

local FAMILIES = {
  { family = FAMILY_ITE, rows = ITE_ROWS, key = ite_key },
  { family = FAMILY_NUVOTON, rows = NUVOTON_ROWS, key = nuvoton_key },
  { family = FAMILY_NCT668X, rows = NCT668X_ROWS, key = nuvoton_key, paged = true },
  { family = FAMILY_FINTEK, rows = FINTEK_ROWS, key = nuvoton_key, remember = false },
  {
    family = FAMILY_SMSC,
    rows = SMSC_ROWS,
    key = smsc_key,
    byte_id = true,
    block = 0x80,
    pair = 0x70,
  },
  {
    family = FAMILY_SCH56XX,
    rows = SCH56XX_ROWS,
    key = smsc_key,
    byte_id = true,
    base_register = 0x66,
    base_low_first = true,
    block = 2,
    extent = 10,
    mailbox = true,
  },
}

local function find_row(family, id)
  for _, row in ipairs(family.rows) do
    for _, chip in ipairs(row.chips) do
      if chip == id then
        return row
      end
    end
  end
  return nil
end

local function chassis_type()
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
    if kind == 3 then
      if length < 6 then
        return nil
      end
      return string.byte(smbios, at + 5) & 0x7f
    end
    if kind == 127 then
      return nil
    end
    local strings = string.find(smbios, '\0\0', at + length, true)
    if not strings then
      return nil
    end
    at = strings + 2
  end
  return nil
end

local function chassis_permitted()
  local kind = kept.chassis or chassis_type()
  if not kind then
    ksi.trace('no chassis type in the SMBIOS table')
    return false
  end
  kept.chassis = kind
  for _, range in ipairs(CHASSIS) do
    if kind >= range[1] and kind <= range[2] then
      return true
    end
  end
  ksi.trace('chassis type 0x%02x is not permitted', kind)
  return false
end

-- The text without its trailing spaces, upper-cased.
local function upper_trimmed(text)
  local last = #text
  while last > 0 and string.byte(text, last) == 0x20 do
    last = last - 1
  end
  return string.upper(string.sub(text, 1, last))
end

-- The manufacturer and product of the first baseboard structure, trailing
-- spaces dropped and upper-cased, or nil.
local function board_strings()
  if kept.board then
    return kept.board[1], kept.board[2]
  end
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
      manufacturer = upper_trimmed(strings[manufacturer] or '')
      product = upper_trimmed(strings[product] or '')
      kept.board = { manufacturer, product }
      return manufacturer, product
    end
    if kind == 127 then
      return nil
    end
    at = ends + 2
  end
  return nil
end

-- Whether the board is on a list { maker, products, contains }: the
-- manufacturer begins with maker and the product equals one of products, or
-- with contains holds one.
local function board_listed(list)
  local manufacturer, product = board_strings()
  if not manufacturer or string.sub(manufacturer, 1, #list.maker) ~= list.maker then
    return false
  end
  for _, p in ipairs(list.products) do
    if product == p or (list.contains and string.find(product, p, 1, true)) then
      return true
    end
  end
  return false
end

local function rc(s, reg)
  ksi.hw.port_write(s.port, 1, reg)
  return ksi.hw.port_read(s.port + 1, 1)
end

local function wc(s, reg, value)
  ksi.hw.port_write(s.port, 1, reg)
  ksi.hw.port_write(s.port + 1, 1, value)
end

local function rcw(s, reg)
  local hi = rc(s, reg)
  local lo = rc(s, reg + 1)
  return (hi << 8) | lo
end

-- The monitor base, low byte first for a family that keeps it so.
local function base_of(s, family, reg)
  if family.base_low_first then
    local lo = rc(s, reg)
    local hi = rc(s, reg + 1)
    return (hi << 8) | lo
  end
  return rcw(s, reg)
end

-- The chip ID at CR20h, one byte for a family that has one, and whether a
-- chip answers.
local function chip_id(s, family)
  if family.byte_id then
    local id = rc(s, 0x20)
    return id, id ~= 0 and id ~= 0xff
  end
  local id = rcw(s, 0x20)
  return id, answers(id)
end

local function exit_config(s)
  if s.entered then
    if s.row.exit == EXIT_KEY_AA then
      ksi.hw.port_write(s.port, 1, 0xaa)
    end
    if s.row.exit == EXIT_CONFIG_02 then
      wc(s, 0x02, 0x02)
    end
  end
  s.entered = false
end

local function abandon(s)
  if s.entered then
    ksi.hw.port_write(s.port, 1, 0xaa)
    if s.family.family == FAMILY_ITE and answers(rcw(s, 0x20)) then
      wc(s, 0x02, 0x02)
    end
    if select(2, chip_id(s, s.family)) then
      ksi.trace('port 0x%02x still answers after the exit', s.port)
      s.busy = true
    end
  end
  s.entered = false
end

local function put_back(s)
  if s.ldn_select and not s.contended and (s.orig_ldn ~= s.selected or s.previous) then
    local current = rc(s, 0x07)
    local ours = current == s.selected or current == s.previous
    if ours and current ~= s.orig_ldn then
      wc(s, 0x07, s.orig_ldn)
    elseif not ours and (s.ldn_set or current ~= s.orig_ldn) then
      ksi.trace('LDN 0x%02x selected, not 0x%02x: not restored', current, s.selected)
      s.contended = true
    end
  end
  s.ldn_select = false
  s.ldn_set = false
  if not s.contended then
    if s.identified then
      exit_config(s)
    else
      abandon(s)
    end
  end
end

-- Puts the chip back as a close handler: a limit reached inside it ends the
-- call only after it returns.
local PUT_BACK = {
  __close = function(g)
    put_back(g.s)
  end,
}

local function close(s)
  local g <close> = setmetatable({ s = s }, PUT_BACK)
end

local function probe(s)
  ksi.hw.port_write(s.port, 1, 0x20)
  local hi = ksi.hw.port_read(s.port + 1, 1)
  ksi.hw.port_write(s.port, 1, 0x21)
  local lo = ksi.hw.port_read(s.port + 1, 1)
  local id = (hi << 8) | lo
  s.already_open = answers(id)
  if s.already_open then
    for _, family in ipairs(FAMILIES) do
      if find_row(family, family.byte_id and (id >> 8) or id) then
        s.open_family = family
        return true
      end
    end
    ksi.trace('port 0x%02x answers 0x%04x before any key', s.port, id)
    return false
  end
  return true
end

-- Releases the page this call claimed, only while the page register still
-- reads it.
local function release_page(s)
  if s.claimed then
    if ksi.hw.port_read(s.base + 4, 1) == s.claimed then
      ksi.hw.port_write(s.base + 4, 1, PAGE_FREE)
    end
    s.claimed = nil
  end
end

-- Reads a register of a paged monitor, or with data writes it, under a claim
-- of the page register. A page still held after the call's waits is freed,
-- once a call.
local function paged_access(s, reg, data)
  local page = reg >> 8
  local start = ksi.time()
  while ksi.hw.port_read(s.base + 4, 1) ~= PAGE_FREE do
    if ksi.time() - start >= s.wait then
      s.wait = 0
      if s.taken then
        ksi.trace('the page register stays busy for register 0x%04x', reg)
        return nt.STATUS_IO_TIMEOUT, 0
      end
      s.taken = true
      ksi.trace('the page register stays busy for register 0x%04x; taken', reg)
      ksi.hw.port_write(s.base + 4, 1, PAGE_FREE)
      break
    end
    ksi.sleep(1)
  end
  s.wait = s.wait - (ksi.time() - start)
  s.claimed = page
  ksi.hw.port_write(s.base + 4, 1, page)
  if ksi.hw.port_read(s.base + 4, 1) ~= page then
    ksi.trace('page 0x%02x was not claimed', page)
    s.claimed = nil
    return nt.STATUS_RETRY, 0
  end
  ksi.hw.port_write(s.base + 5, 1, reg & 0xff)
  local selected = ksi.hw.port_read(s.base + 5, 1) == (reg & 0xff)
  local value = 0
  if selected and data then
    ksi.hw.port_write(s.base + 6, 1, data)
  elseif selected then
    value = ksi.hw.port_read(s.base + 6, 1)
  end
  if ksi.hw.port_read(s.base + 4, 1) ~= page then
    ksi.trace('page 0x%02x was taken under register 0x%04x', page, reg)
    s.claimed = nil
    return nt.STATUS_RETRY, 0
  end
  ksi.hw.port_write(s.base + 4, 1, PAGE_FREE)
  s.claimed = nil
  if not selected then
    ksi.trace('the monitor index moved under register 0x%04x', reg)
    return nt.STATUS_RETRY, 0
  end
  return nt.STATUS_SUCCESS, value
end

local function rp(s, reg)
  return paged_access(s, reg)
end

-- Writes a request register of a paged monitor: a status.
local function wp(s, reg, value)
  local values = REQUEST_WRITES[reg]
  if not values or (values ~= true and not values[value]) then
    ksi.trace('0x%02x to register 0x%04x is not permitted', value, reg)
    return nt.STATUS_ACCESS_DENIED
  end
  return (paged_access(s, reg, value))
end

-- Reads the customer ID. A kept chip passes the ID it was identified with,
-- and another ID is not found.
local function customer(s, expected)
  local status, hi = rp(s, s.row.customer)
  if not nt.NT_SUCCESS(status) then
    return status
  end
  local lo
  status, lo = rp(s, s.row.customer + 1)
  if not nt.NT_SUCCESS(status) then
    return status
  end
  local id = (hi << 8) | lo
  if expected and id ~= expected then
    ksi.trace('customer 0x%04x, was 0x%04x', id, expected)
    return nt.STATUS_NOT_FOUND
  end
  s.customer = id
  return nt.STATUS_SUCCESS
end

-- Whether a configuration entry { ldn, reg, mask, set, ids, boards } holds for
-- the chip ID and the board.
local function config_applies(e, id)
  if e.ids then
    local listed = false
    for _, byte in ipairs(e.ids) do
      listed = listed or byte == (id >> 8)
    end
    if not listed then
      return false
    end
  end
  return not e.boards or board_listed(e.boards)
end

-- Whether a configuration entry sets the activate bit of the row's device.
local function config_activates(s, e)
  return e.ldn == s.row.ldn and e.reg == 0x30 and e.set and (e.mask & 1) ~= 0
end

-- Applies the row's configuration entries, writing only bits that differ and
-- never putting them back. A write that does not hold denies the entry's
-- denies register. Returns success or the refusal.
local function config_sets(s, id, enable)
  for _, e in ipairs(s.row.config_sets or {}) do
    local applies
    if config_activates(s, e) then
      applies = e == enable
    else
      applies = config_applies(e, id)
    end
    if applies then
      local other = e.ldn and e.ldn ~= s.row.ldn
      if other then
        s.previous = s.selected
        s.selected = e.ldn
        wc(s, 0x07, e.ldn)
      end
      if e.ldn and rc(s, 0x07) ~= e.ldn then
        ksi.trace('LDN 0x%02x changed under register 0x%02x', e.ldn, e.reg)
        s.contended = true
        return nt.STATUS_RETRY
      end
      local value = rc(s, e.reg)
      local wanted = value & ~e.mask
      if e.set then
        wanted = value | e.mask
      end
      if value ~= wanted then
        wc(s, e.reg, wanted)
        value = rc(s, e.reg)
        if value ~= wanted then
          ksi.trace('register 0x%02x reads 0x%02x, not 0x%02x', e.reg, value, wanted)
          if e.denies then
            s.denied = s.denied or {}
            s.denied[e.denies] = true
          end
        end
      end
      if e == enable and (value & 1) == 0 then
        ksi.trace('LDN 0x%02x is not active', s.row.ldn)
        return nt.STATUS_DEVICE_NOT_READY
      end
      if other then
        s.previous = s.selected
        s.selected = s.row.ldn
        wc(s, 0x07, s.row.ldn)
        if rc(s, 0x07) ~= s.row.ldn then
          ksi.trace('LDN 0x%02x changed under register 0x%02x', s.row.ldn, e.reg)
          s.contended = true
          return nt.STATUS_RETRY
        end
      end
    end
  end
  return nt.STATUS_SUCCESS
end

local function configure(s, family)
  s.family = family
  s.row = nil
  s.entered = false
  s.identified = false
  s.ldn_select = false
  s.ldn_set = false
  s.contended = false
  s.busy = false
  s.ec_bits = 0
  s.configuration = nil
  s.idphase = true
  if not s.already_open then
    s.entered = true
    family.key(s)
  end
  local id, answered = chip_id(s, family)
  s.entered = (not s.already_open) and answered
  s.row = find_row(family, id)
  if not s.row then
    ksi.trace('chip 0x%04x at port 0x%02x is not known to family %d', id, s.port, family.family)
    return nt.STATUS_NOT_FOUND
  end
  local config = s.row.config_id
  if config and rcw(s, config[1]) ~= config[2] then
    ksi.trace('chip 0x%04x has no configuration ID 0x%04x', id, config[2])
    return nt.STATUS_NOT_FOUND
  end
  if family.family == FAMILY_ITE and s.entered then
    ksi.hw.port_write(s.port, 1, 0xaa)
    local again = rcw(s, 0x20)
    if again ~= id then
      ksi.trace('chip 0x%04x at port 0x%02x left on AAh: not ITE', id, s.port)
      s.entered = answers(again)
      return nt.STATUS_NOT_FOUND
    end
  end
  s.identified = true
  local read_config = s.configuration_wanted and s.row.config_read and s.row.config_read[id]
  if read_config then
    s.configuration = 0
    for _, c in ipairs(read_config) do
      s.configuration = s.configuration | (rc(s, c[1]) & c[2]) << c[3]
    end
  end
  s.orig_ldn = rc(s, 0x07)
  s.ldn_select = true
  s.selected = s.row.ldn
  wc(s, 0x07, s.row.ldn)
  s.ldn_set = true
  local enable
  if s.row.active ~= false and (rc(s, 0x30) & 1) == 0 then
    for _, e in ipairs(s.row.config_sets or {}) do
      if not enable and config_activates(s, e) and config_applies(e, id) then
        enable = e
      end
    end
    if not enable then
      ksi.trace('LDN 0x%02x is not active', s.row.ldn)
      return nt.STATUS_DEVICE_NOT_READY
    end
  end
  local base_register = family.base_register or 0x60
  local base = base_of(s, family, base_register)
  local bus = s.bus
  local master = bus
    and bus.kind == BUS_MASTER
    and family.family == bus.family
    and id >= bus.first
    and id <= bus.last
    and base_of(s, family, MASTER_BASE_REGISTER)
  ksi.sleep(1)
  if
    rc(s, 0x07) ~= s.row.ldn
    or base_of(s, family, base_register) ~= base
    or (master and base_of(s, family, MASTER_BASE_REGISTER) ~= master)
  then
    ksi.trace('LDN 0x%02x base 0x%04x changed while read', s.row.ldn, base)
    s.contended = true
    return nt.STATUS_RETRY
  end
  local ec_mask = family.family == FAMILY_ITE and ITE_EC_ACCESS[id]
  if ec_mask then
    s.ec_bits = (rc(s, 0xf3) & ec_mask) | (owed[s.port] or 0)
  end
  if base == 0 or base == 0xffff then
    ksi.trace('monitor base 0x%04x is not set', base)
    return nt.STATUS_DEVICE_NOT_READY
  end
  if family.family == FAMILY_FINTEK and (base & 7) == 5 then
    base = base - 5
  end
  local block = family.block or 8
  if base % block ~= 0 then
    ksi.trace('monitor base 0x%04x is misaligned', base)
    return nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  if base < BASE_MIN or base + (family.extent or block) - 1 > BASE_LAST then
    ksi.trace('monitor base 0x%04x is outside the permitted range', base)
    return nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  if master then
    if master == 0 or master == 0xffff then
      ksi.trace('master base 0x%04x is not set', master)
      return nt.STATUS_DEVICE_NOT_READY
    end
    if master % 8 ~= 0 then
      ksi.trace('master base 0x%04x is misaligned', master)
      return nt.STATUS_DEVICE_CONFIGURATION_ERROR
    end
    if master < BASE_MIN or master + MASTER_EXTENT - 1 > BASE_LAST then
      ksi.trace('master base 0x%04x is outside the permitted range', master)
      return nt.STATUS_DEVICE_CONFIGURATION_ERROR
    end
    if master < base + block and base < master + MASTER_EXTENT then
      ksi.trace('master base 0x%04x meets monitor base 0x%04x', master, base)
      return nt.STATUS_DEVICE_CONFIGURATION_ERROR
    end
    s.master = master
  end
  local status = config_sets(s, id, enable)
  if status ~= nt.STATUS_SUCCESS then
    return status
  end
  if s.pins_wanted and s.row.pins then
    local found = {}
    s.pins = {}
    for fan = 4, 5 do
      local pin = s.row.pins[fan]
      if pin then
        found[pin[1]] = found[pin[1]] or rc(s, pin[1])
        s.pins[fan] = (found[pin[1]] & pin[2]) == pin[3]
      end
    end
  end
  s.base = base
  s.chip = id
  close(s)
  s.idphase = false
  if s.contended then
    return nt.STATUS_RETRY
  end
  if family.paged then
    return customer(s)
  end
  return nt.STATUS_SUCCESS
end

local function finish(s, status)
  release_page(s)
  if s.idphase then
    close(s)
    s.idphase = false
    if s.contended then
      status = nt.STATUS_RETRY
    elseif s.busy then
      status = nt.STATUS_DEVICE_BUSY
    end
  end
  return status
end

-- Clears (set false) or sets again the EC access bits of the chip identified
-- at a slot, in one configuration sequence that put_back undoes on any exit.
local function ec_access(s, set)
  if not probe(s) then
    return nt.STATUS_RETRY
  end
  s.entered = false
  s.identified = false
  s.ldn_select = false
  s.ldn_set = false
  s.contended = false
  s.busy = false
  s.idphase = true
  if not s.already_open then
    s.entered = true
    s.family.key(s)
  end
  local id, answered = chip_id(s, s.family)
  s.entered = (not s.already_open) and answered
  if id ~= s.chip then
    ksi.trace('chip 0x%04x at port 0x%02x, not 0x%04x', id, s.port, s.chip)
    kept[s.port] = nil
    close(s)
    s.idphase = false
    return nt.STATUS_RETRY
  end
  s.identified = true
  s.orig_ldn = rc(s, 0x07)
  s.ldn_select = true
  s.selected = 0x04
  wc(s, 0x07, 0x04)
  s.ldn_set = true
  if rc(s, 0x07) ~= 0x04 then
    s.contended = true
  end
  if not s.contended then
    local value = rc(s, 0xf3)
    local want = value & ~s.ec_bits
    if set then
      want = value | s.ec_bits
    end
    if want ~= value then
      wc(s, 0xf3, want)
      local now = rc(s, 0xf3)
      if now ~= want then
        ksi.trace('register 0xf3 reads 0x%02x after 0x%02x was written', now, want)
      end
    end
  end
  close(s)
  s.idphase = false
  if s.contended then
    return nt.STATUS_RETRY
  end
  return nt.STATUS_SUCCESS
end

-- The families in the order a slot is tried: the one that identified last
-- first, in a kept script.
local SMSC_ONLY = { FAMILIES[5] }

local function family_order(s)
  if STRAPS[s.port] then
    return SMSC_ONLY
  end
  return kept.orders and kept.orders[s.port] or FAMILIES
end

local function remember_family(s)
  if ksi.volatile or family_order(s)[1] == s.family then
    return
  end
  local order = { s.family }
  for _, family in ipairs(FAMILIES) do
    if family ~= s.family then
      order[#order + 1] = family
    end
  end
  kept.orders = kept.orders or {}
  kept.orders[s.port] = order
end

local function identify_chip(s)
  local status = nt.STATUS_NOT_FOUND
  for _, family in ipairs(family_order(s)) do
    if not s.open_family or s.open_family == family then
      status = finish(s, configure(s, family))
      if s.identified then
        remember_family(s)
      end
      if s.identified or s.busy then
        return status
      end
    end
  end
  return status
end

local function permitted(monitor, reg)
  local allowed = monitor.allowed
  if not allowed then
    allowed = {}
    for _, range in ipairs(monitor.reads) do
      for listed = range[1], range[1] + range[2] - 1 do
        allowed[listed] = true
      end
    end
    monitor.allowed = allowed
  end
  return allowed[reg] == true
end

local function read_bank(s)
  if not s.bank_read then
    ksi.hw.port_write(s.base + 5, 1, BANK)
    s.orig_bank = ksi.hw.port_read(s.base + 6, 1)
    s.bank = s.orig_bank
    s.bank_read = true
  end
end

local function put_back_bank(s)
  local mask = s.row.bank_mask
  if not s.bank_read or s.contended or ((s.bank ~ s.orig_bank) & mask) == 0 then
    return
  end
  ksi.hw.port_write(s.base + 5, 1, BANK)
  local current = ksi.hw.port_read(s.base + 6, 1)
  if (current & mask) ~= (s.bank & mask) then
    ksi.trace('bank 0x%02x selected, not 0x%02x: 0x%02x not restored', current, s.bank, s.orig_bank)
    kept[s.port] = nil
    return
  end
  ksi.hw.port_write(s.base + 6, 1, (current & ~mask) | (s.orig_bank & mask))
end

-- A virtual register through the EC mailbox, or nil when another agent's
-- command is outstanding or ours fails.
local function mailbox(s, reg)
  local b = s.base
  if ksi.hw.port_read(b, 1) ~= 0 then
    ksi.trace('the mailbox is busy for register 0x%04x', reg)
    return nil
  end
  ksi.hw.port_write(b + 1, 1, ksi.hw.port_read(b + 1, 1))
  ksi.hw.port_write(b + 2, 1, 0x00)
  ksi.hw.port_write(b + 3, 1, 0x80)
  ksi.hw.port_write(b + 4, 1, MAILBOX_READ)
  ksi.hw.port_write(b + 5, 1, 0x01)
  ksi.hw.port_write(b + 2, 1, 0x04)
  ksi.hw.port_write(b + 6, 1, reg & 0xff)
  ksi.hw.port_write(b + 7, 1, reg >> 8)
  ksi.hw.port_write(b, 1, 0x01)
  local done = false
  for i = 1, MAILBOX_SPINS + MAILBOX_NAPS do
    if i > MAILBOX_SPINS then
      ksi.sleep(1)
    end
    local source = ksi.hw.port_read(b + 8, 1)
    if source ~= 0 then
      ksi.hw.port_write(b + 8, 1, source)
    end
    if (source & 1) ~= 0 then
      done = true
      break
    end
  end
  if not done then
    ksi.trace('the controller did not complete register 0x%04x', reg)
    return nil
  end
  for _ = 1, MAILBOX_SPINS do
    if ksi.hw.port_read(b + 1, 1) == 0x01 then
      return ksi.hw.port_read(b + 4, 1)
    end
  end
  ksi.trace('the controller did not report register 0x%04x', reg)
  return nil
end

local function rm(s, reg)
  if s.family.mailbox then
    return mailbox(s, reg)
  end
  local pair = s.family.pair
  if pair then
    ksi.hw.port_write(s.base + pair, 1, reg & 0xff)
    return ksi.hw.port_read(s.base + pair + 1, 1)
  end
  local mask = s.row.bank_mask
  if mask ~= 0 then
    read_bank(s)
    local want = reg >> 8
    if want ~= (s.bank & mask) then
      ksi.hw.port_write(s.base + 5, 1, BANK)
      local current = ksi.hw.port_read(s.base + 6, 1)
      if (current & mask) ~= (s.bank & mask) then
        ksi.trace('bank 0x%02x selected, not 0x%02x', current, s.bank)
        s.contended = true
        return nil
      end
      s.bank = (current & ~mask) | want
      ksi.hw.port_write(s.base + 6, 1, s.bank)
    end
  end
  ksi.hw.port_write(s.base + 5, 1, reg & 0xff)
  local value = ksi.hw.port_read(s.base + 6, 1)
  if ksi.hw.port_read(s.base + 5, 1) ~= (reg & 0xff) then
    ksi.trace('the monitor index moved under register 0x%04x', reg)
    return nil
  end
  if mask ~= 0 then
    ksi.hw.port_write(s.base + 5, 1, BANK)
    local now = ksi.hw.port_read(s.base + 6, 1)
    if (now & mask) ~= (s.bank & mask) then
      ksi.trace('bank 0x%02x selected under register 0x%04x', now, reg)
      s.contended = true
      return nil
    end
  end
  return value
end

-- Writes new over old, a value read this call, at a banked monitor register;
-- only the bits of the row's write list may differ. False when nothing or not
-- all was written: a refusal, the index or the bank moved.
local function wm(s, reg, old, new)
  local mask = s.row.bank_mask
  if mask == 0 or s.family.pair or s.family.paged or s.family.mailbox then
    ksi.trace('register 0x%04x is not on a banked monitor', reg)
    return false
  end
  local writable = 0
  for _, e in ipairs(s.row.sets or {}) do
    if e[1] == reg then
      writable = writable | e[2]
    end
  end
  for _, f in ipairs(s.row.fans or {}) do
    if f.low[1] == reg then
      writable = writable | f.low[2]
    end
    if f.high[1] == reg then
      writable = writable | f.high[2]
    end
    if f.limit == reg then
      writable = 0xff
    end
  end
  local control = s.row.control
  if control and control[1] == reg then
    writable = writable | control[2]
  end
  if ((old ~ new) & ~writable) ~= 0 then
    ksi.trace('register 0x%04x: 0x%02x to 0x%02x is not permitted', reg, old, new)
    return false
  end
  read_bank(s)
  local want = reg >> 8
  if want ~= (s.bank & mask) then
    ksi.hw.port_write(s.base + 5, 1, BANK)
    local current = ksi.hw.port_read(s.base + 6, 1)
    if (current & mask) ~= (s.bank & mask) then
      ksi.trace('bank 0x%02x selected, not 0x%02x', current, s.bank)
      s.contended = true
      return false
    end
    s.bank = (current & ~mask) | want
    ksi.hw.port_write(s.base + 6, 1, s.bank)
  end
  ksi.hw.port_write(s.base + 5, 1, reg & 0xff)
  if ksi.hw.port_read(s.base + 5, 1) ~= (reg & 0xff) then
    ksi.trace('the monitor index moved before register 0x%04x was written', reg)
    return false
  end
  ksi.hw.port_write(s.base + 6, 1, new)
  if ksi.hw.port_read(s.base + 5, 1) ~= (reg & 0xff) then
    ksi.trace('the monitor index moved under register 0x%04x', reg)
    return false
  end
  ksi.hw.port_write(s.base + 5, 1, BANK)
  local now = ksi.hw.port_read(s.base + 6, 1)
  if (now & mask) ~= (s.bank & mask) then
    ksi.trace('bank 0x%02x selected under register 0x%04x', now, reg)
    s.contended = true
    return false
  end
  return true
end

-- Whether a monitor with a bank register in its reads is on bank 0, as another
-- agent may leave it elsewhere.
local function on_bank_zero(s, monitor)
  local bank = monitor.bank
  if not bank then
    return true
  end
  local value = rm(s, bank[1])
  if not value or (value & bank[2]) ~= 0 then
    ksi.trace('bank register 0x%02x is %s', bank[1], tostring(value))
    return false
  end
  return true
end

local function vendor(s, monitor)
  local mask = s.row.bank_mask
  local first = 0
  if mask ~= 0 then
    read_bank(s)
    first = s.bank & mask
  end
  for pass = 1, 2 do
    for _, want in ipairs(monitor.ids) do
      if (((want[1] >> 8) & mask) == first) == (pass == 1) then
        local got = rm(s, want[1])
        if not got then
          return nt.STATUS_RETRY
        end
        if got ~= want[2] and got ~= want[3] then
          ksi.trace(
            'register 0x%04x is 0x%02x, not 0x%02x or 0x%02x',
            want[1],
            got,
            want[2],
            want[3]
          )
          return nt.STATUS_NOT_FOUND
        end
      end
    end
  end
  return nt.STATUS_SUCCESS
end

-- Whether an ACPI device's I/O resources cover a strap port and the one after
-- it. Nil and the listing's status when the devices cannot be listed.
local claims = {}

local function claimed(port)
  if claims[port] == nil then
    local list, failed = nt.acpi.list()
    if not list then
      return nil, failed
    end
    claims[port] = false
    for _, e in ipairs(list) do
      for _, r in ipairs(nt.resources(e.device) or {}) do
        if r.kind == 2 and r.raw <= port and port + 1 < r.raw + r.length then
          claims[port] = true
        end
      end
    end
  end
  return claims[port]
end

local function session(input)
  local slot = string.unpack('<I4', input)
  local port = SLOTS[slot]
  if not port then
    ksi.trace('slot %d does not exist', slot)
    return nil, nt.STATUS_INVALID_PARAMETER
  end
  if STRAPS[port] then
    local reserved, failed = claimed(port)
    if failed then
      return nil, failed
    end
    if not reserved then
      ksi.trace('strap port 0x%x is not reserved by the firmware', port)
      return nil, nt.STATUS_NOT_SUPPORTED
    end
  end
  if not chassis_permitted() then
    return nil, nt.STATUS_NOT_SUPPORTED
  end
  return { port = port, wait = PAGE_WAIT }
end

-- Returns the family, chip, customer and configuration of the chip at a slot.
function identify(input)
  if not ksi.hw.port_read then
    ksi.trace('no port functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input ~= 4 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local s, refused = session(input)
  if not s then
    return refused
  end
  kept[s.port] = nil
  local lock <close>, failed = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', failed)
    return failed
  end
  local putback <close> = setmetatable({}, {
    __close = function()
      finish(s, nt.STATUS_SUCCESS)
    end,
  })
  if not probe(s) then
    return nt.STATUS_NOT_FOUND
  end
  s.configuration_wanted = true
  local status = identify_chip(s)
  if not nt.NT_SUCCESS(status) then
    return status
  end
  return nt.STATUS_SUCCESS,
    string.pack('<I4I4I4I4', s.family.family, s.chip, s.customer or 0, s.configuration or 0)
end

-- Fans whose count reads FFh and whose divisor can rise; nil when not counted.
local function divisor_candidates(s, seen, step)
  local fans = s.row.fans
  if not fans or ksi.volatile then
    return nil
  end
  for _, f in ipairs(fans) do
    local regs = { f.count, f.low[1], f.high[1] }
    if f.present then
      regs[4] = f.present[1]
    end
    for _, reg in ipairs(regs) do
      if seen[reg] == nil then
        return nil
      end
    end
  end
  if not board_strings() or board_listed(DIVISOR_EXCLUDED) then
    return nil
  end
  local now = ksi.time()
  if step.time and now - step.time < DIVISOR_INTERVAL then
    return nil
  end
  step.time = now
  local candidates = {}
  for i, f in ipairs(fans) do
    local divisor = (seen[f.low[1]] & f.low[2]) >> f.low[3]
    if (seen[f.high[1]] & f.high[2]) ~= 0 then
      divisor = divisor | 4
    end
    local input = true
    if f.present then
      input = (seen[f.present[1]] & f.present[2]) == f.present[3] and s.pins and s.pins[f.pin]
    end
    local ours = step.written[i] == nil or step.written[i] == divisor
    if seen[f.count] == 0xff and input and divisor < DIVISOR_MAX and ours then
      candidates[#candidates + 1] = { index = i, fan = f, divisor = divisor }
    end
  end
  return candidates
end

-- Candidates not in speed cruise, each with its limit; nil if a read stopped.
local function divisor_reads(s, step, candidates)
  local kind = s.row.kind
  if kind and step.kind == nil then
    step.kind = rm(s, kind[1])
    if step.kind == nil then
      return nil
    end
  end
  if kind and step.kind ~= kind[2] then
    return {}
  end
  local modes, left = {}, {}
  for _, c in ipairs(candidates) do
    local mode = c.fan.mode
    local cruise = false
    if mode then
      if modes[mode[1]] == nil then
        modes[mode[1]] = rm(s, mode[1])
        if modes[mode[1]] == nil then
          return nil
        end
      end
      cruise = ((modes[mode[1]] >> mode[2]) & 3) == MODE_SPEED_CRUISE
    end
    if not cruise then
      left[#left + 1] = c
    end
  end
  for _, c in ipairs(left) do
    c.limit = rm(s, c.fan.limit)
    if c.limit == nil then
      return nil
    end
  end
  return left
end

-- Reads hardware monitor registers of the chip at a slot.
function read(input)
  if not ksi.hw.port_read then
    ksi.trace('no port functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input < 8 or (#input % 4) ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local s, refused = session(input)
  if not s then
    return refused
  end
  local lock <close>, failed = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', failed)
    return failed
  end
  local putback <close> = setmetatable({}, {
    __close = function()
      finish(s, nt.STATUS_SUCCESS)
    end,
  })
  -- The EC access bits cleared for the call are set again, a few times if
  -- another agent is in the way; what is still owed is set by a later call.
  local ec <close> = setmetatable({}, {
    __close = function()
      if not s.ec_cleared then
        return
      end
      s.ec_cleared = false
      for attempt = 1, EC_RESTORE_MAX do
        if attempt > 1 then
          ksi.sleep(1)
        end
        if ec_access(s, true) == nt.STATUS_SUCCESS then
          owed[s.port] = nil
          return
        end
      end
    end,
  })
  local k = kept[s.port]
  local status, monitor
  if k then
    s.row, s.base, monitor, s.family = k.row, k.base, k.monitor, k.family
    s.chip = k.chip
    s.ec_bits = k.ec_bits
    s.denied = k.denied
    s.pins = k.pins
  else
    if not probe(s) then
      return nt.STATUS_NOT_FOUND
    end
    s.pins_wanted = not ksi.volatile
    status = identify_chip(s)
    if not nt.NT_SUCCESS(status) then
      return status
    end
    monitor = s.row.monitor()
  end
  if s.ec_bits ~= 0 then
    if not ksi.volatile then
      owed[s.port] = s.ec_bits
    end
    s.ec_cleared = true
    status = ec_access(s, false)
    if status ~= nt.STATUS_SUCCESS then
      return status
    end
  end
  local count = (#input - 4) // 4
  local any = false
  for i = 1, count do
    if permitted(monitor, string.unpack('<I4', input, 1 + 4 * i)) then
      any = true
    end
  end
  if not any then
    ksi.trace('no register asked for is permitted')
    return nt.STATUS_INVALID_PARAMETER
  end
  local bank <close> = setmetatable({}, {
    __close = function()
      put_back_bank(s)
    end,
  })
  -- Bank 0 is selected for the call on the banked ITE chips; the bank found
  -- is put back unless another agent moved it since.
  local ite_bank <close> = setmetatable({}, {
    __close = function()
      if not s.bank_moved then
        return
      end
      s.bank_moved = false
      local value = rm(s, 0x06)
      if not value or ((value & 0xe0) ~= 0 and (value & 0xe0) ~= s.bank_selected) then
        ksi.trace('bank 0x%02x not restored: 0x06 is %s', s.bank_found, tostring(value))
        kept[s.port] = nil
        return
      end
      ksi.hw.port_write(s.base + 5, 1, 0x06)
      ksi.hw.port_write(s.base + 6, 1, (value & 0x1f) | (s.bank_found & 0xe0))
    end,
  })
  if s.family.family == FAMILY_ITE and ITE_BANKED[s.chip] then
    s.bank_found = rm(s, 0x06)
    if not s.bank_found then
      return nt.STATUS_RETRY
    end
    if (s.bank_found & 0xe0) ~= 0 then
      -- Set first: a limit between the write and its check still puts back.
      s.bank_moved = true
      ksi.hw.port_write(s.base + 5, 1, 0x06)
      ksi.hw.port_write(s.base + 6, 1, s.bank_found & 0x1f)
      if rm(s, 0x06) ~= (s.bank_found & 0x1f) then
        s.bank_moved = false
        return nt.STATUS_RETRY
      end
    end
  end
  status = vendor(s, monitor)
  if nt.NT_SUCCESS(status) and k and s.family.paged then
    status = customer(s, k.customer)
  end
  if not nt.NT_SUCCESS(status) then
    kept[s.port] = nil
    return status
  end
  if not on_bank_zero(s, monitor) then
    return nt.STATUS_RETRY
  end
  local output = {}
  local stopped = false
  local changes, change_of = {}, {}
  local seen = {}
  for i = 1, count do
    local reg = string.unpack('<I4', input, 1 + 4 * i)
    local item = nt.STATUS_ACCESS_DENIED
    local value = 0
    if permitted(monitor, reg) and not (s.denied and s.denied[reg]) then
      item = nt.STATUS_RETRY
      if s.family.paged then
        item, value = rp(s, reg)
      elseif not stopped then
        if reg > 0xff and s.family.family == FAMILY_ITE and ITE_BANKED[s.chip] then
          -- Bank 0 again after the read; the close handler puts back a bank left.
          value = nil
          local found = rm(s, 0x06)
          if found and (found & 0xe0) ~= 0 then
            ksi.trace('bank 0x%02x selected before register 0x%04x', found, reg)
            kept[s.port] = nil
            return nt.STATUS_RETRY
          end
          if found then
            s.bank_moved = true
            s.bank_selected = (reg >> 8) << 5
            ksi.hw.port_write(s.base + 5, 1, 0x06)
            ksi.hw.port_write(s.base + 6, 1, (found & 0x1f) | s.bank_selected)
            local now = rm(s, 0x06)
            if not now or (now & 0xe0) ~= s.bank_selected then
              ksi.trace('bank 0x%02x not selected: 0x06 is %s', s.bank_selected, tostring(now))
              kept[s.port] = nil
              return nt.STATUS_RETRY
            end
            value = rm(s, reg)
            now = rm(s, 0x06)
            if not now then
              kept[s.port] = nil
              return nt.STATUS_RETRY
            end
            if (now & 0xe0) ~= s.bank_selected then
              ksi.trace('bank 0x%02x selected under register 0x%04x', now, reg)
              s.bank_selected = nil
              kept[s.port] = nil
              return nt.STATUS_RETRY
            end
            ksi.hw.port_write(s.base + 5, 1, 0x06)
            ksi.hw.port_write(s.base + 6, 1, now & 0x1f)
            now = rm(s, 0x06)
            if not now or (now & 0xe0) ~= 0 then
              ksi.trace('bank 0 not selected again: 0x06 is %s', tostring(now))
              kept[s.port] = nil
              return nt.STATUS_RETRY
            end
            s.bank_selected = nil
          end
        else
          value = rm(s, reg)
        end
        stopped = (value == nil)
        item = stopped and nt.STATUS_RETRY or nt.STATUS_SUCCESS
        value = value or 0
        if s.row.fans and not stopped then
          seen[reg] = value
        end
        for _, e in ipairs(not stopped and s.row.sets or {}) do
          if e[1] == reg and (value & e[2]) ~= e[2] then
            local change = change_of[reg]
            if not change then
              change = { reg = reg, old = value, new = value }
              changes[#changes + 1] = change
              change_of[reg] = change
            end
            change.new = change.new | e[2]
          end
        end
      end
    else
      ksi.trace('register 0x%x is not permitted', reg)
    end
    output[i] = string.pack('<i4I4', item, value)
  end
  if not stopped and not on_bank_zero(s, monitor) then
    return nt.STATUS_RETRY
  end
  -- Set once per kept identification, never put back; the output keeps what
  -- was read.
  local enabled = k and k.enabled
  local step = k and k.step
  if not k and s.row.fans then
    step = { written = {} }
  end
  local left = {}
  if not stopped then
    local candidates = divisor_candidates(s, seen, step)
    if candidates and #candidates > 0 then
      left = divisor_reads(s, step, candidates)
      if not left then
        stopped, left = true, {}
      end
    end
  end
  local old, copy, order = {}, {}, {}
  if not stopped and not enabled and #changes > 0 then
    enabled = true
    for _, change in ipairs(changes) do
      old[change.reg], copy[change.reg] = change.old, change.new
      order[#order + 1] = change.reg
    end
  end
  if not stopped and #left > 0 then
    for _, c in ipairs(left) do
      local f, divisor = c.fan, c.divisor + 1
      for _, reg in ipairs({ f.low[1], f.high[1] }) do
        old[reg] = seen[reg]
        copy[reg] = copy[reg] or seen[reg]
      end
      copy[f.low[1]] = (copy[f.low[1]] & ~f.low[2]) | ((divisor & 3) << f.low[3])
      if (divisor & 4) ~= 0 then
        copy[f.high[1]] = copy[f.high[1]] | f.high[2]
      else
        copy[f.high[1]] = copy[f.high[1]] & ~f.high[2]
      end
    end
    -- Bit 0 does not read back: set while fan 5 is an input, never cleared.
    local control, five = s.row.control, s.row.fans[5]
    if control and copy[control[1]] and copy[control[1]] ~= seen[control[1]] and five then
      local input = (seen[five.present[1]] & five.present[2]) == five.present[3]
      if input and s.pins and s.pins[5] then
        copy[control[1]] = copy[control[1]] | control[2]
      end
    end
    local first = order
    order = {}
    for _, reg in ipairs(DIVISOR_ORDER) do
      order[#order + 1] = reg
    end
    for _, reg in ipairs(first) do
      order[#order + 1] = reg
    end
  end
  local done = {}
  if not stopped then
    for _, reg in ipairs(order) do
      if not done[reg] and copy[reg] and copy[reg] ~= old[reg] then
        done[reg] = true
        if not wm(s, reg, old[reg], copy[reg]) then
          stopped = true
          break
        end
      end
    end
  end
  if not stopped then
    for _, c in ipairs(left) do
      step.written[c.index] = c.divisor + 1
    end
    for _, c in ipairs(left) do
      local halve = c.limit >= LIMIT_MIN and c.limit ~= LIMIT_NONE
      if halve and not wm(s, c.fan.limit, c.limit, c.limit >> 1) then
        stopped = true
        break
      end
    end
  end
  if stopped then
    kept[s.port] = nil
  elseif k then
    k.enabled = enabled
  elseif not ksi.volatile and s.family.remember ~= false then
    kept[s.port] = {
      row = s.row,
      base = s.base,
      monitor = monitor,
      family = s.family,
      chip = s.chip,
      customer = s.customer,
      ec_bits = s.ec_bits,
      enabled = enabled,
      denied = s.denied,
      pins = s.pins,
      step = step,
    }
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

local function forget_bus(s)
  if kept.buses then
    kept.buses[s.port] = nil
  end
end

-- A transfer found running: STATUS_RETRY, or nil once seen a second apart.
local function master_running(s)
  local record = s.record
  if not record then
    ksi.trace('the register host is busy')
    return nt.STATUS_RETRY
  end
  local now = ksi.time()
  if not record.running then
    record.running = now
    ksi.trace('the register host is busy')
    return nt.STATUS_RETRY
  end
  if now - record.running < STALE_MIN then
    ksi.trace('the register host is still busy')
    return nt.STATUS_RETRY
  end
  ksi.trace('transfer found running for %d ms is started over', (now - record.running) // 10000)
  record.running = nil
  return nil
end

-- Reads out bytes left in the register host's FIFO.
local function master_drain(b, sts)
  local n = 0
  while sts & MASTER_EMPTY == 0 and n < MASTER_DRAIN_MAX do
    ksi.hw.port_read(b + MASTER_DATA, 1)
    sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
    n = n + 1
  end
  return sts
end

-- A byte or word read, or with data a byte write: status, value, stop.
local function master_xfer(s, address, command, protocol, data)
  local b = s.master
  local sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
  if sts & (MASTER_EMPTY | MASTER_FULL) == (MASTER_EMPTY | MASTER_FULL) then
    ksi.trace('the register host at 0x%x reads 0x%02x', b, sts)
    forget_bus(s)
    return nt.STATUS_DEVICE_NOT_READY, 0, true
  end
  local over = false
  if sts & MASTER_ACTIVE == 0 then
    if s.record then
      s.record.running = nil
    end
  else
    local refused = master_running(s)
    if refused then
      return refused, 0, true
    end
    over = true
  end
  if sts & MASTER_EMPTY == 0 then
    for _ = 1, MASTER_DRAIN_MAX do
      ksi.hw.port_read(b + MASTER_DATA, 1)
      sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
      if not over and sts & MASTER_ACTIVE ~= 0 then
        local refused = master_running(s)
        if refused then
          return refused, 0, true
        end
        over = true
      end
      if sts & MASTER_EMPTY ~= 0 then
        break
      end
    end
    if sts & MASTER_EMPTY == 0 then
      ksi.trace('the register host FIFO does not empty')
      return nt.STATUS_DEVICE_NOT_READY, 0, true
    end
  end
  local err = ksi.hw.port_read(b + MASTER_ERROR, 1)
  if err ~= 0 then
    ksi.hw.port_write(b + MASTER_ERROR, 1, err)
    err = ksi.hw.port_read(b + MASTER_ERROR, 1)
    if err ~= 0 then
      ksi.trace('host error 0x%02x does not clear', err)
      return nt.STATUS_DEVICE_NOT_READY, 0, true
    end
  end
  s.started = true
  ksi.hw.port_write(b + MASTER_ADDRESS, 1, address << 1)
  if data then
    ksi.hw.port_write(b + MASTER_OPERATION, 1, MASTER_WRITE_BYTE)
    ksi.hw.port_write(b + MASTER_INDEX, 1, command)
    ksi.hw.port_write(b + MASTER_DATA, 1, data)
  else
    local operation = MASTER_READ_BYTE
    if protocol == 1 then
      operation = MASTER_READ_WORD
    end
    ksi.hw.port_write(b + MASTER_OPERATION, 1, operation)
    ksi.hw.port_write(b + MASTER_INDEX, 1, command)
  end
  ksi.hw.port_write(b + MASTER_CONTROL, 1, MASTER_START)
  -- Done on data or an error, a write also once it ran or took its byte.
  local limit = ksi.time() + MASTER_WAIT_MAX * 10000
  local looks = 0
  local active, ran, done = false, false, false
  ksi.stall(MASTER_SPIN)
  while true do
    sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
    active = sts & MASTER_ACTIVE ~= 0
    if active then
      ran = true
    elseif data then
      done = ran or sts & MASTER_EMPTY ~= 0 or ksi.hw.port_read(b + MASTER_ERROR, 1) ~= 0
    else
      done = sts & MASTER_EMPTY == 0 or ksi.hw.port_read(b + MASTER_ERROR, 1) ~= 0
    end
    if done or ksi.time() >= limit then
      break
    end
    if looks < MASTER_SPINS_MAX then
      ksi.stall(MASTER_SPIN)
    else
      ksi.sleep(1)
    end
    looks = looks + 1
  end
  if not done then
    ksi.trace('transfer to 0x%x timed out', address)
    if active then
      ksi.hw.port_write(b + MASTER_CONTROL, 1, MASTER_RESET)
    end
    if data then
      master_drain(b, ksi.hw.port_read(b + MASTER_STATUS, 1))
    end
    return nt.STATUS_IO_TIMEOUT, 0, true
  end
  local status, stop = nt.STATUS_SUCCESS, false
  err = ksi.hw.port_read(b + MASTER_ERROR, 1)
  if err ~= 0 then
    ksi.hw.port_write(b + MASTER_ERROR, 1, err)
    if err & MASTER_NO_ACK ~= 0 then
      ksi.trace('0x%x does not answer', address)
      status = nt.STATUS_NO_SUCH_DEVICE
    else
      ksi.trace('transfer to 0x%x failed: 0x%02x', address, err)
      status, stop = nt.STATUS_RETRY, true
    end
  end
  if data then
    sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
    if sts & MASTER_ACTIVE ~= 0 then
      ksi.trace('another transfer runs on the register host')
      return nt.STATUS_RETRY, 0, true
    end
    master_drain(b, sts)
    return status, 0, stop
  end
  if status ~= nt.STATUS_SUCCESS then
    return status, 0, stop
  end
  local value = ksi.hw.port_read(b + MASTER_DATA, 1)
  if protocol == 1 then
    sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
    if sts & MASTER_EMPTY ~= 0 then
      ksi.trace('0x%x gave one byte to a word read', address)
      return nt.STATUS_DEVICE_DATA_ERROR, 0, false
    end
    value = value | (ksi.hw.port_read(b + MASTER_DATA, 1) << 8)
  end
  sts = ksi.hw.port_read(b + MASTER_STATUS, 1)
  if sts & MASTER_EMPTY == 0 or sts & MASTER_ACTIVE ~= 0 then
    ksi.trace('another transfer runs on the register host')
    return nt.STATUS_RETRY, 0, true
  end
  return nt.STATUS_SUCCESS, value, false
end

-- A byte, word or block read, or with data a byte write, through the request
-- registers: status, value (a block's count), stop and a block's bytes.
local function request_xfer(s, address, command, protocol, data)
  local status, ctl = rp(s, REQUEST_CONTROL)
  if not nt.NT_SUCCESS(status) then
    return status, 0, true
  end
  if ctl & REQUEST_RUNNING == 0 then
    if s.record then
      s.record.running = nil
    end
  else
    local refused = master_running(s)
    if refused then
      return refused, 0, true
    end
  end
  status = wp(s, REQUEST_CONTROL, REQUEST_PREPARE)
  if not nt.NT_SUCCESS(status) then
    return status, 0, true
  end
  status, ctl = rp(s, REQUEST_CONTROL)
  local sleeps = 0
  while nt.NT_SUCCESS(status) and ctl & REQUEST_PREPARING ~= 0 and sleeps < REQUEST_PREPARE_MAX do
    ksi.sleep(1)
    sleeps = sleeps + 1
    status, ctl = rp(s, REQUEST_CONTROL)
  end
  if not nt.NT_SUCCESS(status) then
    return status, 0, true
  end
  if ctl & REQUEST_PREPARING ~= 0 and not s.unprepared then
    s.unprepared = true
    ksi.trace('the request interface stays preparing')
  end
  local operation = REQUEST_READ_BYTE
  if data then
    operation = REQUEST_WRITE_BYTE
  elseif protocol == 1 then
    operation = REQUEST_READ_WORD
  elseif protocol == 2 then
    operation = REQUEST_READ_BLOCK
  end
  local writes = {
    { REQUEST_OPERATION, operation },
    { REQUEST_ADDRESS, address << 1 },
    { REQUEST_COMMAND, command },
  }
  if data then
    writes[4] = { REQUEST_DATA_OUT, data }
  end
  for _, w in ipairs(writes) do
    status = wp(s, w[1], w[2])
    if not nt.NT_SUCCESS(status) then
      return status, 0, true
    end
  end
  s.started = true
  status = wp(s, REQUEST_CONTROL, REQUEST_START)
  if not nt.NT_SUCCESS(status) then
    return status, 0, true
  end
  local limit = ksi.time() + REQUEST_WAIT_MAX * 10000
  local looks = 0
  while true do
    status, ctl = rp(s, REQUEST_CONTROL)
    if not nt.NT_SUCCESS(status) then
      return status, 0, true
    end
    if ctl & REQUEST_RUNNING == 0 then
      break
    end
    if ksi.time() >= limit then
      ksi.trace('request to 0x%x timed out', address)
      return nt.STATUS_IO_TIMEOUT, 0, true
    end
    if looks < REQUEST_SPINS_MAX then
      ksi.stall(REQUEST_SPIN)
    else
      ksi.sleep(1)
    end
    looks = looks + 1
  end
  local result = REQUEST_RESULT
  if s.chip >> 8 == 0xd5 then
    result = REQUEST_RESULT + 1
  end
  local code
  status, code = rp(s, result)
  if not nt.NT_SUCCESS(status) then
    return status, 0, true
  end
  local value, block = 0, nil
  if code ~= 0 then
    ksi.trace('request to 0x%x ended with 0x%02x', address, code)
    status = nt.STATUS_DEVICE_DATA_ERROR
  elseif not data then
    status, value = rp(s, REQUEST_DATA)
    if nt.NT_SUCCESS(status) and protocol == 1 then
      local high
      status, high = rp(s, REQUEST_DATA + 1)
      value = value | (high << 8)
    elseif nt.NT_SUCCESS(status) and protocol == 2 then
      if value == 0 or value > REQUEST_BLOCK_MAX then
        ksi.trace('0x%x answered a block of %d bytes', address, value)
        status, value = nt.STATUS_DEVICE_DATA_ERROR, 0
      else
        local bytes = {}
        for i = 1, value do
          local byte
          status, byte = rp(s, REQUEST_DATA + i)
          if not nt.NT_SUCCESS(status) then
            break
          end
          bytes[i] = string.char(byte)
        end
        block = table.concat(bytes)
      end
    end
    if not nt.NT_SUCCESS(status) and status ~= nt.STATUS_DEVICE_DATA_ERROR then
      return status, 0, true
    end
  end
  local astatus, after = rp(s, REQUEST_CONTROL)
  if not nt.NT_SUCCESS(astatus) then
    return astatus, 0, true
  end
  if after & REQUEST_RUNNING ~= 0 then
    ksi.trace('another request began on the request interface')
    return nt.STATUS_RETRY, 0, true
  end
  if not nt.NT_SUCCESS(status) then
    return status, 0, false
  end
  return status, value, false, block
end

-- What a device no line names is: GENERIC_PAGED, GENERIC, or false; nil, a
-- status and the stop flag when a read met contention.
local function generic(s, a, xfer, revision, counts)
  if GENERIC_REVISIONS[revision] == nil then
    return false
  end
  if counts then
    if counts[1] == revision or counts[2] == revision then
      return false
    end
  else
    for _, command in ipairs({ 0x99, 0x9a }) do
      local st, count, stop = xfer(s, a, command, 0)
      if st == nt.STATUS_RETRY or stop then
        return nil, st, stop
      end
      if nt.NT_SUCCESS(st) and count == revision then
        return false
      end
    end
  end
  if not GENERIC_REVISIONS[revision] then
    return GENERIC
  end
  local ps, page, pstop = xfer(s, a, BUS_PAGE, 0)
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

-- Identifies the device at an address: true for a listed regulator,
-- GENERIC_PAGED or GENERIC for an unlisted one, false otherwise; nil, a
-- status and stop on contention. A kept false is retried after its back-off.
local function bus_identified(s, a, xfer)
  local held = s.devices[a]
  if held == false and s.negatives[a] and not nt.backing_off(s.negatives[a]) then
    held = nil
    s.devices[a] = nil
  end
  if held ~= nil and type(held) ~= 'number' then
    return held
  end
  local rs, revision, abort = xfer(s, a, 0x98, 0)
  if not nt.NT_SUCCESS(rs) then
    return nil, rs, abort
  end
  local known = false
  local counts
  if xfer == request_xfer then
    -- A block not read is empty; contention leaves the device unknown.
    local blocks = {}
    for i, command in ipairs({ 0x99, 0x9a, 0xad }) do
      local bs, _, babort, block = xfer(s, a, command, 2)
      if bs == nt.STATUS_RETRY or babort then
        return nil, bs, babort
      end
      blocks[i] = ''
      if nt.NT_SUCCESS(bs) then
        blocks[i] = block
      end
    end
    local device = blocks[3]
    if string.byte(device, #device) == 0 then
      device = string.sub(device, 1, #device - 1)
    end
    known = blocks[1] == 'RI' and blocks[2] == '\x6c\x00'
    for _, d in ipairs(BUS_DEVICES) do
      if (not d[1] or d[1] == revision) and device == d[2] then
        known = true
      end
    end
  else
    -- A word not read is 0; contention leaves the device unknown.
    local words = {}
    for i, command in ipairs({ 0x99, 0x9a, 0xad }) do
      local ws, word, wabort = xfer(s, a, command, 1)
      if ws == nt.STATUS_RETRY or wabort then
        return nil, ws, wabort
      end
      words[i] = 0
      if nt.NT_SUCCESS(ws) then
        words[i] = word
      end
    end
    for _, d in ipairs(BUS_WORD_DEVICES) do
      local device = not d[4]
      for _, word in ipairs(d[4] or {}) do
        device = device or word == words[3]
      end
      if
        (not d[1] or d[1] == revision)
        and (not d[2] or d[2] == words[1])
        and (not d[3] or d[3] == words[2])
        and device
      then
        known = true
      end
    end
    counts = { words[1] & 0xff, words[2] & 0xff }
  end
  if known then
    s.devices[a] = true
    s.negatives[a] = nil
    return true
  end
  local misses = (held or 0) + 1
  if misses < BUS_MISSES_MAX then
    s.devices[a] = misses
    return false
  end
  if not s.record then
    s.devices[a] = false
    return false
  end
  local answer, gs, gstop = generic(s, a, xfer, revision, counts)
  if answer == nil then
    return nil, gs, gstop
  end
  s.devices[a] = answer
  if answer == false then
    s.negatives[a] = nt.backoff(s.negatives[a])
  else
    s.negatives[a] = nil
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

-- A read on the run's page; the page found is put back unless it moved.
local function bus_paged(s, entries, first, last, xfer, output)
  local e = entries[first]
  local a = e[1]
  local function all(status)
    for i = first, last do
      output[i] = { status, 0 }
    end
  end
  local known, refused, stops = bus_identified(s, a, xfer)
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
  local es, original, abort = xfer(s, a, BUS_PAGE, 0)
  if not nt.NT_SUCCESS(es) then
    all(es)
    return abort
  end
  local pending = false
  -- A transfer cut short by a limit leaves the host busy for a while.
  local function settled(...)
    local st, v
    for _ = 1, BUS_PUT_BACK_TRIES do
      st, v = xfer(s, a, BUS_PAGE, 0, ...)
      if st ~= nt.STATUS_RETRY then
        break
      end
      if xfer == request_xfer then
        ksi.sleep(1)
      else
        ksi.stall(100)
      end
    end
    return st, v
  end
  local function put_back()
    release_page(s)
    local ws = settled(original)
    local rs, back = settled()
    pending = false
    return nt.NT_SUCCESS(ws) and nt.NT_SUCCESS(rs) and back == original
  end
  local guard <close> = setmetatable({}, {
    __close = function()
      if pending and not put_back() and known == GENERIC_PAGED then
        s.devices[a] = GENERIC
      end
    end,
  })
  if original ~= e[4] then
    pending = true
    local written, _, writeAbort = xfer(s, a, BUS_PAGE, 0, e[4])
    es, abort = written, writeAbort
    local now
    if nt.NT_SUCCESS(es) then
      es, now, abort = xfer(s, a, BUS_PAGE, 0)
    end
    if not nt.NT_SUCCESS(es) or now ~= e[4] then
      ksi.trace('0x%x did not take page %d', a, e[4])
      local back = put_back()
      local failure = es
      if nt.NT_SUCCESS(es) then
        failure = nt.STATUS_DEVICE_DATA_ERROR
      end
      if known == GENERIC_PAGED and ((failure ~= nt.STATUS_RETRY and not abort) or not back) then
        s.devices[a] = GENERIC
      end
      all(failure)
      return abort
    end
  end
  local stop = readings()
  local cs, current = xfer(s, a, BUS_PAGE, 0)
  if nt.NT_SUCCESS(cs) and current ~= e[4] then
    ksi.trace('another agent moved 0x%x to page %d', a, current)
    if known == GENERIC_PAGED and pending then
      s.record.moved = s.record.moved or {}
      local moved = (s.record.moved[a] or 0) + 1
      if moved >= BUS_MISSES_MAX then
        s.record.moved[a] = nil
        s.devices[a] = GENERIC
      else
        s.record.moved[a] = moved
      end
    end
    pending = false
    all(nt.STATUS_RETRY)
    return false
  end
  if known == GENERIC_PAGED and pending and nt.NT_SUCCESS(cs) and s.record.moved then
    s.record.moved[a] = nil
  end
  if pending and not put_back() then
    ksi.trace('page %d of 0x%x not put back', original, a)
    if known == GENERIC_PAGED then
      s.devices[a] = GENERIC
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

-- The first row of BUS_BOARDS that lists the board, or nil.
local function bus_row()
  for _, row in ipairs(BUS_BOARDS) do
    if board_listed(row) then
      return row
    end
  end
  return nil
end

-- Whether a row permits an entry's address, command and protocol.
local function bus_permitted(row, e)
  local address = false
  for _, a in ipairs(row.addresses) do
    address = address or a == e[1]
  end
  if not address then
    return false
  end
  for _, line in ipairs(BUS_READS[row.kind]) do
    if e[2] >= line[1] and e[2] <= line[2] and line[3 + e[3]] then
      return true
    end
  end
  return false
end

-- Identifies the chip of a board row at the session's port and keeps it.
local function bus_chip(s, row)
  forget_bus(s)
  s.bus = row
  if not probe(s) then
    return nt.STATUS_NOT_FOUND
  end
  local status = identify_chip(s)
  if not nt.NT_SUCCESS(status) then
    return status
  end
  if s.family.family ~= row.family or s.chip < row.first or s.chip > row.last then
    ksi.trace('chip 0x%04x is not the one of the board row', s.chip)
    return nt.STATUS_NOT_SUPPORTED
  end
  if row.kind == BUS_MASTER then
    local sts = ksi.hw.port_read(s.master + MASTER_STATUS, 1)
    if sts & (MASTER_EMPTY | MASTER_FULL) == (MASTER_EMPTY | MASTER_FULL) then
      ksi.trace('no register host at 0x%x: 0x%02x', s.master, sts)
      return nt.STATUS_DEVICE_NOT_READY
    end
  end
  s.devices = {}
  s.negatives = {}
  if not ksi.volatile then
    s.record = {
      row = s.row,
      family = s.family,
      base = s.base,
      master = s.master,
      chip = s.chip,
      customer = s.customer,
      devices = s.devices,
      negatives = s.negatives,
    }
    kept.buses = kept.buses or {}
    kept.buses[s.port] = s.record
  end
  return nt.STATUS_SUCCESS
end

-- The kind, chip, host base and addresses of the board's chip bus.
function bus_identify(input)
  if not ksi.hw.port_read then
    ksi.trace('no port functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input ~= 4 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local s, refused = session(input)
  if not s then
    return refused
  end
  local row = bus_row()
  if not row then
    ksi.trace('the board has no chip bus')
    return nt.STATUS_NOT_SUPPORTED
  end
  local bus <close>, failed = ksi.lock('smbus')
  if not bus then
    ksi.trace('the smbus lock was not taken: 0x%08x', failed)
    return failed
  end
  local lock <close>, refusal = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', refusal)
    return refusal
  end
  local putback <close> = setmetatable({}, {
    __close = function()
      finish(s, nt.STATUS_SUCCESS)
    end,
  })
  local status = bus_chip(s, row)
  if not nt.NT_SUCCESS(status) then
    return status
  end
  local base = s.master or s.base
  local output = { string.pack('<I4I4I4I4', row.kind, s.chip, base, #row.addresses) }
  for i = 1, BUS_ADDRESSES_MAX do
    output[i + 1] = string.char(row.addresses[i] or 0)
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- Reads bytes, words and blocks of the devices on the board's chip bus at a
-- slot.
function bus_read(input)
  if not ksi.hw.port_read then
    ksi.trace('no port functions')
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input < 8 or (#input - 4) % 4 ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local entries = {}
  for i = 1, (#input - 4) // 4 do
    local address, command, protocol, page = string.unpack('<I1I1I1I1', input, 5 + (i - 1) * 4)
    local page_max = 0
    if protocol == 3 or protocol == 4 then
      page_max = BUS_PAGE_MAX
    end
    if address > 0x7f or protocol > 4 or page > page_max then
      ksi.trace('entry %d malformed', i)
      return nt.STATUS_INVALID_PARAMETER
    end
    entries[i] = { address, command, protocol, page }
  end
  local s, refused = session(input)
  if not s then
    return refused
  end
  local row = bus_row()
  if not row then
    ksi.trace('the board has no chip bus')
    return nt.STATUS_NOT_SUPPORTED
  end
  local allowed = 0
  for _, e in ipairs(entries) do
    e.allowed = bus_permitted(row, e)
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
  local bus <close>, failed = ksi.lock('smbus')
  if not bus then
    ksi.trace('the smbus lock was not taken: 0x%08x', failed)
    return failed
  end
  local lock <close>, refusal = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', refusal)
    return refusal
  end
  local putback <close> = setmetatable({}, {
    __close = function()
      finish(s, nt.STATUS_SUCCESS)
    end,
  })
  local k = kept.buses and kept.buses[s.port]
  if k then
    s.row, s.family, s.base, s.master, s.chip = k.row, k.family, k.base, k.master, k.chip
    s.record = k
    s.devices = k.devices
    s.negatives = k.negatives
    if s.family.paged then
      local status = customer(s, k.customer)
      if not nt.NT_SUCCESS(status) then
        forget_bus(s)
        return status
      end
    end
  else
    local status = bus_chip(s, row)
    if not nt.NT_SUCCESS(status) then
      return status
    end
  end
  local xfer = master_xfer
  if row.kind == BUS_REQUEST then
    xfer = request_xfer
  end
  local output = {}
  local stopped = false
  local i = 1
  while i <= #entries do
    local e = entries[i]
    local last = i
    if not e.allowed then
      output[i] = { nt.STATUS_ACCESS_DENIED, 0 }
    elseif stopped then
      output[i] = { nt.STATUS_CANCELLED, 0 }
    elseif e[3] == 3 or e[3] == 4 then
      while last < #entries do
        local n = entries[last + 1]
        if not n.allowed or (n[3] ~= 3 and n[3] ~= 4) or n[1] ~= e[1] or n[4] ~= e[4] then
          break
        end
        last = last + 1
      end
      stopped = bus_paged(s, entries, i, last, xfer, output)
    else
      local es, value, abort, block = xfer(s, e[1], e[2], e[3])
      if block then
        e.block = block
        value = #block
      end
      output[i] = { es, value }
      stopped = abort
    end
    i = last + 1
  end
  local records = {}
  local blocks = {}
  for n, o in ipairs(output) do
    records[n] = string.pack('<i4I4', o[1], o[2])
    if nt.NT_SUCCESS(o[1]) and entries[n].block then
      blocks[#blocks + 1] = entries[n].block
    end
  end
  return nt.STATUS_SUCCESS, table.concat(records) .. table.concat(blocks)
end
