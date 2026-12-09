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

## M0 hardware test

The test screen shows a faint 40 px grid and a 1 px white border on the very edge of the panel.

1. Tap a few spots, including the corners: a yellow dot should appear under your finger
   and "Last touch" should show matching coordinates (0-799, 0-479).
2. Tap **Start 30 min stress test** and let it run. It hammers flash, NVS, Wi-Fi
   (scans + a test hotspot named `METAR-Display-Test`) and PSRAM.
3. Watch for drift: the grid or border jumping sideways or up/down, colour bands,
   or the picture wrapping around. A brief flicker that corrects itself is worth noting too.
4. Report back: the "Flash ... PSRAM ..." line at the top, whether touch matched,
   whether anything moved (and roughly when), and the final counters.

Optional second run: tap **Clock drop during writes** to OFF and run again. This tells us
whether that mitigation is doing anything.
