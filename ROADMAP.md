# Planned

What is still to come, roughly by importance. Finished items move to the
release notes and disappear from here.

## Next

- **Choosing the access point in the WLAN menu** – when several devices send
  the same network name (router and repeater), Pi4000 takes the strongest; a
  choice in the menu would let you pick a specific one.
- **USB gamepads and USB sticks on the Raspberry Pi 4 / 400** – test more
  devices with the VL805 driver. See the [supported controller types](docs/SETUP.md#usb-controllers-on-pi-4-and-pi-400).

- **Raspberry Pi 500: two Bluetooth controllers for two players** – Bluetooth
  takes one controller at a time there. Planned: a second one, each with its
  own Amiga joystick port.

- **Wired network (the built-in LAN port)** on the Pi 500, Pi 5 and Pi 3; the
  Pi 4 and Pi 400 have it since v2.05. ([#98](https://github.com/simplemusic-repo/Pi4000/issues/98))

## Later

- **USB sticks:** hard disks made of a folder, and writing to `USB0:`; sticks on
  the Pi 3 and Zero 2 W. Images on a stick work since v2.05
  ([docs/USB-STICK.md](docs/USB-STICK.md)).
- **RTG:** a blitter for the uaegfx card.
- **Sound:** USB sound cards of Audio Class 2 (most external DACs) and USB sound on
  the Pi 5; perhaps sound boards (HATs) on the GPIO pins.
  ([#107](https://github.com/simplemusic-repo/Pi4000/issues/107))
- **Raspberry Pi 5:** everything from a USB stick or an NVMe drive, without an SD
  card. ([#108](https://github.com/simplemusic-repo/Pi4000/issues/108))
