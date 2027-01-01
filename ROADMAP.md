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

- **Wired network (the built-in LAN port)** – first on the Pi 4 and Pi 400: with
  a cable plugged in it is used in place of the WLAN, for everything that works
  over the WLAN today. Pi 500 and Pi 3 later; the Pi 3A+ and Zero 2 W have no
  LAN port. ([#98](https://github.com/simplemusic-repo/Pi4000/issues/98))

## Later

- **USB sticks:** hard disks made of a folder, and writing to `USB0:`; sticks on
  the Pi 3 and Zero 2 W. Images on a stick work since v2.05
  ([docs/USB-STICK.md](docs/USB-STICK.md)).
- **RTG:** a blitter for the uaegfx card.
