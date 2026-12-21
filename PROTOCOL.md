
# Protocol between laptop and Pico

We'll use USB serial. Round-trip latency is 1-2 ms (to be measured).

On the Pico side we already enable `pico_enable_stdio_usb(... 1)`, so stdio goes
to USB serial. Use `getchar_timeout_us(0)` to poll.

On the laptop, use `pyserial` for Python or `serialport` for TypeScript. On a
Mac it'll show up as `/dev/cu.usbmodemXXXX`, no driver needed, and baud rate is
ignored. The Pico will have the Raspberry Pi's USB vendor ID (0x2E8A), if we
want to search that way.

Rejected alternatives: Wi-Fi UDP (jitter is worse, Wi-Fi can be unreliable at a
conference); hardware UART (more complex, but would free up USB).

Each _channel_ in the protocol is a GPIO pin. This lets us re-map keys
on the laptop side.

Each command or reply is an ASCII line. The command may be terminated by either
0x0A or 0x0D. The reply will be terminated by 0x0A (see
`stdio_set_translate_crlf`). Each line is a one-letter command followed by
space-separated parameters.

Commands are:

- `P <CHANNEL> <MS>`
  - Press `CHANNEL` (set it to 1) for `MS` milliseconds. If the channel is
    already down, keep it down and set it to release in `MS` milliseconds.
    If `MS` is more than 250, clamp at 250. Replies `P`.
- `R <CHANNEL>`
  - Release (set to 0) channel `CHANNEL`. Replies `R <N>` where `N` is
    the number of milliseconds it had been down, or -1 if it's not
    currently down.
- `C`
  - Clear (set to 0) all channels. Replies `C`.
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

- Perform peak-and-hold PWM (full PWM initially, then hold PWM to keep the key
  pressed).
- Enforce a maximum hold time or duty-cycle limit, so nothing overheats.

Also:

- All keys are released on start-up and disconnect.

## Parameters

- `PEAK_PWM`
  - PWM value when initially pressing a key (0 to 255).
- `HOLD_PWM`
  - PWM value when holding a key (0 to 255).

## To do

- Measure the round-trip latency.


