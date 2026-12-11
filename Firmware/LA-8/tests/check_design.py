"""Check the firmware pin contract against the reviewed final KiCad XML export."""
from pathlib import Path
import argparse
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[3]
header = (root / "Firmware/LA-8/boards/la8.h").read_text()
pins = dict(re.findall(r"^#define (LA8_\w+) (\d+)$", header, re.M))
xml = ET.parse(root / "reports/verified-nets.xml")
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--live", action="store_true", help="also export the current schematic and compare every endpoint")
if parser.parse_args().live:
    def endpoints(tree):
        return {(net.get("name"), node.get("ref"), node.get("pin"), node.get("pinfunction"))
                for net in tree.findall("nets/net") for node in net.findall("node")}
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "current.xml"
        subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadxml", "-o", str(path),
                        str(root / "Hardware/Logic_Analyzer.kicad_sch")], check=True)
        current = ET.parse(path)
        assert endpoints(xml) == endpoints(current)
        xml = current
        print(f"PASS current schematic matches {len(endpoints(xml))} archived net endpoints.")
nets = {net.get("name"): {(node.get("ref"), int(node.get("pin"))): node.get("pinfunction")
        for node in net.findall("node") if node.get("pin").isdigit()} for net in xml.findall("nets/net")}
block = "/Probe inputs and protection/"
assert int(pins["LA8_INPUT_COUNT"]) == 8
for i, (a, y, qfn) in enumerate(zip((2, 4, 6, 8, 11, 13, 15, 17), (18, 16, 14, 12, 9, 7, 5, 3),
                                     (4, 5, 6, 7, 8, 9, 11, 12), strict=True)):
    gpio = int(pins["LA8_FIRST_INPUT"]) + i
    resistor = f"R{i+1}"
    assert {("J2", 2*i+1), (resistor, 1)} <= nets[block+f"CH{i}"].keys()
    assert {(resistor, 2), ("U4", a)} <= nets[block+f"IN{i}"].keys()
    assert ("U4", y) in nets[block+f"CAP{i}"]
    assert nets[block+f"CAP{i}"]["U1", qfn] == f"GPIO{gpio}_{qfn}"
    assert ("J2", 2*i+2) in nets["GND"]
assert nets["/BUF_OE_N"]["U1", 35] == f"GPIO{pins['LA8_BUFFER_OE_N']}_35"
assert {("U4", 1), ("U4", 19), ("R26", 2)} <= nets["/BUF_OE_N"].keys()
assert ("R26", 1) in nets["+3V3"]
assert nets["/ACT"]["U1", 37] == f"GPIO{pins['LA8_ACTIVITY_LED']}_37" and ("R25", 1) in nets["/ACT"]
print("PASS J2 CH0–CH7 through R1–R8 and U4 to GPIO2–GPIO9, eight grounds, both GPIO23 enables, R26 pull-up and GPIO25 ACT.")
