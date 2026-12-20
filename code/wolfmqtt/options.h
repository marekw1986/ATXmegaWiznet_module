/* options.h.in
 *
 * Copyright (C) 2006-2025 wolfSSL Inc.
 *
 * This file is part of wolfMQTT.
 *
 * wolfMQTT is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfMQTT is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1335, USA
 */

/* Project configuration for wolfMQTT on ATxmega + W5100.
 * Included unconditionally from mqtt_types.h (local patch). */

#ifndef WOLFMQTT_OPTIONS_H
#define WOLFMQTT_OPTIONS_H

/* =============================
 * Platform / OS
 * ============================= */
#define WOLFMQTT_NO_STDIO
#define WOLFMQTT_NO_FILESYSTEM
#define WOLFMQTT_NO_POSIX

/* =============================
 * Networking
 * ============================= */
#define WOLFMQTT_NONBLOCK

/* mqtt_socket.c compares net callback results against EWOULDBLOCK/EAGAIN;
 * avr-libc has neither. Use a value no MqttNet callback ever returns
 * (-11 would collide with MQTT_CODE_ERROR_PROPERTY). */
#ifndef EAGAIN
    #define EAGAIN        (-1011)
#endif
#ifndef EWOULDBLOCK
    #define EWOULDBLOCK   EAGAIN
#endif

/* =============================
 * Features (keep minimal)
 * ============================= */
#define WOLFMQTT_ENABLE_CLIENT

/* Not used: MQTT-SN, MQTT v5, TLS, debug output, multithreading */
#undef  WOLFMQTT_SN
#undef  WOLFMQTT_V5
#undef  ENABLE_MQTT_TLS
#undef  WOLFMQTT_DEBUG_CLIENT
#undef  WOLFMQTT_DEBUG_SOCKET
#undef  WOLFMQTT_MULTITHREAD

/* Timeouts are enforced by the application state machine (hamqtt.c),
 * the MqttNet callbacks never block. */

/* =============================
 * Data types (important for AVR)
 * ============================= */
#include <stdint.h>
#define WOLFMQTT_CUSTOM_TYPES
typedef uint8_t  byte;
typedef uint16_t word16;
typedef uint32_t word32;


#ifdef __cplusplus
extern "C" {
#endif


#ifdef __cplusplus
}
#endif


#endif /* WOLFMQTT_OPTIONS_H */
