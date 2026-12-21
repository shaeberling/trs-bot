
# Protocol between laptop and Pico

## Communication

We'll use USB serial. Round-trip latency is 1-2 ms (to be measured).

On the Pico side we already enable `pico_enable_stdio_usb(... 1)`, so stdio goes
to USB serial. Use `getchar_timeout_us(0)` to poll.

On the laptop, use `pyserial` for Python or `serialport` for TypeScript. On a
Mac it'll show up as `/dev/cu.usbmodemXXXX`, no driver needed, and baud rate is
ignored. The Pico will have the Raspberry Pi's USB vendor ID (0x2E8A), if we
want to search that way.

Rejected alternatives: Wi-Fi UDP (jitter is worse, Wi-Fi can be unreliable at a
conference); hardware UART (more complex, but would free up USB).

## Protocol

Each _pin_ in the protocol is a GPIO pin. This lets us re-map keys
on the laptop side. Because of the way PWM works on the Pico, we'll use
GPIO pins 0 to 15. There are higher pins available, but their PWM values
overlap with those between 0 to 15.

Each command or reply is an ASCII line. The command may be terminated by either
0x0A or 0x0D. The reply will be terminated by 0x0D 0x0A, so that it looks right
in a serial terminal program; clients should ignore trailing whitespace. Each
line is a one-letter command followed by space-separated parameters.

Commands are:

- `P <PIN> <MS>`
  - Press `PIN` for `MS` milliseconds. If the pin is already down, keep it down
    and set it to release in `MS` milliseconds. If `MS` is more than 250, clamp
    at 250. Replies `P`.
- `R <PIN>`
  - Release pin `PIN`. Replies `R <N>` where `N` is the number of milliseconds
    it had been down, or -1 if it's not currently down.
- `C`
  - Clear all pins. Replies `C <COUNT>` where `COUNT` is the number of pins
    released.
- `S <PARAM> <VALUE>`
  - Set parameter `PARAM` to value `VALUE`. Parameters are listed below.
    Replies `S <VALUE>` with the previous value.
- `V`
  - Replies `V <N>` where `N` is the version number (positive integer) of
    the firmware.
- `# <ANYTHING>`
  - Can go in either direction and is ignored by the other side.

The Pico's response also includes:

- `E <ANYTHING>`
  - Error response from the Pico, if the command is invalid.

When pressing a key, the Pico will:

- Perform peak-and-hold PWM: _full PWM_ initially, then a lower _hold PWM_ to
  keep the key pressed.
- Enforce a maximum hold time or duty-cycle limit, so nothing overheats.

Also:

- All keys are released on start-up and connection disconnect.

## Parameters

See the source code for the default values for these parameters.

- `PEAK_PWM`
  - PWM value when initially pressing a key, as a percentage (0 to 100).
- `HOLD_PWM`
  - PWM value when holding a key, as a percentage (0 to 100).
- `PEAK_MS`
  - Number of milliseconds to use `PEAK_PWM` before switching to `HOLD_PWM`.

## To do

- Measure the round-trip latency.

