/*
 * common.h
 *
 * Created: 2014-07-07 11:20:01
 *  Author: Marek
 */ 


#ifndef COMMON_H_
#define COMMON_H_

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/eeprom.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "../wiznet/Ethernet/wizchip_conf.h"

typedef struct {
    wiz_NetInfo g_net_info;
    char ntpaddr[51];
	uint16_t ntp_update_interval;
	uint8_t dht_update_interval;
	uint16_t log_interval;
} cfg_t;

extern uint8_t mymac[6];
extern uint8_t myip[4];
extern uint8_t ipmask[4];
extern uint8_t gwip[4];


extern cfg_t cfg;

//extern cfg_t eeprom_cfg EEMEM;

extern const cfg_t pgm_cfg PROGMEM;


uint8_t parse_mac(char *src, uint8_t dst[]);
uint8_t parse_ip(char *src, uint8_t dst[]);
void check_and_load_defaults( void );
void copy_eem_to_ram( void );
void copy_ram_to_eem( void );
void copy_pgm_to_ram( void );
void load_defaults( void );
uint8_t mac_is_null (uint8_t *mac);
uint8_t is_printable(char c);

#endif /* COMMON_H_ */