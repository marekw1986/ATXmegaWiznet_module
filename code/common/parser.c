#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <string.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/wdt.h>

#include "parser.h"
#include "../common/common.h"
#include "../usb_cdc/cdc.h"
#include "../time/my_time.h"

enum {SET_VALUE, READ_OR_EXECUTE};

static int8_t status_service(uint8_t inout, char * params);
static int8_t uptime_service(uint8_t inout, char * params);
static int8_t time_service(uint8_t inout, char * params);
static int8_t reset_service(uint8_t inout, char * params);
static int8_t myip_service(uint8_t inout, char * params);
static int8_t gwip_service(uint8_t inout, char * params);
static int8_t ipmask_service(uint8_t inout, char * params);
static int8_t dnsip_service(uint8_t inout, char * params);
static int8_t dhcp_service(uint8_t inout, char * params);
static int8_t ntpip_service(uint8_t inout, char * params);
static int8_t ntpintv_service(uint8_t inout, char * params);
static int8_t save_config_service(uint8_t inout, char * params);
static int8_t mac_service(uint8_t inout, char * params);
static int8_t factory_service(uint8_t inout, char * params);


#define CMD_CNT 	15

const cmd_t commands[CMD_CNT] PROGMEM = {
        {"status",      status_service},
		{"uptime",      uptime_service},
		{"time",		time_service},
		{"reset",		reset_service},
		{"ip",          myip_service},
		{"gateway",		gwip_service},
		{"netmask",     ipmask_service},
		{"dns",         dnsip_service},
        {"dhcp",        dhcp_service},
		{"ntp",         ntpip_service},
        {"ntpintv",     ntpintv_service},
		{"save",        save_config_service},
		{"mac",         mac_service},
		{"defaults",	factory_service},
};


void parse_data(char * pBuf) {

	int8_t (*_srv)(uint8_t inout, char * data);

	char * cmd_ptr;
	char * rest;
	uint8_t i=0, len;

    char *eq = strchr(pBuf, '=');
	if (eq)	{
        *eq = '\0';
        cmd_ptr = pBuf;
        rest = eq + 1;
        len = strlen(cmd_ptr);
        for(i=0;i<CMD_CNT;i++) {
            if (len && (strlen_P((PGM_P)commands[i].command) == len) && (0 == strncasecmp_P(cmd_ptr, commands[i].command, len))) {
                if( pgm_read_word(commands[i].command) ) {
                    _srv = (void *)pgm_read_word( &commands[i].callback );
                    if( _srv && ! _srv(SET_VALUE, rest) ) cdc_puts_P(PSTR("OK\r\n"));
                    else  cdc_puts_P(PSTR("ERROR\r\n"));
                }
                break;
            }
        }
	} else {
		if( 0 == pBuf[0] )  cdc_puts_P(PSTR("ERROR\r\n"));
		else {
            size_t len = strlen(pBuf);
			for(i=0;i<CMD_CNT;i++) {
				if ( len && (strlen_P((PGM_P)commands[i].command) == len) && (0 == strncasecmp_P(pBuf, commands[i].command, len))) {
					if( pgm_read_word(commands[i].command) ) {
						_srv = (void *)pgm_read_word( &commands[i].callback );
						if( _srv) _srv(READ_OR_EXECUTE,0);
					}
					break;
				}
			}
		}
	}

	if( CMD_CNT == i ) cdc_puts_P(PSTR("unknown command\r\n"));
}


// Callbacks
static int8_t status_service(uint8_t inout, char * params) {
	
	char temp[50];
    
	if (inout == READ_OR_EXECUTE) {
        snprintf_P(temp, sizeof(temp), PSTR("Time: %ld "), rtc_get_timestamp());
        cdc_puts(temp);
        uint32_t set_time = rtc_get_last_set();
        if (set_time == 0) {
            cdc_puts_P(PSTR("(never set)\r\n"));
        }
        else {
            snprintf_P(temp, sizeof(temp), PSTR("(set at %ld)\r\n"), set_time);
            cdc_puts(temp);
        }
        snprintf_P(temp, sizeof(temp), PSTR("Uptime: %ld\r\n"), get_uptime());
		cdc_puts(temp);
        {
            ctlwizchip(CW_GET_ID, (void *)temp);
            cdc_puts(temp);
            cdc_puts_P(PSTR(" netinfo\r\n"));
            wiz_NetInfo net_info;
            ctlnetwork(CN_GET_NETINFO, (void *)&net_info);
            cdc_puts_P(PSTR("    Network configuration: "));
            cdc_puts_P((net_info.dhcp == NETINFO_DHCP) ? PSTR("DHCP") : PSTR("static"));
            cdc_puts_P(PSTR("\r\n"));
            snprintf_P(temp, sizeof(temp), PSTR("    MAC: %02X:%02X:%02X:%02X:%02X:%02X\r\n"), net_info.mac[0], net_info.mac[1], net_info.mac[2], net_info.mac[3], net_info.mac[4], net_info.mac[5]);
            cdc_puts(temp);
            snprintf_P(temp, sizeof(temp), PSTR("    IP          : %d.%d.%d.%d\r\n"), net_info.ip[0], net_info.ip[1], net_info.ip[2], net_info.ip[3]);
            cdc_puts(temp);
            snprintf_P(temp, sizeof(temp), PSTR("    Subnet Mask : %d.%d.%d.%d\r\n"), net_info.sn[0], net_info.sn[1], net_info.sn[2], net_info.sn[3]);
            cdc_puts(temp);
            snprintf_P(temp, sizeof(temp), PSTR("    Gateway     : %d.%d.%d.%d\r\n"), net_info.gw[0], net_info.gw[1], net_info.gw[2], net_info.gw[3]);
            cdc_puts(temp);
            snprintf_P(temp, sizeof(temp), PSTR("    DNS         : %d.%d.%d.%d\r\n"), net_info.dns[0], net_info.dns[1], net_info.dns[2], net_info.dns[3]);
            cdc_puts(temp);
        }
		return 0;
	}
	else return -1;
}

static int8_t uptime_service(uint8_t inout, char * params) {
	
	char temp[50];
    
	if (inout == READ_OR_EXECUTE) {
		snprintf_P(temp, sizeof(temp), PSTR("%ld\r\n"), get_uptime());
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}

static int8_t time_service(uint8_t inout, char * params) {
	
	char temp[50];
    char *endptr;
    uint32_t value;
	
	if (inout == SET_VALUE) {
        if (cfg.ntp_update_interval) {
            cdc_puts_P(PSTR("Setting time impossible when NTP updates are active. Set ntpintv to 0 first.\r\n"));
            return -1;
        }
        value = strtol(params, &endptr, 10);
        if (*endptr != '\0') {
            return -1;
        }
        rtc_set_timestamp(value);
    }
    
    snprintf_P(temp, sizeof(temp), PSTR("%lu\r\n"), rtc_get_timestamp());
    cdc_puts(temp);
    return 0;
}


static int8_t reset_service(uint8_t inout, char * params) {
	if (inout == READ_OR_EXECUTE) {
		wdt_enable(WDTO_15MS);
		while(1);
	}
	else return -1;
}



static int8_t myip_service(uint8_t inout, char * params) {

	char temp[50];
    
	if (inout == SET_VALUE) {
        if (!(parse_ip(params, cfg.g_net_info.ip))) {
            cdc_puts_P(PSTR("Invalid IP address\r\n"));
            return -1;
        }
    }

    snprintf_P(temp, sizeof(temp), PSTR("%i.%i.%i.%i\r\n"), cfg.g_net_info.ip[0], cfg.g_net_info.ip[1], cfg.g_net_info.ip[2], cfg.g_net_info.ip[3]);
    cdc_puts(temp);
    return 0;
}


static int8_t gwip_service(uint8_t inout, char * params) {
	
	char temp[50];
    
	if (inout == SET_VALUE) {
        if (!(parse_ip(params, cfg.g_net_info.gw))) {
            cdc_puts_P(PSTR("Invalid IP address\r\n"));
            return -1;
        }
    }

    snprintf_P(temp, sizeof(temp), PSTR("%i.%i.%i.%i\r\n"), cfg.g_net_info.gw[0], cfg.g_net_info.gw[1], cfg.g_net_info.gw[2], cfg.g_net_info.gw[3]);
    cdc_puts(temp);
    return 0;
}


static int8_t ipmask_service(uint8_t inout, char * params) {
	
	char temp[50];
    
	if (inout == SET_VALUE) {
        if (!(parse_ip(params, cfg.g_net_info.sn))) {
            cdc_puts_P(PSTR("Invalid IP address\r\n"));
            return -1;
        }
    }
		
    snprintf_P(temp, sizeof(temp), PSTR("%i.%i.%i.%i\r\n"), cfg.g_net_info.sn[0], cfg.g_net_info.sn[1], cfg.g_net_info.sn[2], cfg.g_net_info.sn[3]);
    cdc_puts(temp);
    return 0;
}


static int8_t dnsip_service(uint8_t inout, char * params) {
	
	char temp[50];
	
	if (inout == SET_VALUE) {
        if (!(parse_ip(params, cfg.g_net_info.dns))) {
            cdc_puts_P(PSTR("Invalid IP address\r\n"));
            return -1;
        }
    }
    
    snprintf_P(temp, sizeof(temp), PSTR("%i.%i.%i.%i\r\n"), cfg.g_net_info.dns[0], cfg.g_net_info.dns[1], cfg.g_net_info.dns[2], cfg.g_net_info.dns[3]);
    cdc_puts(temp);
    return 0;
}

static int8_t dhcp_service(uint8_t inout, char * params) {
	
	char *endptr;
    uint8_t value;
	
	if (inout == SET_VALUE) {
        if (strcmp(params, "true") == 0) {
            cfg.g_net_info.dhcp = NETINFO_DHCP;
        }
        else if (strcmp(params, "false") == 0) {
            cfg.g_net_info.dhcp = NETINFO_STATIC;
        }
        else {
            value = strtol(params, &endptr, 10);
            if (*endptr != '\0') {
                return -1;
            }
            else if (value == 0) {
                cfg.g_net_info.dhcp = NETINFO_STATIC;
            }
            else {
                cfg.g_net_info.dhcp = NETINFO_DHCP;
            }
        }
    }
    
    cdc_puts_P((cfg.g_net_info.dhcp ==  NETINFO_DHCP) ? PSTR("true") : PSTR("false"));
    cdc_puts_P(PSTR("\r\n"));
    return 0;
}

static int8_t ntpip_service(uint8_t inout, char * params) {
	char temp[50];
    
	if (inout == SET_VALUE) {
        if (!(parse_ip(params, cfg.ntpip))) {
            cdc_puts_P(PSTR("Invalid IP address\r\n"));
            return -1;
        }
    }

    snprintf_P(temp, sizeof(temp), PSTR("%i.%i.%i.%i\r\n"), cfg.ntpip[0], cfg.ntpip[1], cfg.ntpip[2], cfg.ntpip[3]);
    cdc_puts(temp);
    return 0;
}

static int8_t ntpintv_service(uint8_t inout, char * params) {
	if (inout == SET_VALUE) {
		if (!params) return -1;
        char *endptr;
		uint32_t value = strtol(params, &endptr, 10);
        if (*endptr != '\0') {
            return -1;
        }
        cfg.ntp_update_interval = value;
	}
    
    char temp[50];
    snprintf_P(temp, sizeof(temp), PSTR("%u\r\n"), cfg.ntp_update_interval);
	cdc_puts(temp);
	return 0;
}

static int8_t save_config_service(uint8_t inout, char * params) {
	if (inout == READ_OR_EXECUTE) {
		copy_ram_to_eem();
		cdc_puts_P(PSTR("config saved\r\n"));
		return 0;
	}
	else return -1;
}


static int8_t mac_service(uint8_t inout, char * params) {
	
	char temp[50];
	
	if (inout == READ_OR_EXECUTE) {
		snprintf_P(temp, sizeof(temp), PSTR("%.2X:%.2X:%.2X:%.2X:%.2X:%.2X\r\n"), cfg.g_net_info.mac[0], cfg.g_net_info.mac[1], cfg.g_net_info.mac[2], cfg.g_net_info.mac[3], cfg.g_net_info.mac[4], cfg.g_net_info.mac[5]);
		cdc_puts(temp);
		return 0;
	}
	else return -1;
}


static int8_t factory_service(uint8_t inout, char * params) {
	
	if (inout == READ_OR_EXECUTE) {
		load_defaults();
		wdt_enable(WDTO_15MS);
		while(1);
	}
	
	return -1;
}
