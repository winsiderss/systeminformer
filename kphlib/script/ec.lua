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
-- Reads bytes of an ACPI embedded controller through its command and data
-- ports, under the Global Lock when _GLK asks; only the boards listed below
-- are read, and those with banks switch them.
--

local nt = require('nt')

local OBF = 0x01
local IBF = 0x02
local RD_EC = 0x80
local WR_EC = 0x81
local FLOATING = 0xff
local PORT = 2
local WAIT_US = 50
local WAIT_SPINS = 88
local WAIT_MS = 100
local PUT_BACK_ROUNDS = 2000
local SETTLE_ROUNDS = 20
local GLOBAL_LOCK_MS = 100
local EVAL_MS = 100
local STALE_MIN = 10000000

-- Sensor kinds: temperature in degrees C (signed), voltage in mV, current in A,
-- fan in RPM, flow in counts of 0.024 l/min, duration in counts of two seconds.
local TEMPERATURE = 1
local VOLTAGE = 2
local CURRENT = 3
local FAN = 4
local POWER = 5
local FLOW = 6
local DURATION = 7
-- Sums: a voltage in counts of 0.02 V, a current in counts of 2 A, a
-- temperature in counts of 2 degrees.
local VOLTAGE_SUM = 8
local CURRENT_SUM = 9
local TEMPERATURE_SUM = 10
-- A CPU core voltage and current, whose product is the core power.
local CORE_VOLTAGE = 11
local CORE_CURRENT = 12

-- A sensor's form: little-endian bytes, and a value of 2^-n of the unit; a
-- temperature read unsigned, none at 125 and above; a voltage in counts of
-- 3.128 mV, none at 8000h; a voltage of the word's high ten bits over 320, or
-- over 317.0577 with none when the first byte is FFh; a fan of 478000 over the
-- word, none from 1 to 28h.
local LITTLE = 0x10
local UNSIGNED = 0x20
local COUNTS_3128 = 0x40
local RECIPROCAL = 0x40
local TEN_BIT = 0x80
local TEN_BIT_317 = 0x81
local STEP_6250 = 0x20

local BOARD_MANUFACTURER = 'ASUSTeK COMPUTER INC.'
local MSI_MANUFACTURER = 'Micro-Star International'
local MSI_FIRMWARE = 0xa0
local MSI_FIRMWARE_LENGTH = 12
local MSI_CPU = 0x68
local MSI_GPU = 0x80
local MSI_YEAR = 0xb0
local MSI_YEAR_LENGTH = 4
local BANK_REGISTER = 0xff
local RESTING_BANK = 0
local RAIL_PLACE = 1
local RAIL_BANK = 4
local RAIL_ENABLE = 0x00
local RAIL_ENABLE_BIT = 0x02
local RAIL_ENABLE_MASK = 0x03
local RAIL_INDEX = 0x02
local RAIL_TEMPERATURE = 0x17
local RAIL_CURRENT = 0x19
local RAIL_VOLTAGE = 0x1b
local RAIL_POWER = 0x1d
local FAN_PLACE = 2
local FAN_SELECT = 0x43
local FAN_WORD = 0x57
local SECOND_PLACE = 3
-- The second controller: no device and no Global Lock of its own.
local SECOND = { data = 0x68, command = 0x6c }

-- The VRM rails behind the index at bank 4 02h, named by selector.
local RAILS = {
  three = { 'VRM Vcore', 'VRM SOC', 'VRM VMISC' },
  five = { 'VRM Vcore0', 'VRM VDDSOC', 'VRM Vcore1', 'VRM VDDIO', 'VRM VDD11 / MC' },
}

-- Each family: sensor -> { kind, size, bank, register, label, form, place,
-- selector }; a size above 1 is big-endian unless form is LITTLE.
local FAMILIES = {
  amd_400 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_cpu = { TEMPERATURE, 1, 0, 0x3b, 'CPU' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    in_cpu_core = { CORE_VOLTAGE, 2, 0, 0xa2, 'CPU Core' },
    in_cpu_soc = { VOLTAGE, 2, 0, 0xa4, 'CPU SOC' },
    in_1v05_standby = { VOLTAGE, 2, 0, 0x90, '1.05V Standby', COUNTS_3128 },
    fan_cpu_opt = { FAN, 2, 0, 0xbc, 'CPU Optional Fan' },
    fan_vrm_hs = { FAN, 2, 0, 0xb2, 'VRM Heatsink Fan' },
    fan_water_flow = { FAN, 2, 0, 0xb4, 'Water Flow' },
    curr_cpu = { CORE_CURRENT, 1, 0, 0xf4, 'CPU' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x0d, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x0b, 'Water Out' },
  },
  amd_500 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_cpu = { TEMPERATURE, 1, 0, 0x3b, 'CPU' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    in_cpu_core = { CORE_VOLTAGE, 2, 0, 0xa2, 'CPU Core' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrm_hs = { FAN, 2, 0, 0xb2, 'VRM Heatsink Fan' },
    fan_chipset = { FAN, 2, 0, 0xb4, 'Chipset Fan' },
    flow_water = { FLOW, 2, 0, 0xbc, 'Water Flow' },
    flow_water_block = { FLOW, 2, 0, 0xbe, 'Water Block Flow' },
    curr_cpu = { CORE_CURRENT, 1, 0, 0xf4, 'CPU' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x00, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x01, 'Water Out' },
    temp_water_block_in = { TEMPERATURE, 1, 1, 0x02, 'Water Block In' },
    temp_water_block_out = { TEMPERATURE, 1, 1, 0x03, 'Water Block Out' },
    temp_t_sensor_2 = { TEMPERATURE, 1, 1, 0x0a, 'T Sensor 2' },
    temp_sensor_extra_1 = { TEMPERATURE, 1, 1, 0x09, 'Extra #1' },
    temp_sensor_extra_2 = { TEMPERATURE, 1, 1, 0x0b, 'Extra #2' },
    temp_sensor_extra_3 = { TEMPERATURE, 1, 1, 0x0c, 'Extra #3' },
    in_1v_standby = { VOLTAGE, 2, 3, 0x08, '1.00V Standby', COUNTS_3128 },
    temp_ext_1 = { TEMPERATURE, 1, 0, 0x60, 'EXT Sensor 1' },
    temp_ext_2 = { TEMPERATURE, 1, 0, 0x61, 'EXT Sensor 2' },
    temp_ext_3 = { TEMPERATURE, 1, 0, 0x62, 'EXT Sensor 3' },
  },
  amd_600 = {
    temp_cpu = { TEMPERATURE, 1, 0, 0x30, 'CPU' },
    temp_cpu_package = { TEMPERATURE, 1, 0, 0x31, 'CPU Package' },
    temp_mb = { TEMPERATURE, 1, 0, 0x32, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x36, 'T Sensor' },
    temp_t_sensor_alt1 = { TEMPERATURE, 1, 0, 0x37, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x33, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    flow_water = { FLOW, 2, 0, 0xbc, 'Water Flow' },
    flow_water_block = { FLOW, 2, 0, 0xbe, 'Water Block Flow' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x00, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x01, 'Water Out' },
    time_cpu = { DURATION, 4, 0, 0xe5, 'CPU Uptime' },
    sum_cpu_voltage = { VOLTAGE_SUM, 4, 0, 0xe9, 'Accumulated CPU Voltage' },
    sum_cpu_current = { CURRENT_SUM, 4, 0, 0xed, 'Accumulated CPU Current' },
    sum_cpu_temp = { TEMPERATURE_SUM, 4, 0, 0xf1, 'Accumulated CPU Temperature' },
    temp_water_block_in = { TEMPERATURE, 1, 1, 0x02, 'Water Block In' },
    in_vcore_latch_min = { VOLTAGE, 2, 1, 0x67, 'VCore Latch Min', STEP_6250 },
    in_vcore_latch_max = { VOLTAGE, 2, 1, 0x65, 'VCore Latch Max', STEP_6250 },
    fan_vrm_hs_select = { FAN, 2, 0, FAN_WORD, 'VRM Heatsink Fan', 0, FAN_PLACE, 0x10 },
  },
  amd_800 = {
    temp_cpu = { TEMPERATURE, 1, 0, 0x30, 'CPU' },
    temp_cpu_package = { TEMPERATURE, 1, 0, 0x31, 'CPU Package' },
    temp_mb = { TEMPERATURE, 1, 0, 0x32, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x36, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x33, 'VRM' },
    temp_dimm = { TEMPERATURE, 1, 1, 0x07, 'DIMM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    time_cpu = { DURATION, 4, 0, 0xe5, 'CPU Uptime' },
    sum_cpu_voltage = { VOLTAGE_SUM, 4, 0, 0xe9, 'Accumulated CPU Voltage' },
    sum_cpu_current = { CURRENT_SUM, 4, 0, 0xed, 'Accumulated CPU Current' },
    sum_cpu_temp = { TEMPERATURE_SUM, 4, 0, 0xf1, 'Accumulated CPU Temperature' },
    temp_dimm2_1 = { TEMPERATURE, 1, 1, 0x0c, 'DIMM.2 Sensor 1' },
    temp_dimm2_2 = { TEMPERATURE, 1, 1, 0x0d, 'DIMM.2 Sensor 2' },
    fan_vrm_hs = { FAN, 2, 0, 0xb4, 'VRM Heatsink Fan' },
  },
  amd_trx_50 = {
    temp_cpu = { TEMPERATURE, 1, 0, 0x30, 'CPU' },
    temp_cpu_package = { TEMPERATURE, 1, 0, 0x31, 'CPU Package' },
    temp_t_sensor = { TEMPERATURE, 1, 1, 0x08, 'T Sensor' },
    temp_vrme = { TEMPERATURE, 1, 0, 0x33, 'VRM East' },
    temp_vrmw = { TEMPERATURE, 1, 0, 0x34, 'VRM West' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrme_hs = { FAN, 2, 0, 0xbc, 'VRM West Heatsink Fan' },
    fan_vrmw_hs = { FAN, 2, 0, 0xb4, 'VRM East Heatsink Fan' },
  },
  amd_wrx_90 = {
    temp_cpu_package = { TEMPERATURE, 1, 0, 0x31, 'CPU Package' },
    temp_t_sensor = { TEMPERATURE, 1, 1, 0x08, 'T Sensor' },
    temp_vrme = { TEMPERATURE, 1, 0, 0x33, 'VRM East' },
    temp_vrmw = { TEMPERATURE, 1, 0, 0x34, 'VRM West' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrme_hs = { FAN, 2, 0, 0xbc, 'VRM East Heatsink Fan' },
    fan_vrmw_hs = { FAN, 2, 0, 0xb4, 'VRM West Heatsink Fan' },
    fan_usb4 = { FAN, 2, 0, 0xb6, 'USB4 Fan' },
    fan_m2 = { FAN, 2, 0, 0xbe, 'M.2 Fan' },
    temp_usb = { TEMPERATURE, 1, 1, 0x0e, 'USB' },
  },
  intel_200 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_cpu = { TEMPERATURE, 1, 0, 0x3b, 'CPU' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    fan_cpu_opt = { FAN, 2, 0, 0xbc, 'CPU Optional Fan' },
    in_cpu_vccst = { VOLTAGE, 2, 0, 0x92, 'CPU VCCST', TEN_BIT },
    in_cpu_pll = { VOLTAGE, 2, 0, 0x94, 'CPU PLL', TEN_BIT },
    in_vccmp = { VOLTAGE, 2, 0, 0x98, 'VCCMP', TEN_BIT },
    temp_ext_1 = { TEMPERATURE, 1, 0, 0x60, 'EXT Sensor 1' },
    temp_ext_2 = { TEMPERATURE, 1, 0, 0x61, 'EXT Sensor 2' },
    temp_ext_3 = { TEMPERATURE, 1, 0, 0x62, 'EXT Sensor 3' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    fan_water_pump = { FAN, 2, 0, 0xbe, 'Water Pump' },
    fan_ext1 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 1', 0, FAN_PLACE, 0x0a },
    fan_ext2 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 2', 0, FAN_PLACE, 0x0b },
    fan_ext3 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 3', 0, FAN_PLACE, 0x0c },
  },
  intel_300 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_cpu = { TEMPERATURE, 1, 0, 0x3b, 'CPU' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrm_hs = { FAN, 2, 0, 0xb2, 'VRM Heatsink Fan' },
    fan_water_flow = { FAN, 2, 0, 0xbc, 'Water Flow' },
    flow_water = { FLOW, 2, 0, 0xbc, 'Water Flow' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x00, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x01, 'Water Out' },
    in_cpu_standby = { VOLTAGE, 2, 3, 0x0a, 'CPU Standby', COUNTS_3128 },
    in_cpu_vccst = { VOLTAGE, 2, 0, 0x92, 'CPU VCCST', TEN_BIT },
    in_cpu_pll = { VOLTAGE, 2, 0, 0x94, 'CPU PLL', TEN_BIT },
    in_vccmp = { VOLTAGE, 2, 0, 0x98, 'VCCMP', TEN_BIT },
    in_dram = { VOLTAGE, 2, 0, 0x96, 'DRAM', TEN_BIT_317 },
    in_pch = { VOLTAGE, 2, 0, 0x90, 'PCH', TEN_BIT_317 },
    in_cpu_dio = { VOLTAGE, 2, 0, 0x92, 'CPU Digital IO', TEN_BIT_317 },
    in_cpu_cache = { VOLTAGE, 2, 0, 0x9c, 'CPU Cache', TEN_BIT_317 },
    in_cpu_aio = { VOLTAGE, 2, 0, 0x98, 'CPU Analog IO', TEN_BIT_317 },
    temp_ext_1 = { TEMPERATURE, 1, 0, 0x60, 'EXT Sensor 1' },
    temp_ext_2 = { TEMPERATURE, 1, 0, 0x61, 'EXT Sensor 2' },
    temp_ext_3 = { TEMPERATURE, 1, 0, 0x62, 'EXT Sensor 3' },
    fan_water_pump = { FAN, 2, 0, 0xbe, 'Water Pump' },
    temp_plx = { TEMPERATURE, 1, 1, 0x13, 'PLX' },
    temp_opt_1 = { TEMPERATURE, 1, 1, 0x19, 'OPT 1' },
    temp_opt_2 = { TEMPERATURE, 1, 1, 0x17, 'OPT 2' },
    temp_opt_3 = { TEMPERATURE, 1, 1, 0x15, 'OPT 3' },
    fan_chassis_1b = { FAN, 2, 0, 0xba, 'Chassis Fan 1B' },
    fan_chassis_3b = { FAN, 2, 0, 0xbe, 'Chassis Fan 3B' },
    fan_ext1 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 1', 0, FAN_PLACE, 0x0a },
    fan_ext2 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 2', 0, FAN_PLACE, 0x0b },
    fan_ext3 = { FAN, 2, 0, FAN_WORD, 'Extension Fan 3', 0, FAN_PLACE, 0x0c },
    temp_water_in_second = { TEMPERATURE, 1, 1, 0x0d, 'Water In', 0, SECOND_PLACE },
    temp_water_out_second = { TEMPERATURE, 1, 1, 0x0b, 'Water Out', 0, SECOND_PLACE },
    flow_water_second = { FLOW, 2, 0, 0xb4, 'Water Flow', 0, SECOND_PLACE },
  },
  intel_400 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_cpu = { TEMPERATURE, 1, 0, 0x3b, 'CPU' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrm_hs = { FAN, 2, 0, 0xb2, 'VRM Heatsink Fan' },
    in_pll_termination = { VOLTAGE, 2, 3, 0x0a, 'PLL Termination', COUNTS_3128 },
    in_cpu_standby = { VOLTAGE, 2, 3, 0x0c, 'CPU Standby', COUNTS_3128 },
  },
  intel_500 = {
    temp_chipset = { TEMPERATURE, 1, 0, 0x3a, 'Chipset' },
    temp_mb = { TEMPERATURE, 1, 0, 0x3c, 'Motherboard' },
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    fan_vrm_hs = { FAN, 2, 0, 0xb6, 'VRM Heatsink Fan' },
    curr_cpu = { CORE_CURRENT, 1, 0, 0xf4, 'CPU' },
    in_pch_vccin = { VOLTAGE, 2, 3, 0x08, 'PCH VCCIN 1.8V', COUNTS_3128 },
  },
  intel_600 = {
    temp_t_sensor = { TEMPERATURE, 1, 0, 0x3d, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x3e, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    flow_water = { FLOW, 2, 0, 0xbc, 'Water Flow' },
    flow_water_block = { FLOW, 2, 0, 0xbe, 'Water Block Flow' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x00, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x01, 'Water Out' },
    temp_water_block_in = { TEMPERATURE, 1, 1, 0x02, 'Water Block In' },
    time_cpu = { DURATION, 4, 0, 0xe5, 'CPU Uptime' },
    sum_cpu_voltage = { VOLTAGE_SUM, 4, 0, 0xe9, 'Accumulated CPU Voltage' },
    sum_cpu_current = { CURRENT_SUM, 4, 0, 0xed, 'Accumulated CPU Current' },
    sum_cpu_temp = { TEMPERATURE_SUM, 4, 0, 0xf1, 'Accumulated CPU Temperature' },
    in_ivr_tx_vddq = { VOLTAGE, 2, 3, 0x10, 'IVR TX VDDQ', COUNTS_3128 },
    in_ivr_vccio = { VOLTAGE, 2, 3, 0x20, 'IVR VCCIO Analog', COUNTS_3128 },
  },
  intel_700 = {
    temp_t_sensor = { TEMPERATURE, 1, 1, 0x09, 'T Sensor' },
    temp_vrm = { TEMPERATURE, 1, 0, 0x33, 'VRM' },
    fan_cpu_opt = { FAN, 2, 0, 0xb0, 'CPU Optional Fan' },
    flow_water = { FLOW, 2, 0, 0xbc, 'Water Flow' },
    flow_water_block = { FLOW, 2, 0, 0xbe, 'Water Block Flow' },
    temp_water_in = { TEMPERATURE, 1, 1, 0x00, 'Water In' },
    temp_water_out = { TEMPERATURE, 1, 1, 0x01, 'Water Out' },
    temp_t_sensor_2 = { TEMPERATURE, 1, 1, 0x05, 'T Sensor 2' },
    time_cpu = { DURATION, 4, 0, 0xe5, 'CPU Uptime' },
    sum_cpu_voltage = { VOLTAGE_SUM, 4, 0, 0xe9, 'Accumulated CPU Voltage' },
    sum_cpu_current = { CURRENT_SUM, 4, 0, 0xed, 'Accumulated CPU Current' },
    sum_cpu_temp = { TEMPERATURE_SUM, 4, 0, 0xf1, 'Accumulated CPU Temperature' },
    in_ivr_tx_vddq = { VOLTAGE, 2, 3, 0x10, 'IVR TX VDDQ', COUNTS_3128 },
    in_ivr_vccio = { VOLTAGE, 2, 3, 0x20, 'IVR VCCIO Analog', COUNTS_3128 },
    temp_water_block_in = { TEMPERATURE, 1, 1, 0x02, 'Water Block In' },
    temp_dimm2_1 = { TEMPERATURE, 1, 1, 0x03, 'DIMM.2 Sensor 1' },
    temp_dimm2_2 = { TEMPERATURE, 1, 1, 0x05, 'DIMM.2 Sensor 2' },
    in_vcore_latch_min = { VOLTAGE, 2, 1, 0x67, 'VCore Latch Min', STEP_6250 },
    in_vcore_latch_max = { VOLTAGE, 2, 1, 0x65, 'VCore Latch Max', STEP_6250 },
  },
}

-- Each board: the SMBIOS baseboard products, the family, the sensors it has,
-- its set of RAILS and the bits it needs set, enable = { { bank, register,
-- mask }, ... }, if any; an entry with undo is cleared again by finish and
-- switches on the bank's registers first to last; second, the sensors of the
-- SECOND controller.
local BOARDS = {
  {
    products = {
      'ROG CROSSHAIR VIII DARK HERO',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_cpu_opt',
      'flow_water',
      'curr_cpu',
      'temp_water_in',
      'temp_water_out',
      'in_1v_standby',
    },
  },
  {
    products = {
      'ROG CROSSHAIR VIII FORMULA',
      'ROG CROSSHAIR VIII HERO',
      'ROG CROSSHAIR VIII HERO (WI-FI)',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_cpu_opt',
      'fan_chipset',
      'flow_water',
      'curr_cpu',
      'temp_water_in',
      'temp_water_out',
      'in_1v_standby',
    },
  },
  {
    products = {
      'ROG CROSSHAIR VIII IMPACT',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_chipset',
      'curr_cpu',
      'in_1v_standby',
      'temp_water_in',
      'temp_water_out',
      'fan_cpu_opt',
      'fan_vrm_hs',
      'flow_water',
    },
  },
  {
    products = {
      'ROG CROSSHAIR X670E EXTREME',
    },
    family = 'amd_600',
    rails = 'three',
    enable = { { 1, 0x64, 0x01, undo = true, first = 0x65, last = 0x68 } },
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'temp_water_in',
      'temp_water_out',
      'temp_water_block_in',
      'fan_cpu_opt',
      'in_vcore_latch_min',
      'in_vcore_latch_max',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
      'flow_water',
      'flow_water_block',
    },
  },
  {
    products = {
      'ROG CROSSHAIR X670E GENE',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'temp_water_in',
      'temp_water_out',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
      'flow_water',
    },
  },
  {
    products = {
      'ROG CROSSHAIR X670E HERO',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'temp_water_in',
      'temp_water_out',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
      'flow_water',
    },
  },
  {
    products = {
      'ROG CROSSHAIR X870E APEX',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_vrm',
      'temp_dimm',
      'fan_cpu_opt',
      'temp_dimm2_1',
      'temp_dimm2_2',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG CROSSHAIR X870E HERO',
      'ROG CROSSHAIR X870E DARK HERO',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'MAXIMUS VI HERO',
    },
    family = 'intel_300',
    enable = { { 0, 0x40, 0x78 } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'fan_water_flow',
      'temp_water_in',
      'temp_water_out',
      'in_dram',
      'in_pch',
      'in_cpu_dio',
      'in_cpu_cache',
      'in_cpu_aio',
      'temp_plx',
      'temp_opt_1',
      'temp_opt_2',
      'temp_opt_3',
      'fan_chassis_1b',
      'fan_chassis_3b',
    },
  },
  {
    products = {
      'ROG MAXIMUS X HERO',
    },
    family = 'intel_300',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 }, { 0, 0xd4, 0x80 }, { 0, 0x89, 0x07 } },
    second = { 'temp_water_in_second', 'temp_water_out_second', 'flow_water_second' },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'in_cpu_vccst',
      'in_cpu_pll',
      'in_vccmp',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'fan_water_pump',
      'fan_ext1',
      'fan_ext2',
      'fan_ext3',
    },
  },
  {
    products = {
      'ROG MAXIMUS XI HERO',
      'ROG MAXIMUS XI HERO (WI-FI)',
    },
    family = 'intel_300',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 }, { 0, 0xd4, 0x80 }, { 0, 0x89, 0x07 } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'flow_water',
      'temp_water_in',
      'temp_water_out',
      'in_cpu_standby',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'fan_ext1',
      'fan_ext2',
      'fan_ext3',
    },
  },
  {
    products = {
      'ROG MAXIMUS Z690 FORMULA',
    },
    family = 'intel_600',
    rails = 'three',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 } },
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'flow_water_block',
      'temp_water_in',
      'temp_water_out',
      'in_ivr_tx_vddq',
      'in_ivr_vccio',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
      'flow_water',
    },
  },
  {
    products = {
      'ROG MAXIMUS Z790 EXTREME',
    },
    family = 'intel_700',
    rails = 'three',
    enable = {
      { 0, 0x40, 0x7c },
      { 0, 0x68, 0x07 },
      { 1, 0x64, 0x01, undo = true, first = 0x65, last = 0x68 },
    },
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'flow_water',
      'temp_water_in',
      'temp_water_out',
      'in_ivr_tx_vddq',
      'in_ivr_vccio',
      'temp_water_block_in',
      'temp_dimm2_1',
      'temp_dimm2_2',
      'fan_cpu_opt',
      'in_vcore_latch_min',
      'in_vcore_latch_max',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
      'flow_water_block',
    },
  },
  {
    products = {
      'ROG MAXIMUS Z790 HERO',
    },
    family = 'intel_700',
    rails = 'three',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 } },
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'flow_water',
      'temp_water_in',
      'temp_water_out',
      'in_ivr_tx_vddq',
      'in_ivr_vccio',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'PRIME X470-PRO',
    },
    family = 'amd_400',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_cpu_opt',
      'curr_cpu',
    },
  },
  {
    products = {
      'PRIME X570-PRO',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_chipset',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'PRIME X670E-PRO WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor_alt1',
      'temp_vrm',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'PRIME Z270-A',
    },
    family = 'intel_200',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 }, { 0, 0xd4, 0x80 }, { 0, 0x89, 0x07 } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'fan_cpu_opt',
      'in_cpu_vccst',
      'in_cpu_pll',
      'in_vccmp',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'temp_vrm',
      'fan_water_pump',
      'fan_ext1',
      'fan_ext2',
      'fan_ext3',
    },
  },
  {
    products = {
      'MAXIMUS IX EXTREME',
    },
    family = 'intel_200',
    enable = { { 0, 0x40, 0x7c }, { 0, 0xd4, 0x80 }, { 0, 0x89, 0x07 } },
    sensors = {
      'temp_chipset',
      'temp_t_sensor',
      'temp_vrm',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'fan_cpu_opt',
      'fan_water_pump',
      'in_cpu_vccst',
      'in_cpu_pll',
      'in_vccmp',
      'fan_ext1',
      'fan_ext2',
      'fan_ext3',
    },
  },
  {
    products = {
      'PRIME Z590-A',
    },
    family = 'intel_500',
    sensors = {
      'temp_chipset',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'fan_vrm_hs',
      'curr_cpu',
      'in_pch_vccin',
    },
  },
  {
    products = {
      'ProArt B550-CREATOR',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'fan_cpu_opt',
      'temp_vrm',
    },
  },
  {
    products = {
      'ProArt X570-CREATOR WIFI',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_cpu_opt',
      'curr_cpu',
    },
  },
  {
    products = {
      'ProArt X670E-CREATOR WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ProArt X870E-CREATOR WIFI',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ProArt Z690-CREATOR WIFI',
    },
    family = 'intel_600',
    rails = 'three',
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'in_ivr_tx_vddq',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'Pro WS TRX50-SAGE WIFI',
      'Pro WS TRX50-SAGE WIFI A',
    },
    family = 'amd_trx_50',
    rails = 'five',
    enable = { { 0, 0x41, 0x7b } },
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_t_sensor',
      'temp_vrme',
      'temp_vrmw',
      'fan_cpu_opt',
      'fan_vrme_hs',
      'fan_vrmw_hs',
    },
  },
  {
    products = {
      'Pro WS WRX90E-SAGE SE',
    },
    family = 'amd_wrx_90',
    rails = 'five',
    enable = { { 0, 0x41, 0x7b } },
    sensors = {
      'temp_cpu_package',
      'temp_t_sensor',
      'temp_vrme',
      'temp_vrmw',
      'fan_cpu_opt',
      'fan_vrme_hs',
      'fan_vrmw_hs',
      'fan_usb4',
      'fan_m2',
      'temp_usb',
    },
  },
  {
    products = {
      'Pro WS X570-ACE',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_chipset',
      'curr_cpu',
      'in_1v_standby',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX B550-E GAMING',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX B550-I GAMING',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_vrm_hs',
      'curr_cpu',
    },
  },
  {
    products = {
      'ROG STRIX B650E-E GAMING WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX B650E-I GAMING WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_vrm_hs_select',
    },
  },
  {
    products = {
      'ROG STRIX B850-E GAMING WIFI',
    },
    family = 'amd_800',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX B850-I GAMING WIFI',
    },
    family = 'amd_800',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'temp_dimm',
      'fan_cpu_opt',
      'fan_vrm_hs',
    },
  },
  {
    products = {
      'ROG STRIX X470-F GAMING',
    },
    family = 'amd_400',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'in_cpu_core',
      'fan_cpu_opt',
      'curr_cpu',
    },
  },
  {
    products = {
      'ROG STRIX X470-I GAMING',
    },
    family = 'amd_400',
    enable = { { 0, 0x40, 0x7c } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'curr_cpu',
      'in_cpu_soc',
      'in_1v05_standby',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX X570-E GAMING',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'in_cpu_core',
      'fan_chipset',
      'curr_cpu',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX X570-E GAMING WIFI II',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'in_cpu_core',
      'curr_cpu',
      'fan_cpu_opt',
      'fan_chipset',
    },
  },
  {
    products = {
      'ROG STRIX X570-F GAMING',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'fan_chipset',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX X570-I GAMING',
    },
    family = 'amd_500',
    sensors = {
      'temp_chipset',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_vrm_hs',
      'fan_chipset',
      'curr_cpu',
      'fan_cpu_opt',
    },
  },
  {
    products = {
      'ROG STRIX X670E-A GAMING WIFI',
      'ROG STRIX X670E-E GAMING WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX X670E-F GAMING WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX X670E-I GAMING WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'fan_vrm_hs_select',
    },
  },
  {
    products = {
      'ROG STRIX X870-F GAMING WIFI',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX X870-I GAMING WIFI',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'fan_cpu_opt',
      'fan_vrm_hs',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX X870E-E GAMING WIFI',
      'ROG STRIX X870E-E GAMING WIFI7 R2',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX X870E-H GAMING WIFI7',
    },
    family = 'amd_800',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX Z390-E GAMING',
      'ROG STRIX Z390-F GAMING',
    },
    family = 'intel_300',
    enable = { { 0, 0x40, 0x7c }, { 0, 0xd4, 0x80 }, { 0, 0x89, 0x07 } },
    sensors = {
      'temp_chipset',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'in_cpu_standby',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'fan_ext1',
      'fan_ext2',
      'fan_ext3',
    },
  },
  {
    products = {
      'ROG STRIX Z490-A GAMING',
      'ROG STRIX Z490-F GAMING',
    },
    family = 'intel_400',
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'fan_vrm_hs',
      'in_pll_termination',
      'in_cpu_standby',
    },
  },
  {
    products = {
      'ROG STRIX Z690-A GAMING WIFI D4',
    },
    family = 'intel_600',
    rails = 'three',
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'in_ivr_tx_vddq',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX Z690-E GAMING WIFI',
    },
    family = 'intel_600',
    rails = 'three',
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'in_ivr_tx_vddq',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX Z790-E GAMING WIFI II',
    },
    family = 'intel_700',
    rails = 'three',
    enable = { { 0, 0x41, 0x1f } },
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'fan_cpu_opt',
      'in_ivr_tx_vddq',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX Z790-H GAMING WIFI',
    },
    family = 'intel_700',
    rails = 'three',
    enable = { { 0, 0x41, 0x1f } },
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'in_ivr_tx_vddq',
      'fan_cpu_opt',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'ROG STRIX Z790-I GAMING WIFI',
    },
    family = 'intel_700',
    rails = 'three',
    sensors = {
      'temp_t_sensor',
      'temp_vrm',
      'temp_t_sensor_2',
      'in_ivr_tx_vddq',
      'time_cpu',
      'sum_cpu_voltage',
      'sum_cpu_current',
      'sum_cpu_temp',
    },
  },
  {
    products = {
      'TUF GAMING X670E-PLUS',
      'TUF GAMING X670E-PLUS WIFI',
    },
    family = 'amd_600',
    rails = 'three',
    sensors = {
      'temp_cpu',
      'temp_cpu_package',
      'temp_mb',
      'temp_vrm',
      'fan_cpu_opt',
      'temp_water_in',
      'temp_water_out',
    },
  },
  {
    products = {
      'ROG ZENITH II EXTREME',
      'ROG ZENITH II EXTREME ALPHA',
    },
    family = 'amd_500',
    enable = { { 0, 0x40, 0x7c }, { 0, 0x68, 0x07 } },
    sensors = {
      'temp_chipset',
      'temp_cpu',
      'temp_mb',
      'temp_t_sensor',
      'temp_vrm',
      'in_cpu_core',
      'fan_cpu_opt',
      'fan_vrm_hs',
      'fan_chipset',
      'flow_water',
      'curr_cpu',
      'temp_water_in',
      'temp_water_out',
      'temp_water_block_in',
      'temp_water_block_out',
      'temp_t_sensor_2',
      'temp_sensor_extra_1',
      'temp_sensor_extra_2',
      'temp_sensor_extra_3',
      'in_1v_standby',
      'temp_ext_1',
      'temp_ext_2',
      'temp_ext_3',
      'flow_water_block',
    },
  },
}

-- MSI laptop firmware string -> whether MSI_GPU is the GPU's temperature, else
-- the system's.
local MSI_FIRMWARES = {
  ['14C1EMS1.012'] = true,
  ['14C1EMS1.101'] = true,
  ['14C1EMS1.102'] = true,
  ['17F2EMS1.103'] = true,
  ['17F2EMS1.104'] = true,
  ['17F2EMS1.106'] = true,
  ['17F2EMS1.107'] = true,
  ['16U8EMS2.100'] = true,
  ['1552EMS1.118'] = true,
  ['1592EMS1.111'] = true,
  ['16V4EMS1.114'] = true,
  ['158LEMS1.103'] = false,
  ['158LEMS1.105'] = false,
  ['158LEMS1.106'] = false,
  ['1542EMS1.102'] = true,
  ['1542EMS1.104'] = true,
  ['17FKEMS1.108'] = false,
  ['17FKEMS1.109'] = false,
  ['17FKEMS1.10A'] = false,
  ['14F1EMS1.115'] = false,
  ['14JKEMS1.104'] = false,
  ['1582EMS1.107'] = true,
  ['1583EMS1.109'] = true,
  ['1585EMS1.115'] = true,
  ['16S6EMS1.111'] = false,
  ['1552EMS1.115'] = false,
  ['16R6EMS1.104'] = false,
  ['1594EMS1.109'] = true,
  ['17L1EMS1.107'] = true,
  ['1571EMS1.106'] = true,
  ['1824EMS1.108'] = true,
  ['182LIMS1.108'] = true,
  ['182LIMS1.111'] = true,
  ['182KIMS1.113'] = true,
}

-- The family tags at bytes 5 to 8 of an MSI laptop firmware string.
local MSI_TAGS = { EMS1 = true, EMS2 = true, EWS1 = true, IMS1 = true, IMS2 = true }

-- The SMBIOS chassis types of a notebook and a tablet.
local MSI_CHASSIS = { [0x0a] = true, [0x1e] = true }

-- MSI laptop fans by layout: { register, label }, each a word.
local MSI_FANS_ONE = { { 0xc8, 'CPU Fan' } }
local MSI_FANS_TWO = { { 0xcc, 'CPU Fan' }, { 0xca, 'GPU Fan' } }
local MSI_FANS_THREE = { { 0xc8, 'CPU Fan' }, { 0xca, 'GPU Fan' }, { 0xcc, 'GPU Fan 2' } }
local MSI_FANS_FOUR =
  { { 0xc8, 'CPU Fan' }, { 0xca, 'GPU Fan' }, { 0xcc, 'GPU Fan 2' }, { 0xce, 'Fan 4' } }

-- System product substrings that choose a layout, in order; on none, the
-- firmware year decides.
local MSI_MODELS = {
  { 'A13VK', MSI_FANS_FOUR },
  { 'A13VM', MSI_FANS_FOUR },
  { 'GT76', MSI_FANS_FOUR },
  { 'GT77', MSI_FANS_FOUR },
  { 'GS65', MSI_FANS_THREE },
  { 'GS75', MSI_FANS_THREE },
  { 'GS76', MSI_FANS_THREE },
  { 'A10S', MSI_FANS_THREE },
  { 'A10U', MSI_FANS_THREE },
  { 'A11U', MSI_FANS_THREE },
  { 'B11U', MSI_FANS_THREE },
  { 'GE67', MSI_FANS_THREE },
  { 'GE76', MSI_FANS_THREE },
  { 'GE77', MSI_FANS_THREE },
  { 'B12U', MSI_FANS_THREE },
  { 'A12U', MSI_FANS_THREE },
  { 'A12MT', MSI_FANS_THREE },
  { 'A13U', MSI_FANS_THREE },
  { 'A13V', MSI_FANS_THREE },
  { 'WS65', MSI_FANS_THREE },
  { 'WS66', MSI_FANS_THREE },
  { 'WS75', MSI_FANS_THREE },
  { 'WS76', MSI_FANS_THREE },
  { 'A12M', MSI_FANS_THREE },
  { 'B12M', MSI_FANS_THREE },
}

local ANY_BOARD = { allow = {} }

-- Kept between calls: the board's row and each controller.
local kept = {}

-- The manufacturer and product strings of the first SMBIOS baseboard structure,
-- the product string of a system structure before it ('' when none) and the
-- type of the first chassis structure (nil when none), or nil.
local function baseboard_strings()
  local smbios = ksi.hw.firmware_table('RSMB', 0)
  if not smbios or #smbios < 8 then
    return nil
  end
  local last = math.min(#smbios, 8 + string.unpack('<I4', smbios, 5))
  local at = 9
  local system = ''
  local manufacturer, product, chassis
  local chassis_seen = false
  while at + 3 <= last do
    local kind, length = string.byte(smbios, at, at + 1)
    if length < 4 or at + length - 1 > last then
      break
    end
    local ends = string.find(smbios, '\0\0', at + length, true)
    if not ends or ends > last then
      break
    end
    if kind == 3 and not chassis_seen then
      chassis_seen = true
      if length >= 6 then
        chassis = string.byte(smbios, at + 5) & 0x7f
      elseif manufacturer then
        break
      end
    elseif not manufacturer and (kind == 2 or (kind == 1 and length >= 6)) then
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
      local m, p = string.byte(smbios, at + 4, at + 5)
      if kind == 1 then
        system = strings[p] or ''
      else
        manufacturer, product = strings[m] or '', strings[p] or ''
        if chassis_seen then
          break
        end
      end
    end
    if kind == 127 then
      break
    end
    at = ends + 2
  end
  if not manufacturer then
    return nil
  end
  return manufacturer, product, system, chassis
end

local msi_row

-- This board's row, ANY_BOARD when unlisted, or nil and a status when the MSI
-- firmware string is unreadable.
local function board()
  if kept.board then
    return kept.board
  end
  local row = ANY_BOARD
  local manufacturer, product, system, chassis = baseboard_strings()
  if manufacturer and string.sub(manufacturer, 1, #MSI_MANUFACTURER) == MSI_MANUFACTURER then
    local failed
    row, failed = msi_row(system, chassis)
    if not row then
      return nil, failed
    end
  elseif manufacturer == BOARD_MANUFACTURER then
    for _, b in ipairs(BOARDS) do
      for _, p in ipairs(b.products) do
        if product == p then
          local family = FAMILIES[b.family]
          row = { bank_register = BANK_REGISTER, sensors = {}, allow = {} }
          for _, name in ipairs(b.sensors) do
            local e = family[name]
            row.sensors[#row.sensors + 1] = e
            row.allow[#row.allow + 1] = { e[3], e[4], e[4] + e[2] - 1, e[7], e[8] }
          end
          if b.second then
            row.second = {}
            for _, name in ipairs(b.second) do
              local e = family[name]
              row.second[#row.second + 1] = e
              row.allow[#row.allow + 1] = { e[3], e[4], e[4] + e[2] - 1, e[7], e[8] }
            end
          end
          row.rails = RAILS[b.rails]
          row.enable = b.enable
          for _, e in ipairs(b.enable or {}) do
            if e.undo then
              row.latch = e
            end
          end
          for r = 0, #(row.rails or {}) - 1 do
            row.allow[#row.allow + 1] = { RAIL_BANK, RAIL_CURRENT, RAIL_POWER + 1, RAIL_PLACE, r }
            if r >= 1 then
              row.allow[#row.allow + 1] =
                { RAIL_BANK, RAIL_TEMPERATURE, RAIL_TEMPERATURE + 1, RAIL_PLACE, r }
            end
          end
        end
      end
    end
  end
  if not ksi.volatile then
    kept.board = row
  end
  return row
end

local function permitted(row, item)
  for _, a in ipairs(row.allow) do
    if
      item.bank == a[1]
      and item.reg >= a[2]
      and item.reg <= a[3]
      and item.place == (a[4] or 0)
      and item.selector == (a[5] or 0)
    then
      return true
    end
  end
  return false
end

-- Waits until the status masked is want: spins, then sleeps, within WAIT_MS.
local function wait(s, mask, want)
  local limit = ksi.time() + WAIT_MS * 10000
  local round = 0
  while true do
    local status = ksi.hw.port_read(s.command, 1)
    if status == FLOATING then
      ksi.trace('EC status reads 0xff')
      return nt.STATUS_DEVICE_NOT_READY
    end
    if (status & mask) == want then
      return nt.STATUS_SUCCESS
    end
    if ksi.time() >= limit then
      ksi.trace('EC status 0x%02x, waiting for 0x%02x under 0x%02x', status, want, mask)
      return nt.STATUS_IO_TIMEOUT
    end
    if round < WAIT_SPINS then
      ksi.stall(WAIT_US)
    else
      ksi.sleep(1)
    end
    round = round + 1
  end
end

local function ec_read(s, address)
  local st = wait(s, IBF, 0)
  if st ~= nt.STATUS_SUCCESS then
    return st, 0
  end
  ksi.hw.port_write(s.command, 1, RD_EC)
  st = wait(s, IBF, 0)
  if st ~= nt.STATUS_SUCCESS then
    return st, 0
  end
  s.reading = 1
  ksi.hw.port_write(s.data, 1, address)
  s.reading = 2
  st = wait(s, OBF, OBF)
  if st ~= nt.STATUS_SUCCESS then
    return st, 0
  end
  local value = ksi.hw.port_read(s.data, 1)
  s.reading = nil
  return nt.STATUS_SUCCESS, value
end

local function ec_write(s, address, value)
  for _, step in ipairs({ { s.command, WR_EC }, { s.data, address }, { s.data, value } }) do
    local st = wait(s, IBF, 0)
    if st ~= nt.STATUS_SUCCESS then
      return st
    end
    ksi.hw.port_write(step[1], 1, step[2])
  end
  return wait(s, IBF, 0)
end

-- Takes the byte of a read the call ended inside, so that it does not wait in
-- the output buffer: counted waits, a few when the address may not have gone.
local SETTLE = {
  __close = function(g)
    local s = g.s
    local rounds = 0
    if s.reading == 2 then
      rounds = PUT_BACK_ROUNDS
    elseif s.reading == 1 then
      rounds = SETTLE_ROUNDS
    end
    s.reading = nil
    for _ = 1, rounds do
      local status = ksi.hw.port_read(s.command, 1)
      if status == FLOATING then
        return
      end
      if (status & OBF) ~= 0 then
        ksi.hw.port_read(s.data, 1)
        return
      end
      ksi.stall(WAIT_US)
    end
  end,
}

-- Puts the bank back from a close handler: counted waits, since a time limit
-- may have ended the call.
local function put_back(s, address, value)
  for _, step in ipairs({ { s.command, WR_EC }, { s.data, address }, { s.data, value } }) do
    local empty = false
    for _ = 1, PUT_BACK_ROUNDS do
      local status = ksi.hw.port_read(s.command, 1)
      if status ~= FLOATING and (status & IBF) == 0 then
        empty = true
        break
      end
      ksi.stall(WAIT_US)
    end
    if not empty then
      ksi.trace('EC input buffer full in the put-back')
      return
    end
    ksi.hw.port_write(step[1], 1, step[2])
  end
end

-- Whether the controller asks for the Global Lock: its _GLK, 0 when it has
-- none.
local function global_lock_wanted(device)
  local output, failed = nt.acpi.eval(device, '_GLK', EVAL_MS)
  if not output then
    if failed == nt.STATUS_OBJECT_NAME_NOT_FOUND then
      return false
    end
    ksi.trace('_GLK failed: 0x%08x', failed)
    if failed == nt.STATUS_TIMEOUT then
      return nil, nt.STATUS_IO_TIMEOUT
    end
    return nil, failed
  end
  if string.unpack('<I4', output, 9) < 1 then
    return nil, nt.STATUS_ACPI_INVALID_DATA
  end
  local kind, length = string.unpack('<I2I2', output, 13)
  if kind ~= 0 or (length ~= 4 and length ~= 8) or #output < 16 + length then
    ksi.trace('_GLK is not an integer')
    return nil, nt.STATUS_ACPI_INVALID_DATA
  end
  return string.unpack('<I4', output, 17) ~= 0
end

-- The Global Lock's guard, false when the controller does not want it, or nil
-- and a status.
local function global_lock(s)
  if not s.glk then
    return false
  end
  return nt.acpi.global_lock(s.device, GLOBAL_LOCK_MS)
end

-- The controller at a PNP0C09 ordinal: device, ports and whether it wants the
-- Global Lock; kept between calls.
local function controller(ordinal)
  local key = 'ec' .. ordinal
  if kept[key] then
    return kept[key]
  end
  local device, missing = nt.acpi.find('PNP0C09', ordinal)
  if not device then
    ksi.trace('no PNP0C09 %d: 0x%x', ordinal, missing)
    return nil, missing
  end
  local resources, failed = nt.resources(device)
  if not resources then
    device:release()
    ksi.trace('resources not read: 0x%x', failed)
    return nil, failed
  end
  local ports = {}
  for _, r in ipairs(resources) do
    if r.kind == PORT then
      ports[#ports + 1] = r
    end
  end
  if #ports < 2 or ports[1].translated > 0xffff or ports[2].translated > 0xffff then
    device:release()
    ksi.trace('%d port descriptors', #ports)
    return nil, nt.STATUS_DEVICE_CONFIGURATION_ERROR
  end
  local glk, refused = global_lock_wanted(device)
  if glk == nil then
    device:release()
    return nil, refused
  end
  local s =
    { device = device, data = ports[1].translated, command = ports[2].translated, glk = glk }
  if not ksi.volatile then
    kept[key] = s
  end
  return s
end

-- Puts the rail index back from a close handler when the call left it moved.
local function rail_back(s, c)
  return setmetatable({}, {
    __close = function()
      if c.found_rail and c.rail ~= c.found_rail and c.bank == RAIL_BANK then
        put_back(s, RAIL_INDEX, c.found_rail)
      end
    end,
  })
end

-- Takes a byte of another transaction waiting in the output buffer when the
-- Global Lock is held or it waited STALE_MIN; else STATUS_DEVICE_BUSY.
local function taken(s, held)
  if (ksi.hw.port_read(s.command, 1) & OBF) == 0 then
    s.waiting = nil
  elseif held or (s.waiting and ksi.time() - s.waiting >= STALE_MIN) then
    ksi.hw.port_read(s.data, 1)
    s.waiting = nil
    ksi.trace('a byte of another transaction taken')
    if (ksi.hw.port_read(s.command, 1) & OBF) ~= 0 then
      ksi.trace('the EC holds a byte of another transaction')
      return nt.STATUS_DEVICE_BUSY
    end
  else
    if not s.waiting then
      s.waiting = ksi.time()
    end
    ksi.trace('the EC holds a byte of another transaction')
    return nt.STATUS_DEVICE_BUSY
  end
  return nt.STATUS_SUCCESS
end

-- Calls fn(held) under the Global Lock (when wanted) and the isa lock; returns
-- fn's results or the refusing status.
local function with_locks(s, fn)
  local held <close>, refusal = global_lock(s)
  if held == nil then
    ksi.trace('the Global Lock was not taken: 0x%08x', refusal)
    return refusal
  end
  local lock <close>, failed = ksi.lock('isa')
  if not lock then
    ksi.trace('the isa lock was not taken: 0x%08x', failed)
    return failed
  end
  local status = taken(s, held)
  if status ~= nt.STATUS_SUCCESS then
    return status
  end
  local settled <close> = setmetatable({ s = s }, SETTLE)
  return fn(held)
end

-- An MSI laptop's row by firmware string, or by its family tag on a notebook or
-- tablet chassis, ANY_BOARD when neither on two reads that agree, or nil and a
-- status; its fans by the system product's layout, or else by the firmware year.
msi_row = function(system, chassis)
  local s, missing = controller(0)
  if not s then
    ksi.trace('no controller: 0x%08x', missing)
    return nil, missing
  end
  local release <close> = setmetatable({}, {
    __close = function()
      if ksi.volatile then
        s.device:release()
      end
    end,
  })
  local fans
  for _, m in ipairs(MSI_MODELS) do
    if not fans and string.find(system, m[1], 1, true) then
      fans = m[2]
    end
  end
  local function firmware(bytes, at, length)
    for i = 0, length - 1 do
      local st, value = ec_read(s, at + i)
      if st ~= nt.STATUS_SUCCESS then
        return st
      end
      bytes[#bytes + 1] = string.char(value)
    end
    return nt.STATUS_SUCCESS
  end
  local bytes = {}
  local again = {}
  local year = {}
  local status = with_locks(s, function()
    local st = firmware(bytes, MSI_FIRMWARE, MSI_FIRMWARE_LENGTH)
    if st ~= nt.STATUS_SUCCESS then
      return st
    end
    local text = table.concat(bytes)
    if MSI_FIRMWARES[text] == nil then
      st = firmware(again, MSI_FIRMWARE, MSI_FIRMWARE_LENGTH)
      if
        st ~= nt.STATUS_SUCCESS
        or table.concat(again) ~= text
        or not MSI_TAGS[string.sub(text, 5, 8)]
        or not MSI_CHASSIS[chassis]
      then
        return st
      end
    end
    if not fans then
      return firmware(year, MSI_YEAR, MSI_YEAR_LENGTH)
    end
    return st
  end)
  if status ~= nt.STATUS_SUCCESS then
    return nil, status
  end
  local gpu = MSI_FIRMWARES[table.concat(bytes)]
  if gpu == nil then
    if table.concat(again) ~= table.concat(bytes) then
      ksi.trace('firmware string changed between two reads')
      return nil, nt.STATUS_RETRY
    end
    if not MSI_TAGS[string.sub(table.concat(bytes), 5, 8)] then
      ksi.trace('firmware string not listed and without a family tag')
      return ANY_BOARD
    end
    if not MSI_CHASSIS[chassis] then
      ksi.trace('firmware string tagged; chassis type not a notebook or tablet')
      return ANY_BOARD
    end
    gpu = false
  end
  local row = {
    sensors = { { TEMPERATURE, 1, 0, MSI_CPU, 'CPU', UNSIGNED } },
    allow = { { 0, MSI_CPU, MSI_CPU } },
  }
  local second = 'System'
  if gpu then
    second = 'GPU'
  end
  row.sensors[2] = { TEMPERATURE, 1, 0, MSI_GPU, second, UNSIGNED }
  row.allow[2] = { 0, MSI_GPU, MSI_GPU }
  if not fans then
    if year[3] < '2' or year[4] < '2' then
      fans = MSI_FANS_TWO
    elseif string.find(system, 'B2HMG', 1, true) then
      fans = MSI_FANS_ONE
    else
      fans = MSI_FANS_THREE
    end
  end
  for _, f in ipairs(fans) do
    row.sensors[#row.sensors + 1] = { FAN, 2, 0, f[1], f[2], RECIPROCAL }
    row.allow[#row.allow + 1] = { 0, f[1], f[1] + 1 }
  end
  return row
end

-- Input <I4 ordinal; output <I4I4I4 data port, command port, flags (1 Global
-- Lock taken, 2 board has banks).
function identify(input)
  if not ksi.hw.port_read then
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input ~= 4 then
    return nt.STATUS_INVALID_PARAMETER
  end
  local s, refused = controller(string.unpack('<I4', input))
  if not s then
    return refused
  end
  local row = board()
  local flags = (s.glk and 1 or 0) | (row and row.bank_register and 2 or 0)
  local output = string.pack('<I4I4I4', s.data, s.command, flags)
  if ksi.volatile then
    s.device:release()
  end
  return nt.STATUS_SUCCESS, output
end

-- Sets a row's enable bits, each call, and finds its rails, once: the rails
-- that answer, { [selector] = true }, empty when off, unreadable or none; nil
-- and a status when the EC is busy.
local function detect(row)
  local find = row.rails and not kept.rails
  if not row.enable and not find then
    return kept.rails
  end
  local s, status = nil, nt.STATUS_NOT_SUPPORTED
  if ksi.hw.port_read then
    s, status = controller(0)
  end
  local found = {}
  if s then
    local release <close> = setmetatable({}, {
      __close = function()
        if ksi.volatile then
          s.device:release()
        end
      end,
    })
    status = with_locks(s, function()
      local c = {}
      local bank <close> = setmetatable({}, {
        __close = function()
          if c.changed then
            put_back(s, row.bank_register, RESTING_BANK)
          end
        end,
      })
      local index <close> = rail_back(s, c)
      local st, value = ec_read(s, row.bank_register)
      if st ~= nt.STATUS_SUCCESS then
        return st
      end
      c.changed = value ~= RESTING_BANK
      c.bank = value
      local function to_bank(bank)
        if c.bank == bank then
          return nt.STATUS_SUCCESS
        end
        c.changed = true
        c.bank = bank
        return ec_write(s, row.bank_register, bank)
      end
      for _, e in ipairs(row.enable or {}) do
        st = to_bank(e[1])
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        st, value = ec_read(s, e[2])
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        if (value & e[3]) ~= e[3] then
          st = ec_write(s, e[2], value | e[3])
          if st ~= nt.STATUS_SUCCESS then
            return st
          end
        end
      end
      if not find then
        return nt.STATUS_SUCCESS
      end
      st = to_bank(RAIL_BANK)
      if st ~= nt.STATUS_SUCCESS then
        return st
      end
      st, value = ec_read(s, RAIL_ENABLE)
      if st ~= nt.STATUS_SUCCESS then
        return st
      end
      if (value & RAIL_ENABLE_BIT) == 0 then
        st = ec_write(s, RAIL_ENABLE, value | RAIL_ENABLE_BIT)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
      end
      st, value = ec_read(s, RAIL_ENABLE)
      if st ~= nt.STATUS_SUCCESS or (value & RAIL_ENABLE_MASK) ~= RAIL_ENABLE_BIT then
        return st
      end
      st, value = ec_read(s, RAIL_INDEX)
      if st ~= nt.STATUS_SUCCESS then
        return st
      end
      c.found_rail = value
      c.rail = value
      for r = 0, #row.rails - 1 do
        c.rail = r
        st = ec_write(s, RAIL_INDEX, r)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        local hi, lo
        st, hi = ec_read(s, RAIL_TEMPERATURE)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        st, lo = ec_read(s, RAIL_TEMPERATURE + 1)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        found[r] = lo ~= 0 or (hi ~= 0 and hi ~= 4)
      end
      if c.rail ~= c.found_rail then
        st = ec_write(s, RAIL_INDEX, c.found_rail)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        c.rail = c.found_rail
      end
      return nt.STATUS_SUCCESS
    end)
  end
  if status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_RETRY then
    return nil, status
  end
  if status ~= nt.STATUS_SUCCESS then
    ksi.trace('detection ended: 0x%08x', status)
    found = {}
  end
  if find and not ksi.volatile then
    kept.rails = found
  end
  return kept.rails or found
end

-- Output <I1I1I1I1I1I1I1s1 kind, size, bank, register, form, place, selector,
-- label per sensor; STATUS_NOT_FOUND on an unlisted board.
function sensors(input)
  if #input ~= 0 then
    return nt.STATUS_INVALID_PARAMETER
  end
  local row, failed = board()
  if not row then
    return failed
  end
  if not row.sensors then
    return nt.STATUS_NOT_FOUND
  end
  local list = row.sensors
  local present, busy = {}, nil
  if row.rails or row.enable then
    present, busy = detect(row)
    if not present then
      return busy
    end
  end
  local second = kept.second
  if row.second and second == nil then
    local s, status = nil, nt.STATUS_NOT_SUPPORTED
    if ksi.hw.port_read then
      s, status = controller(0)
    end
    if s then
      local release <close> = setmetatable({}, {
        __close = function()
          if ksi.volatile then
            s.device:release()
          end
        end,
      })
      status = with_locks(s, function(held)
        if ksi.hw.port_read(SECOND.command, 1) == FLOATING then
          return nt.STATUS_DEVICE_NOT_READY
        end
        local st = taken(SECOND, held)
        if st ~= nt.STATUS_SUCCESS then
          return st
        end
        local settled <close> = setmetatable({ s = SECOND }, SETTLE)
        return (ec_read(SECOND, row.bank_register))
      end)
    end
    if status == nt.STATUS_DEVICE_BUSY or status == nt.STATUS_RETRY then
      return status
    end
    if status ~= nt.STATUS_SUCCESS then
      ksi.trace('no second controller: 0x%08x', status)
    end
    second = status == nt.STATUS_SUCCESS
    if not ksi.volatile then
      kept.second = second
    end
  end
  if row.rails or (row.second and second) then
    list = {}
    for i, e in ipairs(row.sensors) do
      list[i] = e
    end
  end
  if row.rails then
    for r = 0, #row.rails - 1 do
      if present[r] then
        local label = row.rails[r + 1]
        if r >= 1 then
          list[#list + 1] = { TEMPERATURE, 2, RAIL_BANK, RAIL_TEMPERATURE, label, 0, RAIL_PLACE, r }
        end
        list[#list + 1] = { CURRENT, 2, RAIL_BANK, RAIL_CURRENT, label, 0, RAIL_PLACE, r }
        list[#list + 1] = { VOLTAGE, 2, RAIL_BANK, RAIL_VOLTAGE, label, 0, RAIL_PLACE, r }
        list[#list + 1] = { POWER, 2, RAIL_BANK, RAIL_POWER, label, 0, RAIL_PLACE, r }
      end
    end
  end
  if row.second and second then
    for _, e in ipairs(row.second) do
      list[#list + 1] = e
    end
  end
  local output = {}
  for i, e in ipairs(list) do
    local form, place, selector = e[6] or 0, e[7] or 0, e[8] or 0
    output[i] =
      string.pack('<I1I1I1I1I1I1I1s1', e[1], e[2], e[3], e[4], form, place, selector, e[5])
  end
  return nt.STATUS_SUCCESS, table.concat(output)
end

-- Input <I4 ordinal, then <I4I4 bank (bits 7:0, selector 15:8, place 23:16),
-- register per item; output <i4I4 status, value per item; leaves the bank on
-- its resting value.
function read(input)
  if not ksi.hw.port_read then
    return nt.STATUS_NOT_SUPPORTED
  end
  if #input < 12 or (#input - 4) % 8 ~= 0 then
    ksi.trace('input of %d bytes', #input)
    return nt.STATUS_INVALID_PARAMETER
  end
  local row, unread = board()
  if not row then
    return unread
  end
  local count = (#input - 4) // 8
  local items = {}
  local any = false
  for i = 1, count do
    local where, reg = string.unpack('<I4I4', input, 5 + (i - 1) * 8)
    local item = {
      bank = where & 0xff,
      selector = (where >> 8) & 0xff,
      place = (where >> 16) & 0xff,
      reg = reg,
    }
    item.allowed = where >> 24 == 0 and permitted(row, item)
    items[i] = item
    any = any or item.allowed
  end
  local output = {}
  if not any then
    for i = 1, count do
      output[i] = string.pack('<i4I4', nt.STATUS_ACCESS_DENIED, 0)
    end
    return nt.STATUS_SUCCESS, table.concat(output)
  end
  local s, refused = controller(string.unpack('<I4', input))
  if not s then
    return refused
  end
  local release <close> = setmetatable({}, {
    __close = function()
      if ksi.volatile then
        s.device:release()
      end
    end,
  })
  -- Walks one controller's items at positions; its bank goes back to resting,
  -- or to the bank found when resting is nil.
  local function walk(s, positions, resting)
    local c = {}
    local bank <close> = setmetatable({}, {
      __close = function()
        if c.changed then
          put_back(s, row.bank_register, resting)
        end
      end,
    })
    local index <close> = rail_back(s, c)
    local fan <close> = setmetatable({}, {
      __close = function()
        if c.found_fan and c.fan ~= c.found_fan and c.bank == 0 then
          put_back(s, FAN_SELECT, c.found_fan)
        end
      end,
    })
    -- Reads the selector again; its items read become STATUS_RETRY if it moved.
    local function fan_checked()
      if not c.fan_reading then
        return nt.STATUS_SUCCESS
      end
      local status, now = ec_read(s, FAN_SELECT)
      if status == nt.STATUS_SUCCESS and now ~= c.fan_reading then
        for _, j in ipairs(c.fan_items) do
          if string.unpack('<i4', output[j]) == nt.STATUS_SUCCESS then
            output[j] = string.pack('<i4I4', nt.STATUS_RETRY, 0)
          end
        end
      end
      return status
    end
    -- Selects a fan item's selector, the one found read first.
    local function fan_selected(selector, i)
      if not c.found_fan then
        local status, found = ec_read(s, FAN_SELECT)
        if status ~= nt.STATUS_SUCCESS then
          return status
        end
        c.found_fan = found
        c.fan = found
      end
      if c.fan_reading ~= selector then
        local status = fan_checked()
        if status ~= nt.STATUS_SUCCESS then
          return status
        end
        c.fan_reading = selector
        c.fan_items = {}
        if c.fan ~= selector then
          c.fan = selector
          status = ec_write(s, FAN_SELECT, selector)
          if status ~= nt.STATUS_SUCCESS then
            return status
          end
        end
      end
      c.fan_items[#c.fan_items + 1] = i
      return nt.STATUS_SUCCESS
    end
    -- After the last fan item: its selector checked and the one found put back.
    local function fan_done()
      local status = fan_checked()
      c.fan_reading = nil
      if status == nt.STATUS_SUCCESS and c.fan ~= c.found_fan then
        status = ec_write(s, FAN_SELECT, c.found_fan)
        if status == nt.STATUS_SUCCESS then
          c.fan = c.found_fan
        end
      end
      return status
    end
    -- The rail just read: its index read again, and its items that answered
    -- become STATUS_RETRY when it moved.
    local function rail_checked()
      if not c.reading then
        return nt.STATUS_SUCCESS
      end
      local status, now = ec_read(s, RAIL_INDEX)
      if status == nt.STATUS_SUCCESS and now ~= c.reading then
        for _, j in ipairs(c.reading_items) do
          if string.unpack('<i4', output[j]) == nt.STATUS_SUCCESS then
            output[j] = string.pack('<i4I4', nt.STATUS_RETRY, 0)
          end
        end
      end
      return status
    end
    -- Selects a rail item's rail, the rails enabled first; STATUS_RETRY for
    -- every rail item when they stay off.
    local function rail_selected(selector, i)
      if not c.found_rail and not c.rails_off then
        local status, enable = ec_read(s, RAIL_ENABLE)
        if status ~= nt.STATUS_SUCCESS then
          return status
        end
        if (enable & RAIL_ENABLE_MASK) ~= RAIL_ENABLE_BIT then
          if (enable & RAIL_ENABLE_BIT) == 0 then
            status = ec_write(s, RAIL_ENABLE, enable | RAIL_ENABLE_BIT)
            if status ~= nt.STATUS_SUCCESS then
              return status
            end
          end
          status, enable = ec_read(s, RAIL_ENABLE)
          if status ~= nt.STATUS_SUCCESS then
            return status
          end
          c.rails_off = (enable & RAIL_ENABLE_MASK) ~= RAIL_ENABLE_BIT
        end
        if not c.rails_off then
          local found
          status, found = ec_read(s, RAIL_INDEX)
          if status ~= nt.STATUS_SUCCESS then
            return status
          end
          c.found_rail = found
          c.rail = found
        end
      end
      if c.rails_off then
        return nt.STATUS_RETRY
      end
      if c.reading ~= selector then
        local status = rail_checked()
        if status ~= nt.STATUS_SUCCESS then
          return status
        end
        c.reading = selector
        c.reading_items = {}
        if c.rail ~= selector then
          c.rail = selector
          status = ec_write(s, RAIL_INDEX, selector)
          if status ~= nt.STATUS_SUCCESS then
            return status
          end
        end
      end
      c.reading_items[#c.reading_items + 1] = i
      return nt.STATUS_SUCCESS
    end
    -- Sets the latch bit before its readings; STATUS_RETRY for them when it
    -- was clear.
    local function latch_checked()
      if c.latch == nil then
        local e = row.latch
        local status, value = ec_read(s, e[2])
        if status ~= nt.STATUS_SUCCESS then
          return status
        end
        c.latch = (value & e[3]) == e[3]
        if not c.latch then
          status = ec_write(s, e[2], value | e[3])
          if status ~= nt.STATUS_SUCCESS then
            return status
          end
        end
      end
      if not c.latch then
        return nt.STATUS_RETRY
      end
      return nt.STATUS_SUCCESS
    end
    local order = {}
    for k, i in ipairs(positions) do
      order[k] = i
    end
    if row.bank_register then
      table.sort(order, function(a, b)
        if items[a].bank ~= items[b].bank then
          return items[a].bank < items[b].bank
        end
        if items[a].place ~= items[b].place then
          return items[a].place < items[b].place
        end
        if items[a].selector ~= items[b].selector then
          return items[a].selector < items[b].selector
        end
        return a < b
      end)
    end
    local stopped = false
    for _, i in ipairs(order) do
      local item = items[i]
      local status, value = nt.STATUS_ACCESS_DENIED, 0
      if c.fan_reading and item.place ~= FAN_PLACE and not stopped then
        stopped = fan_done() ~= nt.STATUS_SUCCESS
      end
      if item.allowed and stopped then
        status = nt.STATUS_CANCELLED
      elseif item.allowed then
        status = nt.STATUS_SUCCESS
        if row.bank_register then
          if not c.orig_bank then
            status, c.orig_bank = ec_read(s, row.bank_register)
            if status ~= nt.STATUS_SUCCESS then
              c.orig_bank = nil
            elseif not resting then
              resting = c.orig_bank
            elseif c.orig_bank ~= resting then
              -- A bank left off its resting value is read through and put
              -- back with the rest.
              c.changed = true
            end
            c.bank = c.orig_bank
          end
          if status == nt.STATUS_SUCCESS and item.bank ~= c.bank then
            c.changed = true
            c.bank = item.bank
            status = ec_write(s, row.bank_register, item.bank)
          end
        end
        if status == nt.STATUS_SUCCESS and item.place == RAIL_PLACE then
          status = rail_selected(item.selector, i)
        end
        if status == nt.STATUS_SUCCESS and item.place == FAN_PLACE then
          status = fan_selected(item.selector, i)
        end
        local latched = row.latch
          and item.place == 0
          and item.bank == row.latch[1]
          and item.reg >= row.latch.first
          and item.reg <= row.latch.last
        if status == nt.STATUS_SUCCESS and latched then
          status = latch_checked()
        end
        -- Rails or a latch found off answer STATUS_RETRY and stop nothing.
        local off = status == nt.STATUS_RETRY and (c.rails_off or (latched and c.latch == false))
        if status == nt.STATUS_SUCCESS then
          status, value = ec_read(s, item.reg)
        end
        stopped = status ~= nt.STATUS_SUCCESS and not off
      end
      output[i] = string.pack('<i4I4', status, value)
    end
    if c.fan_reading and not stopped then
      stopped = fan_done() ~= nt.STATUS_SUCCESS
    end
    if c.reading and not stopped then
      local status = rail_checked()
      if status == nt.STATUS_SUCCESS and c.rail ~= c.found_rail then
        status = ec_write(s, RAIL_INDEX, c.found_rail)
        if status == nt.STATUS_SUCCESS then
          c.rail = c.found_rail
        end
      end
      stopped = status ~= nt.STATUS_SUCCESS
    end
    if c.changed then
      -- Only an EC that answered every exchange can show a bank firmware
      -- moved, which is then left; one that did not gets its bank put back.
      local verified = false
      if not stopped then
        local status, bank = ec_read(s, row.bank_register)
        verified = status == nt.STATUS_SUCCESS and bank == c.bank
        c.changed = verified or status ~= nt.STATUS_SUCCESS
      end
      if not verified then
        for _, i in ipairs(positions) do
          if string.unpack('<i4', output[i]) == nt.STATUS_SUCCESS then
            output[i] = string.pack('<i4I4', nt.STATUS_RETRY, 0)
          end
        end
      end
    end
  end
  local first, second = {}, {}
  for i = 1, count do
    if items[i].place == SECOND_PLACE then
      second[#second + 1] = i
    else
      first[#first + 1] = i
    end
  end
  return with_locks(s, function(held)
    walk(s, first, RESTING_BANK)
    local reach = false
    for _, i in ipairs(second) do
      reach = reach or items[i].allowed
    end
    if reach then
      local refused = taken(SECOND, held)
      if refused ~= nt.STATUS_SUCCESS then
        for _, i in ipairs(second) do
          local status = nt.STATUS_ACCESS_DENIED
          if items[i].allowed then
            status = refused
          end
          output[i] = string.pack('<i4I4', status, 0)
        end
        return nt.STATUS_SUCCESS, table.concat(output)
      end
    end
    local settled <close> = setmetatable({ s = SECOND }, SETTLE)
    walk(SECOND, second, nil)
    return nt.STATUS_SUCCESS, table.concat(output)
  end)
end

-- Clears the row's latch bit again at the end of a session; input none.
function finish(input)
  if #input ~= 0 then
    return nt.STATUS_INVALID_PARAMETER
  end
  local row, failed = board()
  if not row then
    return failed
  end
  local e = row.latch
  if not e then
    return nt.STATUS_SUCCESS
  end
  if not ksi.hw.port_read then
    return nt.STATUS_NOT_SUPPORTED
  end
  local s, missing = controller(0)
  if not s then
    return missing
  end
  local release <close> = setmetatable({}, {
    __close = function()
      if ksi.volatile then
        s.device:release()
      end
    end,
  })
  return with_locks(s, function()
    local c = {}
    local bank <close> = setmetatable({}, {
      __close = function()
        if c.changed then
          put_back(s, row.bank_register, RESTING_BANK)
        end
      end,
    })
    local status, value = ec_read(s, row.bank_register)
    if status ~= nt.STATUS_SUCCESS then
      return status
    end
    c.changed = value ~= RESTING_BANK
    if value ~= e[1] then
      c.changed = true
      status = ec_write(s, row.bank_register, e[1])
      if status ~= nt.STATUS_SUCCESS then
        return status
      end
    end
    status, value = ec_read(s, e[2])
    if status ~= nt.STATUS_SUCCESS then
      return status
    end
    if (value & e[3]) ~= 0 then
      return ec_write(s, e[2], value & ~e[3])
    end
    return nt.STATUS_SUCCESS
  end)
end
