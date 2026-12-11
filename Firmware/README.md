# Build and use the LA-8 firmware

The source targets a bare RP2040 with a 12 MHz reference and a 2 MiB W25Q16JV. Install an Arm bare-metal GCC toolchain with Thumb ARMv6-M soft-float libraries, CMake, Ninja, Python 3 and a host C/C++ compiler. Run these commands from the repository root.

```sh
git clone --branch 2.1.0 --depth 1 https://github.com/raspberrypi/pico-sdk.git build/pico-sdk
git -C build/pico-sdk submodule update --init lib/tinyusb
export PICO_SDK_PATH="$PWD/build/pico-sdk"
Firmware/LA-8/build.sh "$PWD/build/firmware"
```

The build produces `build/firmware/la8.uf2` and `build/firmware/la8.elf`. The SDK commit is `95ea6acad131124694cda1c162c52cd30e0aece0`. TinyUSB is `5217cee5de4cd555018da90f9f1bcc87fb1c1d3a`. The archived image was built with GCC 15.3.0 and the vendor ARMv6-M multilib. A fresh build with the same environment reproduced the UF2 byte for byte. [Archived UF2](releases/LA-8_Rev1.0.uf2)

## Prototype flashing procedure

With a tested power supply and USB data cable, hold SW1 BOOTSEL, press and release SW2 RESET, then release BOOTSEL. Copy the UF2 onto the RP2040 ROM's RPI-RP2 volume. After reboot, select the CDC serial port in PulseView. Connect a common ground and use 0–3.3 V signals. For initial acquisition use D2–D9, 65,536 samples, immediate trigger and the 24 MHz setting. A single low, high, rising or falling condition can be selected with zero pretrigger history. Physical bring-up is pending.

## PulseView integration

Saved demos can be opened directly in PulseView. For live LA-8 acquisition build libsigrok at the following revision, with Autoconf, autoconf-archive, Automake, Libtool, pkg-config and development files for GLib, libserialport and libzip available. A PulseView build from source also needs the matching libsigrok C++ bindings, glibmm and Doxygen. The commands stage a local prefix. Check the configure summary for the Pico driver and C++ bindings.

```sh
root="$PWD"
git clone https://github.com/sigrokproject/libsigrok.git build/libsigrok
git -C build/libsigrok checkout --detach 0bc2487778e660f4d3116729b6f4aee2b1996bb0
git -C build/libsigrok apply "$root/Firmware/Host/libsigrok-la8.patch"
cd build/libsigrok
./autogen.sh
./configure --prefix="$root/build/host" --libdir="$root/build/host/lib" --enable-raspberrypi-pico --enable-cxx
make -j4 && make install
```

Select a compatible PulseView using this prefix. Verify its runtime version with `LD_LIBRARY_PATH="$root/build/host/lib" pulseview -V`. Scan using the **raspberrypi-pico** driver. The firmware advertises the board-specific LA8R1 capability. The patch selects finite SRAM capture for hardware triggers.

## Software checks

From the repository root, run `python3 Firmware/LA-8/tests/test_protocol.py` and `python3 Firmware/LA-8/tests/check_design.py --live`. The latter requires KiCad CLI. More fixtures cover the USB event loop, UF2 packaging and the libsigrok acquisition API. [Verification report](../reports/Verification.md)
