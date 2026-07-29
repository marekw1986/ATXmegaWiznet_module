#include <avr/pgmspace.h>
#include <string.h>
#include <ctype.h>
#include "cdc.h"
#include "../time/my_time.h"
#include "../common/common.h"
#include "../common/parser.h"

#define CDC_LINE_BUF_SIZE   64

static char line_buf[CDC_LINE_BUF_SIZE];
static uint8_t line_pos = 0;
static volatile bool cdc_opened = false;
static bool cdc_welcome_pending = false;

uint8_t cdc_serial_number[USB_DEVICE_GET_SERIAL_NAME_LENGTH + 1];

static const char welcome_msg[] PROGMEM = "Welcome traveller\r\n";

void cdc_start(void)
{
	udc_start();
}

/* Called by ASF via UDI_CDC_SET_DTR_EXT whenever the host opens/closes
 * the port (terminal connect/disconnect). */
void cdc_set_dtr(bool enable)
{
	cdc_opened = enable;
	if (enable) {
		cdc_welcome_pending = true;
	}
	line_pos = 0;  // discard any partial line from a previous session
}

static void cdc_put_welcome(void)
{
	char c;
	uint8_t i = 0;

	while ((c = pgm_read_byte(&welcome_msg[i])) != '\0') {
		udi_cdc_putc(c);
		i++;
	}
    cdc_puts_P(PSTR("\r\n>"));
}

void cdc_puts(const char* str) {
    while(*str) {
        if (!udi_cdc_is_tx_ready()) {break;}
        udi_cdc_putc(*str);
        str++;
    }
}

void cdc_puts_P(const char* str) {
    char c;
    while((c = pgm_read_byte(str))) {
        if (!udi_cdc_is_tx_ready()) {break;}
        udi_cdc_putc(c);
        str++;
    }
}

void handle_cdc(void)
{
    if (cdc_welcome_pending && udi_cdc_is_tx_ready()) {
        cdc_put_welcome();
        cdc_welcome_pending = false;
    }
    if (!udi_cdc_is_rx_ready()) {
        return;
    }

    char c = udi_cdc_getc();

    if (c == '\r') {
        line_buf[line_pos] = '\0';
        if (udi_cdc_is_tx_ready()) {
            udi_cdc_putc('\r');
            udi_cdc_putc('\n');
        }
        parse_data(line_buf);
        udi_cdc_putc('>');
        line_pos = 0;
        return;
    }
    if (c == '\n') {
        return;
    }

    if (c == '\b' || c == 0x7F) {
        if (line_pos > 0) {
            line_pos--;
            if (udi_cdc_is_tx_ready()) {
                udi_cdc_putc('\b');
                udi_cdc_putc(' ');
                udi_cdc_putc('\b');
            }
        }
        return;
    }

    if (isprint((unsigned char)c)) {
        if (line_pos < CDC_LINE_BUF_SIZE - 1) {
            line_buf[line_pos++] = c;
            if (udi_cdc_is_tx_ready()) {
                udi_cdc_putc(c);
            }
        } else {
            line_pos = 0;
        }
    }
}

