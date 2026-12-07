# TPS544E27 Linux Driver

## 1. Overview

A standalone Linux hwmon driver for the Texas Instruments TPS544E27. It uses
the standard I²C, SMBus and hwmon interfaces in Linux kernel headers.
The build follows the out-of-tree Kbuild workflow used by TPS544x28.

## 2. Repository layout

| Path | Contents |
| --- | --- |
| `driver/` | Driver source and external-module Makefile |
| `docs/` | PMBus command map and hwmon attribute reference |
| `scripts/build.sh` | Shortcut for building or cleaning the module |
| `tools/tps544e27ctl.py` | Optional direct-I²C utility for an unbound EVM |

## 3. Build and static analysis

From this repository's root, on Ubuntu:

```sh
sudo apt install build-essential "linux-headers-$(uname -r)"
make -C driver W=1
ls -lh driver/tps544e27.ko
```

The Makefile searches `/lib/modules/$(uname -r)/build`, then
`/usr/src/linux-headers-$(uname -r)`. For a different target, select its
prepared headers or kernel build directory with `KDIR`. Use the target's
architecture and toolchain when cross-compiling.

```sh
./scripts/build.sh KDIR=/path/to/target-kernel-build W=1
make -C driver clean
```

The source uses public `<linux/...>` headers. A distribution's matching
header package already provides the Kbuild inputs and `Module.symvers`.
The module builds without a kernel patch, the PMBus core module, or its
internal header.

For a source-style check, use `checkpatch.pl` from the Linux source tree:

```sh
perl /path/to/linux/scripts/checkpatch.pl --no-tree --strict --file driver/tps544e27.c
```

## 4. Hardware binding (lab only)

Run the following on the machine whose kernel and architecture match
the built module. Substitute the EVM's verified I²C bus and 7-bit
device address for the example values:

```sh
BUS=1
ADDR=0x40
sudo insmod driver/tps544e27.ko
printf 'tps544e27 %s\n' "$ADDR" |
  sudo tee "/sys/bus/i2c/devices/i2c-$BUS/new_device"
ls "/sys/bus/i2c/devices/$BUS-00${ADDR#0x}/hwmon"
```

Set `H` to the hwmon directory listed by the last command.

```sh
H=/sys/bus/i2c/devices/1-0040/hwmon/hwmonX
cat "$H/name" "$H/in0_input" "$H/in1_input" "$H/curr1_input" \
    "$H/curr2_input" "$H/temp1_input" "$H/power1_input"
```

Probe verifies IC_DEVICE_ID when SMBus Block Read is supported. Otherwise
it relies on the explicit device binding and checks VOUT_MODE. The
address must therefore be verified before manual binding on adapters
without Block Read. See [the hwmon attribute reference](docs/tps544e27.rst)
for units and command mappings.

## 5. Permissions and safety

Writes require root with CAP_SYS_RAWIO and the module parameter
`allow_config_writes=1`. The driver keeps the chip's existing write
protection in effect. The following examples assume the selected
frequency and limits are suitable for the EVM.

The driver serializes configuration changes and checks the writable bits
against the register readback. Verify board limits and output state on
the EVM before enabling writes.

## 6. Telemetry and OCP

All paths are relative to the device's hwmon directory. Values use the engineering units shown below.

| Address | PMBus command | Read transaction | Raw sysfs path | Function |
| --- | --- | --- | --- | --- |
| `0x46` | `IOUT_OC_FAULT_LIMIT` | Word | `registers/iout_oc_fault_limit` | `curr1_crit` (R/W, mA). Sets the inductor valley overcurrent threshold. Read supported settings from `functions/iout_oc_fault_limit_available`. |
| `0x4A` | `IOUT_OC_WARN_LIMIT` | Word | `registers/iout_oc_warn_limit` | `curr1_max` (R/W, mA). Sets the average-current warning threshold from 0 to 60000 mA in 4000 mA steps. |
| `0x7B` | `STATUS_IOUT` | Byte | `registers/status_iout` | `curr1_crit_alarm` (bit 7) and `curr1_max_alarm` (bit 5) report latched output-current fault and warning status. |
| `0x88` | `READ_VIN` | Word | `registers/read_vin` | `in1_input` reports input voltage in mV. |
| `0x89` | `READ_IIN` | Word | `registers/read_iin` | `curr2_input` reports input current in mA. |
| `0x8B` | `READ_VOUT` | Word | `registers/read_vout` | `in0_input` reports output voltage in mV. The absolute telemetry LSB is 1/512 V. |
| `0x8C` | `READ_IOUT` | Word | `registers/read_iout` | `curr1_input` reports output current in mA. |
| `0x8D` | `READ_TEMPERATURE_1` | Word | `registers/read_temp1` | `temp1_input` reports die temperature in millidegrees Celsius. |
| `0x97` | `READ_PIN` | Word | `registers/read_pin` | `power1_input` reports input power in microwatts. |

## 7. Function interface

| Address | PMBus command | Read transaction | Raw sysfs path | Function |
| --- | --- | --- | --- | --- |
| `0x01` | `OPERATION` | Byte | `registers/operation` | `functions/output_enable` (R/W, 0 or 1). Controls the commanded output state through bit 7. |
| `0x02` | `ON_OFF_CONFIG` | Byte | `registers/on_off_config` | Reports the configured turn-on and turn-off behavior. The driver checks bits 4 and 3 before writing OPERATION. |
| `0x33` | `FREQUENCY_SWITCH` | Word | `registers/frequency_switch` | `functions/switching_frequency_hz` (R/W, Hz). Read discrete options from `functions/switching_frequency_hz_available`. |

### Switching frequency and output control examples

With `H` set as shown above:

```sh
echo 1 | sudo tee /sys/module/tps544e27/parameters/allow_config_writes
cat "$H/functions/switching_frequency_hz_available"
cat "$H/functions/iout_oc_fault_limit_available"

echo 600000 | sudo tee "$H/functions/switching_frequency_hz"
echo 31250 | sudo tee "$H/curr1_crit"
echo 32000 | sudo tee "$H/curr1_max"
cat "$H/functions/switching_frequency_hz" "$H/curr1_crit" "$H/curr1_max"

echo 0 | sudo tee "$H/functions/output_enable"
cat "$H/functions/output_enable"
```

### Voltage and margin limitations

This driver reports VOUT telemetry through `in0_input`. Voltage setpoint
and margin programming are outside the driver's sysfs interface.

## 8. Raw register diagnostics

The addresses below are PMBus command codes. The board supplies the I²C device address separately. Entries under `registers/` are read-only and return hexadecimal values.

| Address | PMBus command | Read transaction | Raw sysfs path | Function |
| --- | --- | --- | --- | --- |
| `0x01` | `OPERATION` | Byte | `registers/operation` | `functions/output_enable` (R/W, 0 or 1). Controls the commanded output state through bit 7. |
| `0x02` | `ON_OFF_CONFIG` | Byte | `registers/on_off_config` | Reports the configured turn-on and turn-off behavior. The driver checks bits 4 and 3 before writing OPERATION. |
| `0x10` | `WRITE_PROTECT` | Byte | `registers/write_protect` | Reports the device write-protection setting. |
| `0x20` | `VOUT_MODE` | Byte | `registers/vout_mode` | Reports the voltage data format. Probe checks for `0x97`. |
| `0x33` | `FREQUENCY_SWITCH` | Word | `registers/frequency_switch` | `functions/switching_frequency_hz` (R/W, Hz). Read discrete options from `functions/switching_frequency_hz_available`. |
| `0x41` | `VOUT_OV_FAULT_RESPONSE` | Byte | `registers/vout_ov_fault_response` | Reports the configured output overvoltage fault response. |
| `0x45` | `VOUT_UV_FAULT_RESPONSE` | Byte | `registers/vout_uv_fault_response` | Reports the configured output undervoltage fault response. |
| `0x46` | `IOUT_OC_FAULT_LIMIT` | Word | `registers/iout_oc_fault_limit` | `curr1_crit` (R/W, mA). Sets the inductor valley overcurrent threshold. Read supported settings from `functions/iout_oc_fault_limit_available`. |
| `0x4A` | `IOUT_OC_WARN_LIMIT` | Word | `registers/iout_oc_warn_limit` | `curr1_max` (R/W, mA). Sets the average-current warning threshold from 0 to 60000 mA in 4000 mA steps. |
| `0x78` | `STATUS_BYTE` | Byte | `registers/status_byte` | Reports summary status flags. |
| `0x79` | `STATUS_WORD` | Word | `registers/status_word` | Reports extended summary status flags. |
| `0x7A` | `STATUS_VOUT` | Byte | `registers/status_vout` | Reports output-voltage status flags. |
| `0x7B` | `STATUS_IOUT` | Byte | `registers/status_iout` | `curr1_crit_alarm` (bit 7) and `curr1_max_alarm` (bit 5) report latched output-current fault and warning status. |
| `0x7C` | `STATUS_INPUT` | Byte | `registers/status_input` | Reports input status flags. |
| `0x7D` | `STATUS_TEMPERATURE` | Byte | `registers/status_temperature` | Reports temperature status flags. |
| `0x7E` | `STATUS_CML` | Byte | `registers/status_cml` | Reports communication, memory and logic status flags. |
| `0x80` | `STATUS_MFR_SPECIFIC` | Byte | `registers/status_mfr_specific` | Reports manufacturer-specific status flags. |
| `0x88` | `READ_VIN` | Word | `registers/read_vin` | `in1_input` reports input voltage in mV. |
| `0x89` | `READ_IIN` | Word | `registers/read_iin` | `curr2_input` reports input current in mA. |
| `0x8B` | `READ_VOUT` | Word | `registers/read_vout` | `in0_input` reports output voltage in mV. The absolute telemetry LSB is 1/512 V. |
| `0x8C` | `READ_IOUT` | Word | `registers/read_iout` | `curr1_input` reports output current in mA. |
| `0x8D` | `READ_TEMPERATURE_1` | Word | `registers/read_temp1` | `temp1_input` reports die temperature in millidegrees Celsius. |
| `0x97` | `READ_PIN` | Word | `registers/read_pin` | `power1_input` reports input power in microwatts. |
| `0xAD` | `IC_DEVICE_ID` | Block | — | Used for identification during probe when the adapter supports SMBus Block Read. |

## 9. Fault and NVM operations

The sysfs interface exposes status registers for fault diagnostics.
`CLEAR_FAULTS` (0x03), `STORE_USER_ALL` (0x15), and
`RESTORE_USER_ALL` (0x16) have no sysfs write interface in this driver.
The [command map](docs/register-map.md) lists their transaction types.

## 10. Validation checklist and known gaps

- [x] Build the external module with `W=1` against Linux 6.12.107 x86-64 headers.
- [x] Run strict checkpatch on the driver source with zero errors, warnings or checks.
- [ ] For each target board, verify I²C binding and compare telemetry against bench measurements.
- [ ] Verify approved configuration writes and their effect on the rail under controlled lab conditions.

The build used distro headers with module BTF generation omitted. The
optional `tools/tps544e27ctl.py` utility uses direct I²C access and requires
the device to be unbound.

## 11. Reference documents

- [TPS544E27 PMBus command map](docs/register-map.md)
- [TPS544E27 hwmon attribute reference](docs/tps544e27.rst)
- [Linux hwmon sysfs interface](https://docs.kernel.org/hwmon/sysfs-interface.html)
