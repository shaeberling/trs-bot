
To build and flash:

```sh
cmake -S . -B build -G Ninja && ninja -C build && picotool load -fx build/protocol-test.uf2
```

To test the firmware, plug in the Pico and run the client. It needs
[uv](https://docs.astral.sh/uv/), which installs the dependencies by itself.
This fires the solenoid on GP15 (use `--pin` for another one):

```sh
./client.py
```

To type commands yourself, with line editing and history:

```sh
./client.py -i
```

## Without a Pico

`sim` has a simulated Pico that runs the real `main.cpp` on a Mac, with fake
versions of the Pico SDK functions it uses. To build and run it:

```sh
mkdir -p build && clang++ -std=c++20 -Wall -Isim main.cpp sim/sim.cpp -o build/sim && build/sim
```

It prints the name of its serial port, then a line each time a pin's PWM
changes (time in ms, pin, percent). In another terminal, pass it that port:

```sh
./client.py --port /dev/ttysNNN
```

If the firmware starts using another SDK function, add a fake one to `sim`.
