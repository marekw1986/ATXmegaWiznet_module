/*
    sntp.c

    Created on: 2014. 12. 15.
        Author: Administrator
*/


#include <string.h>
#include <stdio.h> //TEMP

#include "sntp.h"
#include "socket.h"
#include "../time/my_time.h"

#define _SNTP_DEBUG_

#define NTP_RETRY_INTERVAL_MS   2000UL   // real wait between resends
#define NTP_MAX_RETRIES         8        // give up after N resends

ntpformat NTPformat;
datetime Nowdatetime;
uint8_t ntpmessage[48];
uint8_t *data_buf;
uint8_t NTP_SOCKET;
uint16_t ntp_retry_cnt = 0; //counting the ntp retry number
static uint32_t ntp_next_retry_ms = 0;

void get_seconds_from_ntp_server(uint8_t *buf, uint16_t idx) {
    tstamp seconds = 0;
    uint8_t i = 0;
    for (i = 0; i < 4; i++) {
        seconds = (seconds << 8) | buf[idx + i];
    }
    // NTP timestamp is already UTC ? no offset applied, RTC runs in UTC.
    calcdatetime(seconds);
}

void SNTP_init(uint8_t s, uint8_t *ntp_server, uint8_t *buf) {
    NTP_SOCKET = s;

    NTPformat.dstaddr[0] = ntp_server[0];
    NTPformat.dstaddr[1] = ntp_server[1];
    NTPformat.dstaddr[2] = ntp_server[2];
    NTPformat.dstaddr[3] = ntp_server[3];

    data_buf = buf;

    uint8_t Flag;
    NTPformat.leap = 0;           /* leap indicator */
    NTPformat.version = 4;        /* version number */
    NTPformat.mode = 3;           /* mode */
    NTPformat.stratum = 0;        /* stratum */
    NTPformat.poll = 0;           /* poll interval */
    NTPformat.precision = 0;      /* precision */
    NTPformat.rootdelay = 0;      /* root delay */
    NTPformat.rootdisp = 0;       /* root dispersion */
    NTPformat.refid = 0;          /* reference ID */
    NTPformat.reftime = 0;        /* reference time */
    NTPformat.org = 0;            /* origin timestamp */
    NTPformat.rec = 0;            /* receive timestamp */
    NTPformat.xmt = 1;            /* transmit timestamp */

    Flag = (NTPformat.leap << 6) + (NTPformat.version << 3) + NTPformat.mode; //one byte Flag
    memcpy(ntpmessage, (void const*)(&Flag), 1);
}

// Return value:
//   1  - success, *time populated
//   0  - still pending, call again
//  -1  - exhausted NTP_MAX_RETRIES with no reply, socket closed, give up
int8_t SNTP_run(datetime *time) {
    uint16_t RSR_len;
    uint32_t destip = 0;
    uint16_t destport;
    uint16_t startindex = 40;
    uint8_t addr_len;

    switch (getSn_SR(NTP_SOCKET)) {
    case SOCK_UDP:
        if ((RSR_len = getSn_RX_RSR(NTP_SOCKET)) > 0) {
            if (RSR_len > MAX_SNTP_BUF_SIZE) {
                RSR_len = MAX_SNTP_BUF_SIZE;
            }
#if ((_WIZCHIP_ == 6100) || (_WIZCHIP_ == 6300))
            recvfrom(NTP_SOCKET, data_buf, RSR_len, (uint8_t *)&destip, &destport, &addr_len);
#else
            recvfrom(NTP_SOCKET, data_buf, RSR_len, (uint8_t *)&destip, &destport);
#endif
            get_seconds_from_ntp_server(data_buf, startindex);
            time->yy = Nowdatetime.yy;
            time->mo = Nowdatetime.mo;
            time->dd = Nowdatetime.dd;
            time->hh = Nowdatetime.hh;
            time->mm = Nowdatetime.mm;
            time->ss = Nowdatetime.ss;

            ntp_retry_cnt = 0;
            close(NTP_SOCKET);
            return 1;
        }

        if (ntp_retry_cnt == 0) {                       // first send, immediate
#if ((_WIZCHIP_ == 6100) || (_WIZCHIP_ == 6300))
            sendto(NTP_SOCKET, ntpmessage, sizeof(ntpmessage), NTPformat.dstaddr, ntp_port, 4);
#else
            sendto(NTP_SOCKET, ntpmessage, sizeof(ntpmessage), NTPformat.dstaddr, ntp_port);
#endif
            ntp_retry_cnt++;
            ntp_next_retry_ms = millis() + NTP_RETRY_INTERVAL_MS;
        } else if (ntp_retry_cnt < NTP_MAX_RETRIES) {
            if ((int32_t)(millis() - ntp_next_retry_ms) >= 0) {   // real elapsed-time gate
#if ((_WIZCHIP_ == 6100) || (_WIZCHIP_ == 6300))
                sendto(NTP_SOCKET, ntpmessage, sizeof(ntpmessage), NTPformat.dstaddr, ntp_port, 4);
#else
                sendto(NTP_SOCKET, ntpmessage, sizeof(ntpmessage), NTPformat.dstaddr, ntp_port);
#endif
#ifdef _SNTP_DEBUG_
                printf("ntp retry: %u\r\n", ntp_retry_cnt);
#endif
                ntp_retry_cnt++;
                ntp_next_retry_ms = millis() + NTP_RETRY_INTERVAL_MS;
            }
        } else {                                          // exhausted real retries
            ntp_retry_cnt = 0;
#ifdef _SNTP_DEBUG_
            printf("ntp retry failed!\r\n");
#endif
            close(NTP_SOCKET);
            return -1;    // distinct from 0 (pending) ? caller can tell "gave up" from "still waiting"
        }
        break;
    case SOCK_CLOSED:
        socket(NTP_SOCKET, Sn_MR_UDP, ntp_port, 0);
        break;
    }
    return 0;
}

void calcdatetime(tstamp seconds) {
    uint8_t yf = 0;
    uint8_t leap;
    tstamp n = 0, d = 0, total_d = 0, rz = 0;
    uint16_t y = 0, r = 0, yr = 0;
    signed long long yd = 0;

    n = seconds;
    total_d = seconds / (SECS_PERDAY);
    d = 0;
    uint32_t p_year_total_sec = SECS_PERDAY * 365;
    uint32_t r_year_total_sec = SECS_PERDAY * 366;

    while (1) {
        leap = 0;
        if (((EPOCH + r) % 400 == 0) ||
                (((EPOCH + r) % 100 != 0) && ((EPOCH + r) % 4 == 0))) {
            leap = 1;
        }

        if (leap) {
            if (n < r_year_total_sec) {
                break;
            }
            n -= r_year_total_sec;
            d += 366;
        } else {
            if (n < p_year_total_sec) {
                break;
            }
            n -= p_year_total_sec;
            d += 365;
        }

        r++;
        y++;
    }

    y += EPOCH;

    Nowdatetime.yy = y;

    yd = 0;
    yd = total_d - d;

    yf = 1;
    while (yd >= 28) {

        if (yf == 1 || yf == 3 || yf == 5 || yf == 7 || yf == 8 || yf == 10 || yf == 12) {
            yd -= 31;
            if (yd < 0) {
                break;
            }
            rz += 31;
        }

        if (yf == 2) {
            if (y % 400 == 0 || (y % 100 != 0 && y % 4 == 0)) {
                yd -= 29;
                if (yd < 0) {
                    break;
                }
                rz += 29;
            } else {
                yd -= 28;
                if (yd < 0) {
                    break;
                }
                rz += 28;
            }
        }
        if (yf == 4 || yf == 6 || yf == 9 || yf == 11) {
            yd -= 30;
            if (yd < 0) {
                break;
            }
            rz += 30;
        }
        yf += 1;

    }
    Nowdatetime.mo = yf;
    yr = total_d - d - rz;

    yr += 1;

    Nowdatetime.dd = yr;

    //calculation for time
    seconds = seconds % SECS_PERDAY;
    Nowdatetime.hh = seconds / 3600;
    Nowdatetime.mm = (seconds % 3600) / 60;
    Nowdatetime.ss = (seconds % 3600) % 60;

}

tstamp changedatetime_to_seconds(void) {
    tstamp seconds = 0;
    uint32_t total_day = 0;
    uint16_t i = 0, run_year_cnt = 0, l = 0;

    l = Nowdatetime.yy;//low


    for (i = EPOCH; i < l; i++) {
        if ((i % 400 == 0) || ((i % 100 != 0) && (i % 4 == 0))) {
            run_year_cnt += 1;
        }
    }

    total_day = (l - EPOCH - run_year_cnt) * 365 + run_year_cnt * 366;

    for (i = 1; i <= Nowdatetime.mo; i++) {
        if (i == 5 || i == 7 || i == 10 || i == 12) {
            total_day += 30;
        }
        if (i == 3) {
            if ((l % 400) == 0 || ((l % 100) != 0 && (l % 4) == 0)) {
                total_day += 29;
            } else {
                total_day += 28;
            }
        }
        if (i == 2 || i == 4 || i == 6 || i == 8 || i == 9 || i == 11) {
            total_day += 31;
        }
    }

    seconds = (total_day + Nowdatetime.dd - 1) * 24 * 3600;
    seconds += Nowdatetime.ss;//seconds
    seconds += Nowdatetime.mm * 60; //minute
    seconds += Nowdatetime.hh * 3600; //hour

    return seconds;
}

void SNTP_abort(void) {
    close(NTP_SOCKET);
    ntp_retry_cnt = 0;
}