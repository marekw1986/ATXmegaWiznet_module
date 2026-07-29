#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <string.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/wdt.h>

#include "parser.h"
#include "../usb_cdc/cdc.h"

static int8_t uptime_service(uint8_t inout, char * params);
static int8_t time_service(uint8_t inout, char * params);
static int8_t reset_service(uint8_t inout, char * params);
static int8_t myip_service(uint8_t inout, char * params);
static int8_t gwip_service(uint8_t inout, char * params);
static int8_t ipmask_service(uint8_t inout, char * params);
static int8_t dnsip_service(uint8_t inout, char * params);
static int8_t ntpaddr_service(uint8_t inout, char * params);
static int8_t save_config_service(uint8_t inout, char * params);
static int8_t mac_service(uint8_t inout, char * params);
static int8_t factory_service(uint8_t inout, char * params);


#define CMD_CNT 	15

const cmd_t commands[CMD_CNT] PROGMEM = {
		{"uptime",      uptime_service},
		{"time",		time_service},
		{"reset",		reset_service},
		{"ip",          myip_service},
		{"gateway",		gwip_service},
		{"netsmask",	ipmask_service},
		{"dns",         dnsip_service},
		{"ntp",         ntpaddr_service},						
		{"save",        save_config_service},
		{"mac",         mac_service},
		{"defaults",	factory_service},
};


void parse_data(char * pBuf) {

	int8_t (*_srv)(uint8_t inout, char * data);

	char * cmd_ptr;
	char * rest;
	uint8_t i=0, len;

	if ( strpbrk(pBuf, "=?"))	{
		if ( strpbrk(pBuf, "?"))	{
			cmd_ptr = strtok_r(pBuf, "?", &rest);
			len = strlen(cmd_ptr);
			for(i=0;i<CMD_CNT;i++) {
				if ( len && 0 == strncasecmp_P(cmd_ptr, commands[i].command, len) ) {
					if( pgm_read_word(commands[i].command) ) {
						_srv = (void *)pgm_read_word( &commands[i].callback );
						if( _srv) {
							if( _srv(0, rest) < 0 ) cdc_puts_P(PSTR("ERROR\r\n"));
						}
					}
					break;
				}
			}

		} else {
			cmd_ptr = strtok_r(pBuf, "=", &rest);
			len = strlen(cmd_ptr);
			for(i=0;i<CMD_CNT;i++) {
				if ( len && 0 == strncasecmp_P(cmd_ptr, commands[i].command, len) ) {
					if( pgm_read_word(commands[i].command) ) {
						_srv = (void *)pgm_read_word( &commands[i].callback );
						if( _srv && ! _srv(1, rest) ) cdc_puts_P(PSTR("OK\r\n"));
						else  cdc_puts_P(PSTR("ERROR\r\n"));
					}
					break;
				}
			}
		}

	} else {
		if( 0 == pBuf[0] )  cdc_puts_P(PSTR("ERROR\r\n"));
		else {
			for(i=0;i<CMD_CNT;i++) {
				if ( 0 == strncasecmp_P(pBuf, commands[i].command, strlen(pBuf)) ) {
					if( pgm_read_word(commands[i].command) ) {
						_srv = (void *)pgm_read_word( &commands[i].callback );
						if( _srv) _srv(2,0);
					}
					break;
				}
			}
		}
	}

	if( CMD_CNT == i ) cdc_puts_P(PSTR("UNKNOWN COMMAND\r\n"));
}


// Callbacks
static int8_t uptime_service(uint8_t inout, char * params) {
	
	char temp[50];
	
    uint32_t uptime = 42;
    
	if ((inout == 0) || (inout == 2)) {
		snprintf_P(temp, sizeof(temp), PSTR("uptime: %ld\r\n"), uptime);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}

static int8_t time_service(uint8_t inout, char * params) {
	
	uint32_t time = 0;
	char temp[50];
	
	if ((inout == 0) || (inout == 2)) {
		cli();
//		time = rtc;
		sei();
		snprintf_P(temp, sizeof(temp), PSTR("time: %lu\r\n"), time);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t reset_service(uint8_t inout, char * params) {
	if (inout == 2) {
		wdt_enable(WDTO_15MS);
		while(1);
	}
	else return -1;
}



static int8_t myip_service(uint8_t inout, char * params) {

	char temp[50];

	if ( (inout == 0) || (inout==2) ) {
//		snprintf_P(temp, sizeof(temp), PSTR("+ip: %i.%i.%i.%i\r\n"), myip[0], myip[1], myip[2], myip[3]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t gwip_service(uint8_t inout, char * params) {
	
	char temp[50];
	
	if ( (inout == 0) || (inout == 2) ) {
//		snprintf_P(temp, sizeof(temp), PSTR("gateway: %i.%i.%i.%i\r\n"), gwip[0], gwip[1], gwip[2], gwip[3]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t ipmask_service(uint8_t inout, char * params) {
	
	char temp[50];
		
	if ( (inout == 0) || (inout==2) ) {
//		snprintf_P(temp, sizeof(temp), PSTR("mask: %i.%i.%i.%i\r\n"), ipmask[0], ipmask[1], ipmask[2], ipmask[3]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t dnsip_service(uint8_t inout, char * params) {
	
	char temp[50];
	
	if ((inout == 0) || (inout == 1)) {
//		if (inout == 1) {
//			if (!(parse_ip(params, cfg.dnsip))) {
//				cdc_puts_P(PSTR("INVALID IP NUMBER\r\n"));
//				return -1;
//			}
//		}
//		snprintf_P(temp, sizeof(temp), PSTR("dnsip: %i.%i.%i.%i\r\n"), cfg.dnsip[0], cfg.dnsip[1], cfg.dnsip[2], cfg.dnsip[3]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}

static int8_t ntpaddr_service(uint8_t inout, char * params) {
	
	char temp[50];
	char *ptr;	
	
	if ((inout == 0) || (inout == 1)) {
		if (inout == 1) {
			ptr = strtok_P(params, PSTR("\r\n "));
			while (ptr) ptr = strtok_P(NULL, PSTR("\r\n "));
//			strncpy(cfg.ntpaddr, params, sizeof(cfg.ntpaddr));
		}
//		snprintf_P(temp, sizeof(temp), PSTR("ntpaddr: %s\r\n"), cfg.ntpaddr);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t save_config_service(uint8_t inout, char * params) {
	if (inout == 2) {
//		copy_ram_to_eem();
		cdc_puts_P(PSTR("config saved\r\n"));
		return 0;
	}
	else return -1;
}


static int8_t mac_service(uint8_t inout, char * params) {
	
	char temp[50];
	
	if (inout == 0) {
//		snprintf_P(temp, sizeof(temp), PSTR("mac: %.2X:%.2X:%.2X:%.2X:%.2X:%.2X\r\n"), mymac[0], mymac[1], mymac[2], mymac[3], mymac[4], mymac[5]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t factory_service(uint8_t inout, char * params) {
	
	if (inout == 2) {
		//load_defaults();
		wdt_enable(WDTO_15MS);
		while(1);
	}
	
	return -1;
}
