# Rev 1.0 verification record

**Physical hardware testing is pending.** All timing values in the example recordings come from a software-defined timebase. The 24 MS/s acquisition rate remains a target.

## Checks on the portfolio copy

| Check | Result | Evidence |
|---|---|---|
| KiCad 10.0.8 electrical rules | Four sheets, zero reported errors or warnings | [ERC](ERC.json) |
| Board rules and schematic parity | Zero reported violations, zero unconnected items and zero differences | [DRC including parity](DRC.json) |
| Firmware pin contract | All 250 net endpoints match the reviewed export. J2 odd pins map to GPIO2–GPIO9 via R1–R8 and U4. Even pins are ground. GPIO23 drives both active-low enables and GPIO25 drives ACT. | [Pin checker](../Firmware/LA-8/tests/check_design.py) · [Reference nets](verified-nets.xml) |
| Assembly inventory | 68 footprints include 59 fitted components, five test lands and four mounting holes. The 23 BOM lines represent 22 distinct manufacturer part numbers. | [Footprint audit](FOOTPRINT_AUDIT.csv) · [BOM](../fabrication/LA-8_BOM.csv) |
| Native protocol and USB tests | Parser, single-channel trigger commands, bounded transfers, cancellation, suspend, resume and reconfiguration passed with a simulated sampler and USB events. | [Parser test](../Firmware/LA-8/tests/test_protocol.py) · [USB test](../Firmware/LA-8/tests/test_usb.c) |
| Synthetic sessions | D2–D9 replayed all 65,536 expected bytes. UART decoded LA-8, SPI returned 00 EF 40 15, and I²C read A5 from address 50 hex. | [Decoder output](Synthetic-replay.txt) · [Sessions](../demos/README.md) |

KiCad reported all configured severities including exclusions. The raw reports list the rule categories that KiCad left inactive. The board project contains no individual DRC exclusions. The portfolio copy uses public document links in place of workstation datasheet references. The archived net comparison checks connectivity independently of those metadata changes.

## Recorded firmware and host integration results

The original release build used Pico SDK 2.1.0, TinyUSB 0.17.0 and GCC 15.3.0 targeting Thumb ARMv6-M. Two clean builds produced identical firmware images. The ELF comparison verified 34,212 flash bytes, the boot checksum and 134 UF2 blocks. The capture buffer occupied 65,536 bytes at `0x20001e50`. The [UF2](../Firmware/releases/LA-8_Rev1.0.uf2) is the reviewed 68,608-byte image. Check file integrity against [SHA256SUMS](../SHA256SUMS).

The patched libsigrok 0.6.0 driver and a simulated device exercised four full-depth cases, covering all channels, D9 alone, D2 plus D4, and a rising D9 trigger. Each archive replayed the expected samples. The driver rejected 25 MHz, 65,537 samples and nonzero pretrigger history. The loopback transport adapter belongs only in the simulator build. PulseView 0.4.2 opened the recordings with libsigrokdecode 0.5.3. The protocol examples are short generated transactions, separate from the full-depth driver fixture.

## Reproduce the local checks

Use KiCad 10.0.8 with standard libraries, a native C compiler, Python 3.10 or newer and sigrok-cli with protocol decoders. Run these commands from the repository root.

```sh
mkdir -p build
sha256sum -c SHA256SUMS
kicad-cli sch erc --severity-all --exit-code-violations -o build/erc.rpt Hardware/Logic_Analyzer.kicad_sch
kicad-cli pcb drc --severity-all --schematic-parity --exit-code-violations -o build/drc.rpt Hardware/Logic_Analyzer.kicad_pcb
python3 Firmware/LA-8/tests/check_design.py --live
python3 Firmware/LA-8/tests/test_protocol.py
cc -std=c11 -Wall -Wextra -Werror -IFirmware/LA-8/tests/mock \
  Firmware/LA-8/main.c Firmware/LA-8/protocol.c Firmware/LA-8/tests/fixture.c \
  Firmware/LA-8/tests/test_usb.c -o build/test-usb
build/test-usb
python3 demos/verify_captures.py
```

## Prototype acceptance work

1. Inspect the assembled board, check for shorts, then verify the rails, regulator temperature, crystal startup, flash boot and USB enumeration with current limiting.
2. Measure VBUS current before configuration, during acquisition and in suspend against the 100 mA, 150 mA and 2.5 mA budgets. Check buffer disable and recovery at each transition.
3. Drive all eight inputs from a known 3.3 V pattern source. Compare at least one complete 65,536-sample burst with an independent timing reference. Check channel order, missed edges, jitter, trigger polarity and latency over repeated bursts.
4. Verify USB transfers under load, front-end rise time and skew, ESD behavior, cable fit and mounting clearances. Confirm the real stack-up and differential impedance before relying on the routing model. Review the shared USB identity before product distribution.

[Engineering assumptions](Engineering.md) · [Firmware and host setup](../Firmware/README.md)
