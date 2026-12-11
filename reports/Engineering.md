# Rev 1.0 engineering review

## Input circuit and acquisition

Each odd-numbered contact on J2 is a signal. The following even contact is its ground. CH0–CH7 map directly to host D2–D9. The octal buffer keeps probe loading separate from the MCU pads. A 10 kΩ pull-up holds both enables inactive through reset. GPIO23 enables acquisition and GPIO25 indicates activity. With a 50 Ω source, the preliminary RC estimate gives approximately 46.1 MHz input bandwidth. Probe capacitance, harness inductance, threshold variation and inter-channel skew need bench characterization.

## Placement and routing decisions

| Design decision | CAD result and remaining check |
|---|---|
| Replace the first USB receptacle | Its guide holes violated the 0.25 mm hole-clearance rule. The GCT USB4085-GF-A footprint follows the manufacturer drawing with Ø0.40 mm contact drills, Ø0.65 mm lands and four plated shield slots. Verify cable fit and approximately 2.51 mm overhang. |
| Keep a continuous reference layer | L2 has one connected ground fill. L3 primarily distributes 3.3 V. The four-layer estimate assumes 35 µm copper, a 0.18 mm outer dielectric and relative permittivity 4.2. Obtain the actual fabricator stack before relying on the 90.12 Ω estimate. |
| Route the USB trunk as a pair | The top-layer trunk uses 0.25 mm traces and 0.17 mm edge spacing. Planar length mismatch is 0.038 mm. Connector internals and via barrel length are outside that calculation. |
| Place clock and power components near U1 | XIN and XOUT measure 4.670 mm and 4.516 mm. QSPI clock measures 10.703 mm on top. Twelve MCU pin-to-bypass feeds measure 1.319–3.130 mm. Check crystal startup, flash operation and rail ripple on a prototype. |
| Select an unambiguous TVS package | D1–D3 use TI TPD4E1U06DCKR with the DCK0006A land pattern. The original DQA drawing variants differed in exposed metal and paste. Verify residual transient voltage on hardware. |
| Allow for mounting hardware | Each Ø3.2 mm hole has a Ø7.5 mm copper keepout. A centered Ø7 mm washer at H2 has 0.399 mm clearance to the J2 courtyard and 0.15 mm nominal board-edge margin. Verify the chosen standoff and washer. |

The preliminary active-current allowance is 110 mA. At 5 V input the LDO would dissipate about 0.187 W at this load. Firmware requests 150 mA once configured. The always-powered green LED, USB clock and regulator contribute to suspend current. Measure preconfiguration and suspend draw against the 100 mA and 2.5 mA budgets.

[Routing measurements](ROUTING_METRICS.json) · [68-reference footprint audit](FOOTPRINT_AUDIT.csv) · [Schematic PDF](../Hardware/LA-8_Schematic.pdf)

## Copper layers

The inner ground image shows the reference under the USB pair. The power layer distributes 3.3 V around the through-hole connector and mounting keepouts. These are CAD plots of the routed board.

| L1 · Top signals | L2 · Ground |
|---|---|
| ![Top routing](../media/copper/L1_Top.png) | ![Inner ground fill](../media/copper/L2_Ground.png) |
| **L3 · Power** | **L4 · Bottom signals and ground** |
| ![Inner supply fill](../media/copper/L3_Power.png) | ![Bottom routing](../media/copper/L4_Bottom.png) |
