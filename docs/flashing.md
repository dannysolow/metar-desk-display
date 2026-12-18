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

**Flashing by hand erases the settings.** The `-full.bin` image covers the whole start
of the flash, including the area where Wi-Fi, airport and time zone are stored, so after
a hand flash you run phone setup again. Automatic updates don't touch the settings: they
write only the spare app slot.

From v0.0.5 on, you only do this once: the display installs later releases itself (two minutes after it starts, and daily around 3 AM), showing an **Updating software** screen while it does.

## Setting up Wi-Fi and the airport

1. On the display, tap **Set up Wi-Fi** (no-Wi-Fi screen) or the gear (bottom right of
   the weather screen). It looks for networks for a few seconds, then shows a QR code.
2. Scan the QR code with the phone camera and join the **METAR-Setup-XXXX** network.
   The setup page should open by itself. If it doesn't, open **http://192.168.4.1**.
3. Pick the home network (2.4 GHz only), type its password, check the airport code and
   time zone and pilot name (for the "Captain" greeting and the welcome screen at power-up; blank turns both off), and tap **Save and restart display**.
4. The display joins the network and looks up the airport before saving anything. Its
   screen shows progress and the result. The phone may drop off the setup network while
   the display joins yours; that's expected, so read the result on the display.
5. If the airport has no weather station (like KVKX), the display uses the two nearest
   reporting stations and says which one on the phone and under the airport name.
6. On success it restarts and shows weather. On failure it says why (not found, wrong
   password, no internet, unknown airport) and you can fix the form and try again.

Setup closes itself after 15 minutes with no phone activity. **Cancel** leaves the old
settings untouched. The hardware test is now under **Hardware test** on the setup screen.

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
