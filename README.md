# SRIKANTA_26 LA-8 · USB logic analyzer

An eight-channel instrument designed around the bare RP2040. The design uses programmable I/O (PIO) and DMA to sample eight inputs together, then transfers the recorded burst to PulseView over USB-C. The design fits on a 50 × 35 mm four-layer PCB.

**Rev 1.0 · CAD checks and host tests passed · Physical hardware testing pending.** The 24 MS/s rate is a design target. All board images are KiCad renders, and all waveform demonstrations are synthetic.

![Isometric KiCad render of the populated purple LA-8 board with its probe header and USB-C connector](media/pcb/Assembled_Isometric.png)

[Editable KiCad project](Hardware/Logic_Analyzer.kicad_pro) · [Four-sheet schematic](Hardware/LA-8_Schematic.pdf) · [Firmware image](Firmware/releases/LA-8_Rev1.0.uf2) · [Verification results](reports/Verification.md)

## From probe to PulseView

```mermaid
flowchart LR
    A["CH0–CH7<br/>3.3 V inputs"] --> B["ESD protection<br/>and LVC buffer"]
    B --> C["RP2040 PIO<br/>GPIO2–GPIO9"]
    C -->|DMA| D["64 KiB SRAM"]
    D -->|USB CDC| E["libsigrok<br/>and PulseView"]
```

| Stage | Rev 1.0 implementation |
|---|---|
| Probe interface | Eight 0–3.3 V channels on J2. Each signal has an adjacent ground, TVS protection, a 220 Ω series resistor and a 47 kΩ pulldown. |
| Acquisition | An SN74LVC244A feeds GPIO2–GPIO9. One PIO instruction samples the byte. DMA stores up to 65,536 samples in 64 KiB of SRAM. |
| Trigger | Immediate capture or one low, high, rising or falling condition on an enabled input. The buffer holds post-trigger samples. |
| Timing | A 12 MHz crystal supplies the clock reference. A 120 MHz system clock and PIO divider of five give a nominal 41.67 ns sample interval and 2.731 ms full-depth burst. |
| USB and power | USB 2.0 Full Speed CDC, TLV75533 regulation and 2 MiB W25Q16JV boot flash. The firmware disables the input buffer at startup and on USB suspend. |
| Board access | BOOTSEL and RESET buttons, SWD header, PWR and ACT LEDs, five test lands and four M3 mounting holes. Purple mask, white legend and ENIG finish are specified. |

**Why burst capture?** Eight bits at 24 million samples per second would require 192 Mbit/s of continuous throughput. This exceeds the 12 Mbit/s signaling rate of USB Full Speed. Storing a burst in SRAM lets acquisition finish before upload begins. The project’s libsigrok patch advertises 24 MHz and keeps triggered captures in this finite mode. [Acquisition code](Firmware/LA-8/capture.c) · [Host driver patch](Firmware/Host/libsigrok-la8.patch)

## Board gallery

| Front · populated | Back · populated |
|---|---|
| ![Front branding beside the channel header](media/pcb/Assembled_Front.png) | ![Backside square-wave logo, SRIKANTA_26 and LA-8 branding](media/pcb/Assembled_Back.png) |
| **Front · bare PCB** | **Back · bare PCB** |
| ![Front lands and silkscreen before assembly](media/pcb/Bare_Front.png) | ![Bare back with test lands and white waveform legend](media/pcb/Bare_Back.png) |

The USB pair uses the inner ground layer as its reference. Its modeled differential impedance is 90.12 Ω on the preliminary stack-up. The connector launch, physical stack-up and finished impedance still require validation. [Engineering review](reports/Engineering.md) · [Bare isometric render](media/pcb/Bare_Isometric.png)

## Synthetic protocol demonstrations

All three examples use a **synthetic 24 MHz timebase**. Open a recording in PulseView with its matching `.pvs` file alongside it to restore decoder settings and zoom. [Replay guide and eight-channel example](demos/README.md) · [Automated decoder results](reports/Synthetic-replay.txt)

### SPI · 1 MHz, mode 0

In this [simulated identification exchange](demos/LA-8_Synthetic_SPI_24MHz.sr), MOSI sends **9F 00 00 00** while MISO returns **00 EF 40 15** over the same 32 clocks.

![Synthetic SPI command and response on parallel PulseView decoder rows](demos/LA-8_Synthetic_SPI_24MHz.png)

<details>
<summary><strong>UART · 115,200 baud, 8N1</strong> — expand the decoded message</summary>

D2 transmits the ASCII characters **LA-8**. [Open the synthetic UART recording](demos/LA-8_Synthetic_UART_24MHz.sr)

![Synthetic UART decoding LA-8](demos/LA-8_Synthetic_UART_24MHz.png)

</details>

<details>
<summary><strong>I²C · 100 kHz</strong> — expand the register read</summary>

The controller selects register **0x10** at address **0x50**, issues a repeated START and reads **0xA5**. [Open the synthetic I²C recording](demos/LA-8_Synthetic_I2C_24MHz.sr)

![Synthetic I2C register read with acknowledgements](demos/LA-8_Synthetic_I2C_24MHz.png)

</details>

## Explore the design

- **Hardware** — Open the project in KiCad 10.0.8 with its standard symbol, footprint and 3D model libraries available. Project-specific libraries are included. [Schematic source](Hardware/Logic_Analyzer.kicad_sch) · [Routed board](Hardware/Logic_Analyzer.kicad_pcb)
- **Firmware** — Build the RP2040 image, inspect the USB protocol, or replay the native tests. [Build and bring-up guide](Firmware/README.md)
- **Fabrication archive** — The fitted BOM and reviewed Gerber/Excellon package document this revision. A prototype and fabrication review are pending. [BOM](fabrication/LA-8_BOM.csv) · [Gerbers and drills](fabrication/LA-8_Rev1.0_Gerber_Drill.zip)
- **Evidence** — The portfolio CAD copy passed ERC, DRC and schematic parity. The host tests verified full-length synthetic acquisitions and replay. [ERC](reports/ERC.json) · [DRC and parity](reports/DRC.json) · [Software evidence and pending measurements](reports/Verification.md)

Designed by [Srikanta2607](https://github.com/Srikanta2607). [Licensing](LICENSE.md) · [Third-party credits](THIRD_PARTY.md)
