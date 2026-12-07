# TPS544E27 PMBus command map

Command-level transaction reference for local engineering use. Sources are
SLVSHN3 Table 7-1 and SPMU422 Table 2-3. A dash means that the source
does not list the command. N/A means that the listed direction is unavailable.
Resolve differing transactions against the EVM revision before using them.

| Hex | PMBus command | Datasheet write | Datasheet read | TRM write | TRM read |
| --- | --- | --- | --- | --- | --- |
| `0x01` | `OPERATION` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x02` | `ON_OFF_CONFIG` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x03` | `CLEAR_FAULTS` | Send Byte | N/A | Send Byte | N/A |
| `0x0E` | `PASSKEY` | Block Write | Block Read | Block Write | Block Read |
| `0x10` | `WRITE_PROTECT` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x15` | `STORE_USER_ALL` | Send Byte | N/A | Send Byte | N/A |
| `0x16` | `RESTORE_USER_ALL` | Send Byte | N/A | Send Byte | N/A |
| `0x19` | `CAPABILITY` | N/A | Read Byte | N/A | Read Byte |
| `0x1B` | `SMBALERT_MASK` | Write Word | Block Write-Block Read Process Call | Write Word | Block Write-Block Read Process Call |
| `0x20` | `VOUT_MODE` | N/A | Read Byte | N/A | Read Byte |
| `0x21` | `VOUT_COMMAND` | Write Word | Read Word | Write Word | Read Word |
| `0x22` | `VOUT_TRIM` | Write Word | Read Word | Write Word | Read Word |
| `0x24` | `VOUT_MAX` | N/A | Read Word | N/A | Read Word |
| `0x25` | `VOUT_MARGIN_HIGH` | Write Word | Read Word | Write Word | Read Word |
| `0x26` | `VOUT_MARGIN_LOW` | Write Word | Read Word | Write Word | Read Word |
| `0x27` | `VOUT_TRANSITION_RATE` | Write Word | Read Word | Write Word | Read Word |
| `0x28` | `VOUT_DROOP` | N/A | Read Word | N/A | Read Word |
| `0x29` | `VOUT_SCALE_LOOP` | Write Word | Read Word | Write Word | Read Word |
| `0x33` | `FREQUENCY_SWITCH` | Write Word | Read Word | Write Word | Read Word |
| `0x35` | `VIN_ON` | Write Word | Read Word | Write Word | Read Word |
| `0x36` | `VIN_OFF` | Write Word | Read Word | Write Word | Read Word |
| `0x40` | `VOUT_OV_FAULT_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x41` | `VOUT_OV_FAULT_RESPONSE` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x42` | `VOUT_OV_WARN_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x43` | `VOUT_UV_WARN_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x44` | `VOUT_UV_FAULT_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x45` | `VOUT_UV_FAULT_RESPONSE` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x46` | `IOUT_OC_FAULT_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x47` | `IOUT_OC_FAULT_RESPONSE` | N/A | Read Byte | N/A | Read Byte |
| `0x4A` | `IOUT_OC_WARN_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x4F` | `OT_FAULT_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x50` | `OT_FAULT_RESPONSE` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x51` | `OT_WARN_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x55` | `VIN_OV_FAULT_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x60` | `TON_DELAY` | Write Word | Read Word | Write Word | Read Word |
| `0x61` | `TON_RISE` | Write Word | Read Word | Write Word | Read Word |
| `0x64` | `TOFF_DELAY` | Write Word | Read Word | Write Word | Read Word |
| `0x65` | `TOFF_FALL` | Write Word | Read Word | Write Word | Read Word |
| `0x6B` | `PIN_OP_WARN_LIMIT` | Write Word | Read Word | Write Word | Read Word |
| `0x70` | `SECURITY_BYTE` | Write Word | Process Call | Write Word | Process Call |
| `0x71` | `SECURITY_BLOCK` | Block Write | Block Write-Block Read Process Call | Block Write | Block Write-Block Read Process Call |
| `0x72` | `SECURITY_AUTO_INCREMENT` | Block Write | Block Read | Block Write | Block Read |
| `0x78` | `STATUS_BYTE` | N/A | Read Byte | N/A | Read Byte |
| `0x79` | `STATUS_WORD` | N/A | Read Word | N/A | Read Word |
| `0x7A` | `STATUS_VOUT` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x7B` | `STATUS_IOUT` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x7C` | `STATUS_INPUT` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x7D` | `STATUS_TEMPERATURE` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x7E` | `STATUS_CML` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x7F` | `STATUS_OTHER` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x80` | `STATUS_MFR_SPECIFIC` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0x88` | `READ_VIN` | N/A | Read Word | N/A | Read Word |
| `0x89` | `READ_IIN` | N/A | Read Word | N/A | Read Word |
| `0x8B` | `READ_VOUT` | N/A | Read Word | N/A | Read Word |
| `0x8C` | `READ_IOUT` | N/A | Read Word | N/A | Read Word |
| `0x8D` | `READ_TEMPERATURE_1` | N/A | Read Word | N/A | Read Word |
| `0x97` | `READ_PIN` | N/A | Read Word | N/A | Read Word |
| `0x98` | `PMBUS_REVISION` | N/A | Read Byte | N/A | Read Byte |
| `0x99` | `MFR_ID` | N/A | Block Read | N/A | Block Read |
| `0x9A` | `MFR_MODEL` | Block Write | Block Read | Block Write | Block Read |
| `0x9B` | `MFR_REVISION` | Block Write | Block Read | Block Write | Block Read |
| `0xAD` | `IC_DEVICE_ID` | N/A | Block Read | N/A | Block Read |
| `0xAE` | `IC_DEVICE_REV` | N/A | Block Read | N/A | Block Read |
| `0xC4` | `ADV_TEL_BYTE` | Write Word | Process Call | Write Word | Process Call |
| `0xC7` | `EXTENDED_WRITE_PROTECT` | Write Word | Read Word | Write Word | Read Word |
| `0xC8` | `DIE_ID` | — | — | Block Write | Block Read |
| `0xCD` | `NVM_PATCH_SPACE` | Block Write | Block Read | Block Write | Block Read |
| `0xCE` | `STATUS_PULSE_CATCHER` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0xCF` | `CLOUD_OPTIONS` | Write Byte | Read Byte | Write Word | Read Word |
| `0xD0` | `SYS_CFG_USER1` | Write Word | Read Word | Write Word | Read Word |
| `0xD1` | `SVID_ADDR_CFG_USER` | Write Word | Read Word | Block Write | Block Read |
| `0xD2` | `PMBUS_ADDR` | Write Word | Read Word | Write Word | Read Word |
| `0xD4` | `IMON_CAL` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0xD5` | `COMP` | Block Write | Block Read | Block Write | Block Read |
| `0xD6` | `VBOOT_DCLL` | Block Write | Block Read | Block Write | Block Read |
| `0xD7` | `VBOOT_OFFSET_1` | Write Word | Read Word | Write Word | Read Word |
| `0xD8` | `IIN_CAL` | Write Byte | Read Byte | Write Byte | Read Byte |
| `0xDA` | `SVID_IMAX` | Write Word | Read Word | Write Word | Read Word |
| `0xDB` | `SVID_EXT_CAPABILITY_VIDOMAX` | Write Word | Read Word | Write Word | Read Word |
| `0xDD` | `VENDOR_ID` | N/A | Read Byte | N/A | Read Byte |
| `0xDE` | `VID_SETTING` | N/A | Read Byte | N/A | Read Byte |
| `0xDF` | `SVID_STATUS_1_2` | N/A | Read Word | N/A | Read Word |
| `0xE0` | `CAPABILITY_SVID` | N/A | Read Byte | N/A | Read Byte |
| `0xE2` | `PRODUCT_REV_ID` | N/A | Read Word | — | — |
| `0xFC` | `FUSION_ID0` | N/A | Read Word | N/A | Read Word |
| `0xFD` | `FUSION_ID1` | N/A | Block Read | N/A | Block Read |
