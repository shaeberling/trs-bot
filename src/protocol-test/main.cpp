
/*
 * To do:
 *
 * Limit heat by monitoring peak/hold times. Client could do this by changing
 * the parameters to overheat the solenoids.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "pico/stdlib.h"

#include "hardware/pwm.h"
#include "hardware/clocks.h"

namespace {

constexpr int FIRMWARE_VERSION = 1;
constexpr int PWM_FREQ_HZ = 10000;
constexpr int MAX_PRESS_MS = 250;
constexpr int DEFAULT_PEAK_PWM = 100;
constexpr int DEFAULT_HOLD_PWM = 40;
constexpr int DEFAULT_PEAK_MS = 40;

/**
 * Information about a pin.
 */
struct Pin {
    /**
     * Time in ms since boot when we pressed it (see time_ms_64()), or 0 if not
     * pressed.
     */
    uint64_t press_ms;

    /**
     * Time in ms since boot when we should release it (see time_ms_64()).
     */
    uint64_t release_ms;

    /**
     * Whether doing peak PWM now.
     */
    bool doing_peak;
};

// Value at which the PWM counter will wrap, inclusive. There are
// therefore (g_pwm_top + 1) counts.
uint16_t g_pwm_top;

// Input buffer.
constexpr int BUFFER_CAPACITY = 64;
char g_buffer[BUFFER_CAPACITY]; 
int g_buffer_length; 

// Params.
int g_peak_pwm;
int g_hold_pwm;
int g_peak_ms;

// Pins. There are more than this many GPIO pins on the Pico, but
// pins 16 and above re-use PWM hardware from those below.
constexpr int PIN_COUNT = 16;
Pin g_pins[PIN_COUNT];

/**
 * Get the time since boot in ms.
 */
uint64_t time_ms_64() {
    return time_us_64() / 1000;
}

/**
 * Appends the character to the input buffer. The caller must
 * already have ensured that it can fit; this is not checked.
 */
void append_to_buffer(char ch) {
    g_buffer[g_buffer_length] = ch;
    g_buffer_length += 1;
}

/**
 * Whether another "count" bytes can fit in the input buffer.
 */
bool can_fit(int count) {
    return g_buffer_length + count <= BUFFER_CAPACITY;
}

/**
 * Whether the specified character is whitespace (space or tab).
 */
bool is_whitespace(char ch) {
    return ch == ' ' || ch == '\t';
}

/**
 * Skip over whitespace.
 */
void skip_whitespace(char **p) {
    while (is_whitespace(**p)) {
        (*p) += 1;
    }
}

/**
 * Parse the string parameter starting at *p. Terminates
 * with nul and skips subsequent whitespace. Returns null
 * if there's no parameter there.
 */
char *parse_parameter(char **p) {
    char *param = *p;
    char *end = param;

    // Skip parameter name.
    while (*end != '\0' && !is_whitespace(*end)) {
        end += 1;
    }

    if (end == param) {
        // No parameter found.
        return nullptr;
    }

    *p = end;
    skip_whitespace(p);
    *end = '\0';

    return param;
}

/**
 * Return the (non-negative) integer parameters, or -1 if it's missing or not a
 * number. Skips whitespace afterwards.
 */
int parse_uint_parameter(char **p) {
    char *param = parse_parameter(p);
    if (param == nullptr) {
        return -1;
    }

    char *after;
    int value = strtol(param, &after, 10);
    if (*after != '\0' || value < 0) {
        // Invalid non-negative number.
        return -1;
    }

    return value;
}

/**
 * Set PWM as a percent (0-100).
 */
void pwm_set_gpio_percent(int pin, int percent) {
    pwm_set_gpio_level(pin, (g_pwm_top + 1) * percent / 100);
}

/**
 * Set all params to their default values.
 */
void reset_params() {
    g_peak_pwm = DEFAULT_PEAK_PWM;
    g_hold_pwm = DEFAULT_HOLD_PWM;
    g_peak_ms = DEFAULT_PEAK_MS;
}

/**
 * Release all pins. Returns the number of pins released.
 */
int release_all() {
    int release_count = 0;

    for (int pin_number = 0; pin_number < PIN_COUNT; pin_number++) {
        Pin *pin = &g_pins[pin_number];
        if (pin->press_ms != 0) {
            pin->press_ms = 0;
            pin->release_ms = 0;
            pin->doing_peak = false;
            pwm_set_gpio_percent(pin_number, 0);
            release_count += 1;
        }
    }

    return release_count;
}

/**
 * Parse the "P" command and press the key.
 */
void press(char *p) {
    if (!is_whitespace(*p)) {
        printf("E command must be followed by whitespace.\n");
        return;
    }
    skip_whitespace(&p);

    int pin_number = parse_uint_parameter(&p);
    if (pin_number == -1) {
        printf("E expected parameter pin.\n");
        return;
    }
    if (pin_number >= PIN_COUNT) {
        printf("E pin number too high %d >= %d.\n", pin_number, PIN_COUNT);
        return;
    }
    Pin *pin = &g_pins[pin_number];

    int ms = parse_uint_parameter(&p);
    if (ms == -1) {
        printf("E expected parameter ms.\n");
        return;
    }
    if (ms > MAX_PRESS_MS) {
        ms = MAX_PRESS_MS;
    }

    if (*p != '\0') {
        printf("E extra parameter.\n");
        return;
    }

    uint64_t now = time_ms_64();
    if (pin->press_ms == 0) {
        // Not yet pressed.
        pin->press_ms = now;
        pin->doing_peak = true;
        pwm_set_gpio_percent(pin_number, g_peak_pwm);
    }
    pin->release_ms = now + ms;
    printf("P\n");
}

/**
 * Parse the "R" command and release the key.
 */
void release(char *p) {
    if (!is_whitespace(*p)) {
        printf("E command must be followed by whitespace.\n");
        return;
    }
    skip_whitespace(&p);

    int pin_number = parse_uint_parameter(&p);
    if (pin_number == -1) {
        printf("E expected parameter pin.\n");
        return;
    }
    if (pin_number >= PIN_COUNT) {
        printf("E pin number too high %d >= %d.\n", pin_number, PIN_COUNT);
        return;
    }
    Pin *pin = &g_pins[pin_number];

    if (*p != '\0') {
        printf("E extra parameter.\n");
        return;
    }

    if (pin->press_ms == 0) {
        // Not pressed.
        printf("R -1\n");
    } else {
        uint64_t now = time_ms_64();
        uint64_t elapsed = now - pin->press_ms;
        pin->press_ms = 0;
        pin->release_ms = 0;
        pin->doing_peak = false;
        pwm_set_gpio_percent(pin_number, 0);
        printf("R %" PRIu64 "\n", elapsed);
    }
}

/**
 * Parse the "C" command and clear all keys.
 */
void clear(char *p) {
    skip_whitespace(&p);
    if (*p != '\0') {
        printf("E extra parameter.\n");
        return;
    }

    int release_count = release_all();

    printf("C %d\n", release_count);
}

/**
 * Parse the "S" command and set the parameter.
 */
void set_param(char *p) {
    if (!is_whitespace(*p)) {
        printf("E command must be followed by whitespace.\n");
        return;
    }
    skip_whitespace(&p);

    char *param = parse_parameter(&p);
    if (param == nullptr) {
        printf("E expected parameter name.\n");
        return;
    }

    int value = parse_uint_parameter(&p);
    if (value == -1) {
        printf("E expected parameter value.\n");
        return;
    }

    if (*p != '\0') {
        printf("E extra parameter.\n");
        return;
    }

    if (strcmp(param, "PEAK_PWM") == 0) {
        if (value > 100) {
            printf("E PEAK_PWM is 0 to 100.\n");
        } else {
            int previous_value = g_peak_pwm;
            g_peak_pwm = value;
            printf("S %d\n", previous_value);
        }
    } else if (strcmp(param, "HOLD_PWM") == 0) {
        if (value > 100) {
            printf("E HOLD_PWM is 0 to 100.\n");
        } else {
            int previous_value = g_hold_pwm;
            g_hold_pwm = value;
            printf("S %d\n", previous_value);
        }
    } else if (strcmp(param, "PEAK_MS") == 0) {
        int previous_value = g_peak_ms;
        g_peak_ms = value;
        printf("S %d\n", previous_value);
    } else {
        printf("E Unknown parameters \"%s\".\n", param);
    }
}

/**
 * Handles the command and replies. Does not empty the buffer.
 */
void handle_command() {
    if (!can_fit(1)) {
        // Shouldn't happen.
        printf("E Buffer too large.\n");
        return;
    }
    append_to_buffer('\0');

    char *p = g_buffer;
    skip_whitespace(&p);

    if (*p == '\0' || *p == '#') {
        // Empty line or comment, nothing to do.
        return;
    }

    char command = *p;
    p += 1;
    switch (command) {
        case 'P':
            // Press a button.
            press(p);
            break;

        case 'R':
            // Release specific button.
            release(p);
            break;

        case 'C':
            // Clear: release all buttons.
            clear(p);
            break;

        case 'S':
            // Set param.
            set_param(p);
            break;

        case 'V':
            // Version.
            printf("V %d\n", FIRMWARE_VERSION);
            break;

        default:
            // Unknown command.
            printf("E unknown command \"%c\".\n", command);
            break;
    }
}

void process_pins() {
    uint64_t now = time_ms_64();

    for (int pin_number = 0; pin_number < PIN_COUNT; pin_number++) {
        Pin *pin = &g_pins[pin_number];
        if (pin->press_ms != 0) {
            if (pin->release_ms <= now) {
                // Release pin.
                pin->press_ms = 0;
                pin->release_ms = 0;
                pin->doing_peak = false;
                pwm_set_gpio_percent(pin_number, 0);
            } else if (pin->doing_peak && pin->press_ms + g_peak_ms <= now) {
                // Switch PWM to hold.
                pwm_set_gpio_percent(pin_number, g_hold_pwm);
                pin->doing_peak = false;
            }
        }
    }
}

} // Namespace

int main(void) {
    // Initialize data.
    g_buffer_length = 0;
    for (int i = 0; i < PIN_COUNT; i++) {
        g_pins[i].press_ms = 0;
        g_pins[i].release_ms = 0;
        g_pins[i].doing_peak = false;
    }
    reset_params();

    stdio_init_all();

    // 14999 at 150 MHz.
    g_pwm_top = clock_get_hz(clk_sys) / PWM_FREQ_HZ - 1;

    // Initialize the pin and PWM hardware.
    for (int pin_number = 0; pin_number < PIN_COUNT; pin_number++) {
        gpio_init(pin_number);
        gpio_set_dir(pin_number, GPIO_OUT);
        // Hand the pin to the PWM block.
        gpio_set_function(pin_number, GPIO_FUNC_PWM);
        uint slice = pwm_gpio_to_slice_num(pin_number);
        pwm_set_wrap(slice, g_pwm_top);
        pwm_set_gpio_percent(pin_number, 0);
        pwm_set_enabled(slice, true);
    }

    bool connected = false;
    bool overflow = false;

    while (true) {
        if (!stdio_usb_connected()) {
            release_all();
            reset_params();
            connected = false;
            overflow = false;
            g_buffer_length = 0;
        }

        if (!connected) {
            // Wait until a serial monitor connects.
            while (!stdio_usb_connected()) {
                sleep_ms(100);
            }
            printf("# Firmware version %d. Ready.\n", FIRMWARE_VERSION);
            connected = true;
        }

        process_pins();

        // Non-blocking poll.
        int ch = getchar_timeout_us(0);
        switch (ch) {
            case PICO_ERROR_TIMEOUT:
                // Nothing.
                break;

            case 8:
            case 127:
                // Backspace.
                if (g_buffer_length > 0) {
                    g_buffer_length -= 1;
                }
                break;

            case 10:
            case 13:
                // Newline.
                if (overflow) {
                    printf("E Command overflowed buffer.\n");
                } else {
                    handle_command();
                }
                g_buffer_length = 0;
                overflow = false;
                break;

            default:
                // Regular character. Must fit the character and later nul.
                if (ch >= 32 && ch < 127) {
                    if (can_fit(2)) {
                        append_to_buffer(ch);
                    } else {
                        overflow = true;
                    }
                }
                break;
        }
    }
}
