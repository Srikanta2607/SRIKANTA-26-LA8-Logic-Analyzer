# Synthetic PulseView sessions

All four recordings use eight software-generated channels and a 24 MHz timebase. No analyzer hardware was connected. The [eight-channel session](LA-8_Synthetic_24MHz.sr) contains 65,536 samples of a deterministic pattern. D2–D9 correspond to CH0–CH7 on the board.

![Synthetic eight-channel pattern in PulseView](LA-8_Synthetic_24MHz.png)

## Inspect a recording

Open a local `.sr` file in PulseView with **Ctrl+O**. Keep the matching `.pvs` file in the same directory to restore the view and decoder assignments. Each protocol view shows only its active lines. The saved recordings can be viewed without the LA-8 live driver.

- Press **F** to fit the complete recording. Roll the mouse wheel over a transition to zoom around it.
- Press **C** to show two time cursors. Drag them along the ruler to compare edges. On UART, one nominal bit is 8.681 µs. On SPI, successive rising clock edges are 1 µs apart. On I²C, successive data clocks are 10 µs apart during a byte.
- Click a decoder's colored name at the left to inspect its pins and options. If you opened a raw recording without its preset, press **D** to select a decoder, then assign the pins in the table below. [PulseView decoder manual](https://github.com/sigrokproject/pulseview/blob/pulseview-0.4.2/manual/decoders.txt)

## Expected decodes

| Synthetic recording | Assigned channels and settings | What to look for |
|---|---|---|
| UART · [session](LA-8_Synthetic_UART_24MHz.sr) · [screenshot](LA-8_Synthetic_UART_24MHz.png) | D2 = TX. 115,200 baud, 8 data bits, no parity, 1 stop bit, LSB first. Select ASCII. | The high idle line falls for each start bit. The four decoded characters spell **LA-8**. Hex bytes are **4C 41 2D 38**. |
| SPI · [session](LA-8_Synthetic_SPI_24MHz.sr) · [screenshot](LA-8_Synthetic_SPI_24MHz.png) | D2 = CLK, D3 = MOSI, D4 = MISO, D5 = CS#. Mode 0, 1 MHz, 8 bits, MSB first, active-low chip select. | While CS# is low, MOSI sends **9F 00 00 00** and MISO returns **00 EF 40 15**. This is a simulated identification exchange. The four bytes in each direction occupy the same 32 clocks. |
| I²C · [session](LA-8_Synthetic_I2C_24MHz.sr) · [screenshot](LA-8_Synthetic_I2C_24MHz.png) | D2 = SCL, D3 = SDA. 100 kHz data clock. Select shifted address display for the seven-bit address. | START → write address **0x50** → ACK → register **0x10** → ACK → repeated START → read address **0x50** → ACK → data **0xA5** → master NACK → STOP. The corresponding on-wire address bytes are **0xA0** and **0xA1**. |

The demos contain 9,583 UART samples, 936 SPI samples and 10,320 I²C samples. Their shorter durations keep a complete transaction visible at once.

## Reproduce the checks

Use Python 3.10 or newer and sigrok-cli with libsigrokdecode and the three decoders installed. From the repository root, run `python3 demos/verify_captures.py`. Set `SIGROK_CLI` if your executable has a different name. Compare the results with the [recorded replay](../reports/Synthetic-replay.txt).

To regenerate the three protocol sessions, run `python3 demos/generate_captures.py`. This rewrites the three protocol recordings in this folder. The eight-channel recording comes from the separate [simulated driver test](../Firmware/LA-8/tests/test_driver.py).
