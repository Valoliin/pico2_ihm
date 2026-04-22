#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include <uxr/client/profile/transport/custom/custom_transport.h>

// On définit les fonctions que le linker cherchait
bool pico_usb_transport_open(struct uxrCustomTransport *transport)
{
    // stdio_init_all() est déjà appelé dans le main.cpp
    return true;
}

bool pico_usb_transport_close(struct uxrCustomTransport *transport)
{
    return true;
}

size_t pico_usb_transport_write(struct uxrCustomTransport *transport, const uint8_t *buf, size_t len, uint8_t *err)
{
    for (size_t i = 0; i < len; i++)
    {
        if (putchar_raw(buf[i]) == PICO_ERROR_TIMEOUT)
            return i;
    }
    return len;
}

size_t pico_usb_transport_read(struct uxrCustomTransport *transport, uint8_t *buf, size_t len, int timeout, uint8_t *err)
{
    absolute_time_t t = make_timeout_time_ms(timeout);
    size_t read_len = 0;
    while (read_len < len && absolute_time_diff_us(get_absolute_time(), t) > 0)
    {
        int c = getchar_timeout_us(0);
        if (c != PICO_ERROR_TIMEOUT)
        {
            buf[read_len++] = (uint8_t)c;
        }
    }
    return read_len;
}