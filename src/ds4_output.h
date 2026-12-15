#ifndef DS4_OUTPUT_H
#define DS4_OUTPUT_H
#include <stdint.h>

/* DS4 BT output report helper. Payload is USB-0x05-style data (flags first);
 * the implementation builds the 78-byte BT 0x11 report and CRC. */
void ds4_send_output_payload(const uint8_t *payload, uint16_t len);
uint8_t ds4_get_output_hdr2(void);
void ds4_set_output_hdr2(uint8_t value);

#endif
