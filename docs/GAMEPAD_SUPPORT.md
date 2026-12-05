# SCS Emulator 0.6.3 — controller support

The native X11 emulator supports up to two external gamepads. SDL2 GameController is the preferred backend; the emulator loads SDL2 dynamically, so SDL development headers and link-time dependencies are not required. When SDL2 is unavailable or cannot access a device, the Linux `/dev/input/js*` backend is available.

## SCS mapping

| Host controller control | SCS destination |
|---|---|
| D-pad up/down/left/right | `$3FC6` / `$3FC7`, bits 0–3 |
| A | `$3FC6` / `$3FC7`, bit 4 |
| B | `$3FC6` / `$3FC7`, bit 5 |
| Start | `$3FC6` / `$3FC7`, bit 6 |
| Select / Back | `$3FC6` / `$3FC7`, bit 7 |
| X | Player-one-only `$3FDE`, bit 0 (heart button) |

All SCS input bits are active-high. Two devices are assigned independently to player 1 and player 2. X on player 2 does not assert player 1's heart input because the second SCS controller has no heart button. Existing keyboard mappings remain available.

The left analog stick also acts as a digital D-pad. A held D-pad direction and the equivalent stick direction are combined; opposing directions can both be set in the host input byte.

## Controller types

1. **SDL-mapped GameControllers:** SDL normalizes devices that have a mapping in its database. This includes many Xbox, PlayStation, Nintendo Switch Pro, 8BitDo and other controllers, depending on exact model, firmware, connection mode and installed SDL mapping database. The emulator reads logical A/B/X/Back/Start/D-pad controls, rather than guessing vendor-specific raw indexes.
2. **Unmapped SDL joysticks:** a conventional fallback reads raw buttons 0=A, 1=B, 2=X, 6=Select, 7=Start; D-pad hats; optional direction buttons 11–14; and left-stick axes 0/1. This is a best-effort convention, not a universal USB controller standard.
3. **Linux joystick fallback:** `/dev/input/js0` and `/dev/input/js1` are read non-blocking. Common button indexes, hat axes reported as `ABS_HAT0X/Y`, and axes 0/1 are supported.

The emulator explicitly enables SDL2's `SDL_GAMECONTROLLER_USE_BUTTON_LABELS` hint. This makes SDL report face-button values according to the labels printed on the controller when its mapping supports those labels; this matters for Nintendo-style layouts where the printed A/B positions differ from Xbox-style positions. For devices without a suitable SDL mapping, a device-specific mapping may still be needed. The generic raw fallback cannot infer printed button labels.

## Device discovery

Run from the emulator directory:

```sh
./scs --list-gamepads
```

The listing reports the selected backend and up to two detected devices. SDL scans periodically while the emulator is running and assigns newly connected devices to the next free SCS port. Disconnecting a device clears its held inputs. The legacy Linux joystick backend also periodically checks for devices.

Force the Linux joystick backend:

```sh
SCS_GAMEPAD_BACKEND=linux-js ./scs
```

## Custom SDL mappings

SDL's mapping environment variables are honored. You can use `SDL_GAMECONTROLLERCONFIG` or point `SDL_GAMECONTROLLERCONFIG_FILE` to a file containing SDL mapping records. The following is an illustrative mapping only; replace the GUID and raw indexes with values for the actual controller:

```text
<GUID>,My Controller,a:b0,b:b1,x:b2,back:b6,start:b7,dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,leftx:a0,lefty:a1,
```

A mapping file may contain one record per line. Start a new emulator process after changing the mapping environment or file. SDL controller mappings are documented by SDL; mappings are not written into the SCS cartridge and do not change CPU-visible register definitions.

## Keyboard fallback

- Player 1: arrows, `Z` = A, `X` = B, Enter = Start, right Shift = Select, `C` = heart.
- Player 2: `W/A/S/D` = directions, `F` = A, `G` = B, `T` = Start, `R` = Select.

The C key also remains ordinary keyboard text input to the emulated keyboard FIFO, as in 0.6.2.

## Limits

- Maximum two host gamepads at a time, matching the two SCS controller ports.
- SDL2 is optional; if it is not installed, the Linux joystick fallback is used where available.
- Generic raw button mapping is conventional only; use SDL custom mappings for unusual layouts.
- Automated testing uses SDL virtual devices. Physical Xbox, PlayStation, Nintendo, 8BitDo and SCS controllers were not available for electrical/real-device testing.
