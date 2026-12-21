
/*
 * Simulated Pico: runs the real firmware (../main.cpp) on a Mac, with a
 * pseudo-terminal in place of USB serial. See ../README.md to build and run it.
 *
 * Writes to stderr the name of the serial port to connect to, then a line each
 * time a pin's PWM changes:
 *
 *     <MS SINCE BOOT> <PIN> <PERCENT>
 *
 * Not simulated: USB latency, disconnection (the firmware always thinks it's
 * connected), and the time it takes a solenoid to move.
 */

#include <fcntl.h>
#include <inttypes.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "pico/stdlib.h"
#include "hardware/pwm.h"

namespace {

constexpr int PIN_COUNT = 30;
constexpr int SLICE_COUNT = 8;

// Our end of the pseudo-terminal.
int g_pty;

uint16_t g_wrap[SLICE_COUNT];
uint16_t g_level[PIN_COUNT];

uint64_t host_time_us() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * UINT64_C(1'000'000) + ts.tv_nsec / 1000;
}

const uint64_t g_boot_us = host_time_us();

void check(bool ok, const char *what) {
    if (!ok) {
        perror(what);
        exit(1);
    }
}

/**
 * Write function for stdout. Sends \n as \r\n, like the Pico SDK.
 */
int write_to_pty(void *, const char *buffer, int length) {
    for (int i = 0; i < length; i++) {
        if (buffer[i] == '\n') {
            write(g_pty, "\r", 1);
        }
        write(g_pty, &buffer[i], 1);
    }
    return length;
}

} // Namespace

/**
 * Create the pseudo-terminal and send stdout to it.
 */
void stdio_init_all() {
    g_pty = posix_openpt(O_RDWR | O_NOCTTY);
    check(g_pty != -1 && grantpt(g_pty) == 0 && unlockpt(g_pty) == 0, "open pty");
    const char *port = ptsname(g_pty);

    // Turn off echo and line editing. Leave the client's end open so that the
    // port and its settings survive the client disconnecting.
    int client_end = open(port, O_RDWR | O_NOCTTY);
    check(client_end != -1, port);
    termios settings;
    check(tcgetattr(client_end, &settings) == 0, "tcgetattr");
    cfmakeraw(&settings);
    check(tcsetattr(client_end, TCSANOW, &settings) == 0, "tcsetattr");

    // Drop output rather than block if the client stops reading, as the
    // firmware does.
    check(fcntl(g_pty, F_SETFL, O_NONBLOCK) == 0, "fcntl");
    stdout = funopen(nullptr, nullptr, write_to_pty, nullptr, nullptr);
    check(stdout != nullptr, "funopen");
    setvbuf(stdout, nullptr, _IOLBF, 0);

    fprintf(stderr, "Port: %s\n", port);
}

bool stdio_usb_connected() {
    return true;
}

/**
 * Ignores the timeout and waits up to 1 ms, so that the firmware's polling loop
 * doesn't use a whole CPU.
 */
int getchar_timeout_us(uint32_t) {
    pollfd fd = { .fd = g_pty, .events = POLLIN, .revents = 0 };
    unsigned char ch;
    if (poll(&fd, 1, 1) == 1 && read(g_pty, &ch, 1) == 1) {
        return ch;
    }
    return PICO_ERROR_TIMEOUT;
}

uint64_t time_us_64() {
    return host_time_us() - g_boot_us;
}

void sleep_ms(uint32_t ms) {
    usleep(ms * 1000);
}

void pwm_set_wrap(uint slice, uint16_t wrap) {
    g_wrap[slice] = wrap;
}

void pwm_set_gpio_level(uint gpio, uint16_t level) {
    if (level != g_level[gpio]) {
        g_level[gpio] = level;
        int percent = level * 100 / (g_wrap[pwm_gpio_to_slice_num(gpio)] + 1);
        fprintf(stderr, "%" PRIu64 " %u %d\n", time_us_64() / 1000, gpio, percent);
    }
}
