# Atari joysticks on the GPIO pins (Pi 4, 400, 500 and 5)

Since v1.57 Pi4000 reads one or two passive Atari/Commodore DB9 joysticks
(four directions, one fire button) straight from the Pi's GPIO pins, wired like
BMC64's **GPIO Config 1** – so the joystick adapters made for BMC64 work.
Contributed by mcgurk (pull request #33).

On the **Pi 4 and Pi 400**, and since v2.08 on the **Pi 500 and Pi 5 (Beta)**.
The Pi 3 ignores the setting (the log says so).

## Switching it on

It is **off** unless `amiga/dat/bm-amiga.ini` says so:

```ini
gpiojoy=1     ; one stick: Amiga port 2
gpiojoy=2     ; two sticks: port 2 and port 1 (port 1 shared with the mouse)
```

Restart the Pi after changing it. Without the line, or with `gpiojoy=off`,
Pi4000 does not touch a single GPIO pin and everything works as before.

The log (`amiga/sys/log.txt`) says at the start how many sticks are on.

## Other adapters: choosing the pins (Beta, v2.08)

`gpiojoypins=` says how the adapter is wired. Without the line it is BMC64's
wiring, as before.

```ini
gpiojoy=2
gpiojoypins=retropie
```

| Setting | Stick 1: up, down, left, right, fire | Stick 2 | For |
|---|---|---|---|
| `bmc64` | 17, 18, 27, 22, 23 | 5, 6, 12, 13, 19 | adapters made for BMC64 |
| `retropie` | 4, 7, 8, 9, 10 | 15, 17, 18, 22, 23 | adapters for RetroPie's `db9_gpio_rpi` driver, such as [RaspberryPi400-GPIO-DB9](https://github.com/thinghacker/RaspberryPi400-GPIO-DB9) |
| own numbers | five numbers | five more after a `/` | everything else |

Own numbers are **BCM (GPIO) numbers**, not the places on the header, in the
order up, down, left, right, fire:

```ini
gpiojoy=1
gpiojoypins=4,7,8,9,10

gpiojoy=2
gpiojoypins=4,7,8,9,10/15,17,18,22,23
```

To change the two sockets over, write the second stick's numbers first. GPIO 2
to 27 can be used, each once. If something is wrong with the line, the sticks
stay off, no pin is touched and the log says what is wrong.

One fire button. Mega Drive pads and other controllers with electronics in them
are not supported, also where the adapter was made for them.

## Wiring (BMC64 GPIO Config 1)

Power off before connecting. The switches connect the signal to common ground
(DB9 pin 8); the inputs use the Pi's internal pull-ups. 3.3 V GPIO only: leave
the DB9 supply pin (7) unconnected and do not use a controller that drives the
pins with 5 V.

| Signal | DB9 | Stick 1 BCM | Header | Stick 2 BCM | Header |
|---|---:|---:|---:|---:|---:|
| Up | 1 | 17 | 11 | 5 | 29 |
| Down | 2 | 18 | 12 | 6 | 31 |
| Left | 3 | 27 | 13 | 12 | 32 |
| Right | 4 | 22 | 15 | 13 | 33 |
| Fire | 6 | 23 | 16 | 19 | 35 |
| Ground | 8 | GND | 6, 9, 14 … | GND | 6, 9, 14 … |

With `gpiojoy=1` only stick 1's pins are used; stick 2's stay free.

## Controls

- **Stick 1 is Amiga port 2**, the joystick port of almost every game.
- **Stick 2 (`gpiojoy=2`) is port 1**, which it shares with the USB mouse. A
  direction or fire on stick 2 takes the port over at once. To give it back,
  let go of stick 2 completely, then move the mouse or press a mouse button –
  no menu needed, so after a two-player game the Workbench works again. While
  the stick has the port, small pointer movements are possible, because the
  stick and the mouse share the port's counters (as on a real Amiga).
- A port with a GPIO stick on it belongs to the stick: a Bluetooth controller
  sends nothing to it (with `gpiojoy=2` Bluetooth controllers are not used at
  all). Use the GPIO sticks *or* a USB gamepad on a port, not both at once.
- The keyboard joystick (F11 → Controller) and the USB keyboard keep working
  as before; switch the keyboard joystick off there if the arrow keys and Ctrl
  should only be keys.

## LEDs

Never put an LED or another output on a joystick pin: the switch would short
the driven pin to ground. Pi4000 checks this: with GPIO joysticks on, an LED
set on one of their pins is left off, and the log says so. The pins suggested
in [LEDS.md](LEDS.md) (10, 9, 11) are free of both sticks with BMC64's wiring;
`retropie` uses 9 and 10 itself.

## Tested

The joystick and mouse sharing code was tested by mcgurk on a Pi 400 (two-player
games, back to the Workbench) in a v1.56 build. In v1.57 the same code is
switched on by `gpiojoy=`; that switch, the LED check and `gpiojoy=1` were
tested on the PC (`tests/test_pi4_gpio_*.c`), not yet on a Pi. The Pi 4 uses
the same chip and kernel as the Pi 400 but has not been tried with an adapter.

The choice of pins and the Pi 500 and Pi 5 (v2.08) were tested on the PC only
(`tests/test_v208_gpiopins*.c`), with a made-up RP1 for the Pi 500 and Pi 5:
**not on a real Pi, and not with an adapter yet.**
