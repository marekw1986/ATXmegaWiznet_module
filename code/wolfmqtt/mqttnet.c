/*
 * mqttnet.c
 *
 * wolfMQTT network callbacks (MqttNet) on top of the WIZnet ioLibrary
 * socket API (W5100). Fully non-blocking: every callback returns
 * immediately, with MQTT_CODE_CONTINUE when the operation is still in
 * progress. Requires WOLFMQTT_NONBLOCK (see options.h).
 */

#include <stdint.h>
#include <string.h>
#include "../wiznet/Ethernet/socket.h"
#include "../time/my_time.h"
#include "options.h"
#include "mqtt_types.h"
#include "mqtt_client.h"
#include "mqttnet.h"

#define LOCAL_PORT_MIN  49152u   /* IANA ephemeral range 49152..65535 */

typedef struct {
    uint8_t  sn;            /* W5100 socket number */
    uint8_t  connecting;    /* 1 while a TCP connect is in flight */
    uint16_t local_port;    /* last used local port */
    uint32_t start_ms;      /* connect start time */
} W5100NetCtx;

static W5100NetCtx net_ctx;

static int NetConnect(void *context, const char* host, word16 port, int timeout_ms);
static int NetRead(void *context, byte* buf, int buf_len, int timeout_ms);
static int NetWrite(void *context, const byte* buf, int buf_len, int timeout_ms);
static int NetDisconnect(void *context);
static uint8_t ip_str_to_bytes(const char* str, uint8_t* ip);

int MqttClientNetInit(MqttNet* net) {
    if (net == NULL) {
        return MQTT_CODE_ERROR_BAD_ARG;
    }
    memset(net, 0x00, sizeof(MqttNet));
    memset(&net_ctx, 0x00, sizeof(net_ctx));
    net_ctx.sn = MQTT_NET_SOCKET;
    net->context = &net_ctx;
    net->connect = NetConnect;
    net->read = NetRead;
    net->write = NetWrite;
    net->disconnect = NetDisconnect;
    return MQTT_CODE_SUCCESS;
}

/* Pick a new local port for every connection, so the broker never sees a
 * reused 4-tuple from a previous (possibly half-open) session. */
static uint16_t next_local_port(W5100NetCtx *ctx) {
    if (ctx->local_port < LOCAL_PORT_MIN) {
        /* first use after boot: seed from uptime */
        ctx->local_port = LOCAL_PORT_MIN + (uint16_t)(millis() & 0x3FFF);
    } else if (ctx->local_port == 0xFFFF) {
        ctx->local_port = LOCAL_PORT_MIN;
    } else {
        ctx->local_port++;
    }
    return ctx->local_port;
}

static void net_abort(W5100NetCtx *ctx) {
    close(ctx->sn);
    ctx->connecting = 0;
}

static int NetConnect(void *context, const char* host, word16 port, int timeout_ms) {
    W5100NetCtx *ctx = (W5100NetCtx*)context;
    uint8_t sr;

    if (!ctx->connecting) {
        uint8_t ip[4];

        if (host == NULL || !ip_str_to_bytes(host, ip)) {
            return MQTT_CODE_ERROR_BAD_ARG;
        }
        if (socket(ctx->sn, Sn_MR_TCP, next_local_port(ctx), SF_IO_NONBLOCK) != (int8_t)ctx->sn) {
            return MQTT_CODE_ERROR_NETWORK;
        }
        /* Non-blocking: issues CONNECT and returns SOCK_BUSY immediately */
        if (connect(ctx->sn, ip, port) < 0) {
            net_abort(ctx);
            return MQTT_CODE_ERROR_NETWORK;
        }
        ctx->connecting = 1;
        ctx->start_ms = millis();
        return MQTT_CODE_CONTINUE;
    }

    sr = getSn_SR(ctx->sn);
    if (sr == SOCK_ESTABLISHED) {
        ctx->connecting = 0;
        return MQTT_CODE_SUCCESS;
    }
    if (getSn_IR(ctx->sn) & Sn_IR_TIMEOUT) {
        /* W5100 gave up retransmitting SYN (ARP or TCP timeout) */
        setSn_IR(ctx->sn, Sn_IR_TIMEOUT);
        net_abort(ctx);
        return MQTT_CODE_ERROR_TIMEOUT;
    }
    if (sr == SOCK_CLOSED) {
        /* refused (RST) */
        net_abort(ctx);
        return MQTT_CODE_ERROR_NETWORK;
    }
    if (timeout_ms > 0 && (uint32_t)(millis() - ctx->start_ms) > (uint32_t)timeout_ms) {
        net_abort(ctx);
        return MQTT_CODE_ERROR_TIMEOUT;
    }
    return MQTT_CODE_CONTINUE;
}

static int NetRead(void *context, byte* buf, int buf_len, int timeout_ms) {
    W5100NetCtx *ctx = (W5100NetCtx*)context;
    uint8_t sr = getSn_SR(ctx->sn);
    uint16_t avail;
    int32_t rc;

    (void)timeout_ms;   /* timeouts are handled by the caller's state machine */

    if (sr != SOCK_ESTABLISHED && sr != SOCK_CLOSE_WAIT) {
        return MQTT_CODE_ERROR_NETWORK;
    }
    avail = getSn_RX_RSR(ctx->sn);
    if (avail == 0) {
        /* CLOSE_WAIT with nothing left to read: peer closed the connection */
        return (sr == SOCK_CLOSE_WAIT) ? MQTT_CODE_ERROR_NETWORK : MQTT_CODE_CONTINUE;
    }
    if (buf_len > (int)avail) {
        buf_len = avail;
    }
    rc = recv(ctx->sn, buf, (uint16_t)buf_len);
    if (rc > 0) {
        return (int)rc;
    }
    if (rc == SOCK_BUSY) {
        return MQTT_CODE_CONTINUE;
    }
    return MQTT_CODE_ERROR_NETWORK;    /* recv() already closed the socket */
}

static int NetWrite(void *context, const byte* buf, int buf_len, int timeout_ms) {
    W5100NetCtx *ctx = (W5100NetCtx*)context;
    uint8_t sr = getSn_SR(ctx->sn);
    uint16_t free_sz;
    int32_t rc;

    (void)timeout_ms;

    if (sr != SOCK_ESTABLISHED && sr != SOCK_CLOSE_WAIT) {
        return MQTT_CODE_ERROR_NETWORK;
    }
    /* send() in non-blocking mode refuses (SOCK_BUSY) a chunk larger than the
     * free TX space; write what fits, wolfMQTT will call again for the rest. */
    free_sz = getSn_TX_FSR(ctx->sn);
    if (free_sz == 0) {
        return MQTT_CODE_CONTINUE;
    }
    if (buf_len > (int)free_sz) {
        buf_len = free_sz;
    }
    rc = send(ctx->sn, (uint8_t*)buf, (uint16_t)buf_len);
    if (rc > 0) {
        return (int)rc;
    }
    if (rc == SOCK_BUSY) {
        return MQTT_CODE_CONTINUE;      /* previous SEND not acknowledged yet */
    }
    return MQTT_CODE_ERROR_NETWORK;
}

static int NetDisconnect(void *context) {
    W5100NetCtx *ctx = (W5100NetCtx*)context;

    /* Non-blocking: DISCON (FIN) is issued, then the socket is released.
     * The MQTT DISCONNECT packet, if any, has already been sent. */
    if (getSn_SR(ctx->sn) == SOCK_ESTABLISHED) {
        disconnect(ctx->sn);
    }
    net_abort(ctx);
    return MQTT_CODE_SUCCESS;
}

/* Parse dotted-quad "a.b.c.d". Returns 1 on success. No DNS. */
static uint8_t ip_str_to_bytes(const char* str, uint8_t* ip)
{
    uint8_t i = 0;
    uint8_t digits = 0;
    uint16_t val = 0;

    while (*str) {
        if (*str >= '0' && *str <= '9') {
            val = val * 10 + (uint16_t)(*str - '0');
            if (val > 255 || ++digits > 3) {
                return 0;
            }
        } else if (*str == '.') {
            if (i >= 3 || digits == 0) {
                return 0;
            }
            ip[i++] = (uint8_t)val;
            val = 0;
            digits = 0;
        } else {
            return 0;
        }
        str++;
    }

    if (i != 3 || digits == 0) {
        return 0;
    }
    ip[i] = (uint8_t)val;
    return 1;
}
