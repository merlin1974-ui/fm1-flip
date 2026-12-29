# Waveshare ESP32-S3-Touch-AMOLED-2.06

[Project overview](../README.md) · [Shared usage guide](USAGE.md)

This build targets the **Waveshare ESP32-S3-Touch-AMOLED-2.06** (410 × 502 touch AMOLED). It compiles and its layout and touch logic pass native tests. **It runs on a real board, but has not been reported working with an FM-1.** See [What is untested](#what-is-untested).

![Simulated screens with sample data](waveshare-206-screens.png)

*Simulated screens with sample data, not photos.*

## What you need

- The board **with a lithium battery on its MX1.25 connector**. The only USB-C port is used by the FM-1 during an install, and nothing powers the board through that port then.
- A plain, passive USB-C to USB-C **data** cable. Active and charge-only cables do not work, as on the StickS3.
- An FM-1 with a charged battery. The board does not supply power on its USB-C port and the FM-1 does not need it to.

## Install from the browser

Open the [web installer](https://merlin1974-ui.github.io/fm1-flip/flasher/) in Chrome or Edge on a computer and follow its three steps. It offers a full installation and an update that keeps saved Wi-Fi and favorites, checks that the board fits, and verifies what it wrote. The sections below do the same from the command line.

The page is in [`flasher/`](../flasher) and always installs the files in `firmware/waveshare-206` on the `main` branch. When you replace those files, update `SHA256SUMS` in the same commit, or the page refuses to install them. To host it on another fork, open **Settings → Pages**, choose **Deploy from a branch**, then `main` and `/ (root)`.

## Firmware files

Both files are in [`firmware/waveshare-206`](../firmware/waveshare-206), with checksums in `SHA256SUMS`. On GitHub, open a file and choose **Download raw file**.

| File | Address | Use |
| --- | --- | --- |
| `fm1-flip-waveshare-206.bin` | `0x0` | First installation. Clears saved Wi-Fi and favorites |
| `fm1-flip-waveshare-206-update.bin` | `0x10000` | Update that keeps saved Wi-Fi and favorites |

Run the commands below from the folder that holds the downloaded file.

These builds use core libraries configured for 8 MB of flash, although the board's layout uses 16 MB. No problem has been traced to this.

## Flashing

1. Turn the board off (hold **PWR** for about 6 seconds). Hold **BOOT**, connect USB to the computer, then release **BOOT**. This enters download mode.
2. Write the merged image at address `0x0`:

   ```
   pip install esptool
   esptool --chip esp32s3 write-flash 0x0 fm1-flip-waveshare-206.bin
   ```

   Add `--port COM5` (Windows) or `--port /dev/cu.usbmodem…` (macOS) if the port is not found. This replaces the factory firmware. [Waveshare's page](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06/Firmware-Flashing) describes how to put it back.
3. Hold **PWR** until the board is off, then press it once to start.
4. On first start choose **Initialize storage** and hold the button on the next screen. This formats the internal file area; it never happens automatically.

The app does not provide a serial port, because the port belongs to the FM-1 connection. To flash again, enter download mode as in step 1.

If the board keeps restarting after flashing, flash it again and make sure **BOOT** is held while you connect USB.

## Updating without losing settings

The merged image also clears the settings area (saved Wi-Fi, favorites). To replace only the app, enter download mode as above and write the app image at `0x10000`:

```
esptool --chip esp32s3 write-flash 0x10000 fm1-flip-waveshare-206-update.bin
```

Then hold **PWR** until the board is off and press it once to start.

## Controls

| Touch | Action |
| --- | --- |
| Tap a row or button | Open it |
| Drag up or down | Move through a list or long text |
| **<** | Back one level |
| **Home** | Home menu |
| Hold **Hold for 2 seconds** | Confirm an install, restore, format or deletion. Sliding off the button starts it again |
| Tap the text field | Show or hide a password |

| Button | Tap | Hold |
| --- | --- | --- |
| **PWR** | Choose | Back (0.5 s). About 6 s turns the board off |
| **BOOT** | Next | Previous; on a confirmation, 2 s confirms |
| **PWR + BOOT** | Home | |

The buttons work as A and B do on the [StickS3](STICKS3.md). The screen dims after a minute without use, except during an operation. **Never hold PWR while firmware is being written:** the power chip cuts power by itself and the app does not stop it.

## Hardware mapping

From the [vendor schematic V1.0](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/tree/main/hardware/schematic) and the vendor's `pin_config.h`.

| Function | Connection |
| --- | --- |
| Display CO5300, QSPI | SIO0–3 GPIO4–7, SCLK 11, CS 12, RESET 8, 22-column offset |
| Display supply enable | AXP2101 ALDO2 (I2C 0x34) |
| Touch FT3168 | I2C 0x38, SDA 15, SCL 14, RESET 9 |
| BOOT key | GPIO0, low when pressed |
| PWR key | GPIO10, high when pressed |
| USB-C data | GPIO19 (D−), GPIO20 (D+) through 22 Ω, same pins as the M5 boards |

The USB-C connector has 5.1 kΩ pull-downs on CC1 and CC2, and VBUS leads only to the charger input. That matches the StickS3, which its maker reports connecting to an FM-1 with VBUS at about 0 V.

Files are kept in 8 MiB of internal flash. The catalogue can hold 2,048 entries (512 on the M5 boards): on 2026-12-28 the Hub's file was 1.75 MB with 624 entries. The microSD slot, microphones, speaker, motion sensor, clock and vibration motor are not used.

## What is untested

One user reports that the app runs on the board. They also reached the catalogue download, which needs a working Wi-Fi connection. These have not been reported yet:

- **Catalogue:** loading the full Hub file on the board, after the size limit was raised.
- **Touch and display details:** accuracy of the keyboard, colours, offset and brightness.
- **Battery reading, dimming**, and running from the battery alone.
- **USB:** detecting an FM-1, the off/on boot-key connection, backup, install and restore.

Suggested order: check screen, touch and Wi-Fi without the FM-1; then **Connect FM-1**, which only identifies it; then **Create backup** and export it through the web interface; and only then install something.

## Building

```
pio run -e waveshare-206
python3 tools/package_release.py waveshare-206
```
