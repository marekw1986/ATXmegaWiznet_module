/*
 * common.c
 *
 * Created: 2014-07-07 11:20:42
 *  Author: Marek
 */

#include "common.h"
#include "../nvm/nvm.h"

cfg_t cfg;

#define CFG_EEPROM_ADDR   0x00

const cfg_t pgm_cfg PROGMEM = {
	{
        {0x00, 0x08, 0xDC, 0x12, 0x34, 0x56}, // MAC address
        {192, 168, 1, 37},                     // IP address
        {255, 255, 255, 0},                    // Subnet Mask
        {192, 168, 1, 1},                     // Gateway
        {8, 8, 8, 8},                         // DNS server
        NETINFO_DHCP        
    },
    //ntpaddr
	"ntp.icm.edu.pl",
	//ntp_update_interval
	3600,
	//dht_update_interval
	5,
	//log_interval
	30
};



uint8_t parse_ip(char *src, uint8_t dst[]) {
	uint16_t ipbuf[4];
	uint8_t i;
	if (sscanf(src, "%i.%i.%i.%i", &ipbuf[0], &ipbuf[1], &ipbuf[2], &ipbuf[3]) != 4) return 0;
	for (i=0; i<4; i++) {
		if (!( (ipbuf[i]>=0) && (ipbuf[i] <= 255) )) return 0;
	}
	for (i=0; i<4; i++) {
		dst[i] = (uint8_t) ipbuf[i];
	}
	return 1;
}


uint8_t parse_mac(char *src, uint8_t dst[]) {
	uint16_t ipbuf[6];
	uint8_t i;
	if (sscanf(src, "%i:%i:%i:%i:%i:%i", &ipbuf[0], &ipbuf[1], &ipbuf[2], &ipbuf[3], &ipbuf[4], &ipbuf[5]) != 6) return 0;
	for (i=0; i<6; i++) {
		if (!( (ipbuf[i]>=0) && (ipbuf[i] <= 255) )) return 0;
	}
	if (ipbuf[0] & 0x03) return 0;  //Dwa najm³odsze bity pierwszego numeru musz¹ byæ wyzerowane!
	for (i=0; i<6; i++) {
		dst[i] = (uint8_t) ipbuf[i];
	}
	return 1;
}


void copy_eem_to_ram( void ) {
	nvm_wait_until_ready();
	nvm_eeprom_read_buffer( CFG_EEPROM_ADDR, &cfg, sizeof(cfg) );
}

void copy_ram_to_eem( void ) {
	nvm_wait_until_ready();
	nvm_eeprom_erase_and_write_buffer( CFG_EEPROM_ADDR, &cfg, sizeof(cfg) );
}

void copy_pgm_to_ram( void ) {
	memcpy_P( &cfg, &pgm_cfg, sizeof(cfg) );
}

void load_defaults( void ) {
	copy_pgm_to_ram();
	copy_ram_to_eem();
}

void check_and_load_defaults( void ) {
	uint8_t i, len = sizeof( cfg );
	uint8_t * ram_wsk = (uint8_t*)&cfg;
	copy_eem_to_ram();
	for(i=0; i<len; i++) {
		if( 0xff == *ram_wsk++ ) continue;
		break;
	}
	if( i == len ) {
		load_defaults();
	}
}


uint8_t mac_is_null (uint8_t *mac) {
	uint8_t i;
	uint16_t result = 0;
	
	for (i=0; i<6; i++) {
		result += mac[i];
	}
	
	return (result == 0);
}

uint8_t is_printable(char c) {
    return (c >= 32 && c <= 126);
}