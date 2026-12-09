# Flashing the display

No toolchain needed. You need **Chrome or Edge** on a computer (Firefox and Safari
can't talk to USB serial devices) and a USB-C data cable.

1. Download `metar-desk-display-full.bin` from the latest release
   (https://github.com/dannysolow/metar-desk-display/releases).
2. Hold the **BOOT** button and plug the cable into the board's USB-C port marked
   **USB** (not UART). Release BOOT once it's plugged in.
3. Open https://espressif.github.io/esptool-js/ and click **Connect**. Pick the port
   that appears (on Windows it shows as a COM port, e.g. "USB JTAG/serial debug unit").
4. Under **Program**, set Flash Address to `0x0`, choose the `-full.bin` file, click **Program**.
5. When it says done, unplug and replug the board (or press **RESET**).

The **UART** port didn't work for flashing on our board (repeated sync timeouts,
even with the BOOT sequence). Use it only for serial logs: connect it, open the
**Console** tab on the same page, and pick 115200 baud.

After OTA lands (milestone 4), you only do this once; later updates install themselves.

## Hardware test screen

The test screen shows a faint 40 px grid and a 1 px white border on the very edge of the panel.

1. Tap a few spots, including the corners: a yellow dot should appear under your finger
   and "Last touch" should show matching coordinates (0-799, 0-479).
2. Tap **Start 30 min stress test**. It runs one step at a time with a 1.5 s pause
   between steps, and the yellow **Now:** line names the step that is running:
   flash erase/write, NVS commit, Wi-Fi scan, hotspot on/off, PSRAM copy.
3. When the screen glitches, note which step the **Now:** line shows.
4. Narrow it down with the green switches: tap one to turn that step off (grey),
   and see if the glitch goes away. **Clock drop** (off by default) lowers the pixel
   clock during flash writes; try it on only if Flash or NVS is the culprit.
5. **Preview screens** cycles through every real screen with sample weather.

Report back: which step(s) glitch, whether touch lines up, and the final counters.
