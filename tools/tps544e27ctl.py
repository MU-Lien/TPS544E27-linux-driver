#!/usr/bin/env python3
"""TPS544E27 configuration utility for an unbound device on a Linux I2C bus."""

import argparse
from decimal import Decimal, InvalidOperation
import subprocess


FREQUENCY_KHZ = (400, 400, 400, 400, 600, 600, 800, 1000,
                 1000, 1200, 1200, 1500, 1500, 1500, 1800, 2000)

OCP_STEPS = (
    (0, "10", 10), (11, "12.5", 12), (13, "15", 15),
    (16, "18.75", 18), (19, "20", 20), (21, "25", 25),
    (26, "30", 30), (31, "31.25", 31), (32, "37.5", 37),
    (38, "40", 40), (41, "43.75", 43), (44, "50", 50),
)


def run(tool, *args):
    result = subprocess.run(
        [tool, "-y", *(str(arg) for arg in args)],
        check=True, capture_output=True, text=True,
    )
    return result.stdout.split()


class Device:
    def __init__(self, bus, address):
        self.bus = bus
        self.address = hex(address)

    def identify(self):
        response = run("i2ctransfer", self.bus, f"w1@{self.address}",
                       "0xad", "r7")
        if bytes(int(value, 16) for value in response) != b"\x06TI\x54\x4e\x27\x00":
            raise ValueError("Unexpected IC_DEVICE_ID. Check bus, address and device.")

    def read(self, register, mode):
        return int(run("i2cget", self.bus, self.address, hex(register), mode)[0],
                   16)

    def write(self, register, value, mode, mask):
        run("i2cset", self.bus, self.address, hex(register), hex(value), mode)
        actual = self.read(register, mode)
        if (actual ^ value) & mask:
            raise ValueError(f"Register 0x{register:02x} read back 0x{actual:x}, "
                             f"expected 0x{value:x} (mask 0x{mask:x}). "
                             "Check the device write protection.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bus", type=int)
    parser.add_argument("address", type=lambda value: int(value, 0))
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("show")
    commands.add_parser("frequency").add_argument(
        "khz", type=int, choices=sorted(set(FREQUENCY_KHZ)))
    commands.add_parser("ocp").add_argument(
        "amps", type=Decimal, choices=[Decimal(amps) for _, amps, _ in OCP_STEPS])
    commands.add_parser("output-off")
    args = parser.parse_args()
    if args.bus < 0 or not 0x08 <= args.address <= 0x77:
        parser.error("Specify a valid Linux I2C bus and 7-bit device address.")

    device = Device(args.bus, args.address)
    try:
        device.identify()
        if args.action == "frequency":
            index = min((i for i, khz in enumerate(FREQUENCY_KHZ)
                         if khz == args.khz),
                        key=lambda i: abs(128 * i - args.khz))
            device.write(0x33, (7 << 11) | index, "w", 0xffff)
            print(f"Switching frequency setting: {args.khz} kHz")
        elif args.action == "ocp":
            code = next(code for _, amps, code in OCP_STEPS
                        if Decimal(amps) == args.amps)
            device.write(0x46, code, "w", 0xffff)
            print(f"Valley overcurrent setting: {args.amps} A")
        elif args.action == "output-off":
            if device.read(0x02, "b") & 0x18 != 0x18:
                raise ValueError("ON_OFF_CONFIG does not enable OPERATION control.")
            operation = device.read(0x01, "b")
            device.write(0x01, operation & 0x7c, "b", 0xfc)
            print("OPERATION OFF read back. Verify the rail voltage on the EVM.")
        else:
            frequency = device.read(0x33, "w")
            ocp = device.read(0x46, "w")
            if frequency & 0xfff0 != 7 << 11 or ocp & ~0x3f:
                raise ValueError("Switching frequency or OCP encoding is unexpected.")
            amps = next(amps for lower, amps, _ in reversed(OCP_STEPS)
                        if ocp >= lower)
            print(f"Switching frequency setting: {FREQUENCY_KHZ[frequency & 0xf]} kHz")
            print(f"Valley overcurrent setting: {amps} A")
            print(f"OPERATION: 0x{device.read(0x01, 'b'):02x}")
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"{error.cmd[0]} failed: {error.stderr.strip()}\n")
    except (OSError, ValueError, InvalidOperation) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
