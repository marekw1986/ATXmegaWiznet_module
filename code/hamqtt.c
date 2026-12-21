#include <stdio.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "hamqtt.h"
#include "time/my_time.h"
#include "wiznet/Ethernet/W5100/w5100.h"
#include "wolfmqtt/mqttnet.h"
#include "wolfmqtt/mqtt_client.h"

#define MQTT_BROKER_HOST      "192.168.1.61"   /* dotted IPv4 only, no DNS */
#define MQTT_BROKER_PORT      1883
#define MQTT_CLIENT_ID        "ATxmegaClient"
#define MQTT_TOPIC            "test/topic"
#define MQTT_MESSAGE          "Hello from ATxmega!"
#define MQTT_KEEP_ALIVE_S     30
#define MQTT_CMD_TIMEOUT_MS   5000UL    /* max time for one connect/sub/pub/ping */
#define MQTT_RECONNECT_MS     5000UL    /* back-off after a failure */

#define MQTT_TX_BUF_SIZE      512       /* larger publishes are sent in chunks */
#define MQTT_RX_BUF_SIZE      512       /* larger payloads reach mqtt_message_cb in chunks */

typedef enum {
    MQTT_IDLE,
    MQTT_NET_CONNECT,
    MQTT_CONNECT_TO_BROKER,
    MQTT_SUBSCRIBE,
    MQTT_PUBLISH_DISCOVERY,
    MQTT_HANDLE_CONNECTION,
    MQTT_PING
} state_t;

static state_t state = MQTT_IDLE;
static uint32_t state_timer = 0;     /* entry time of the current state */
static uint32_t last_tx = 0;         /* last time we sent something (keep-alive) */

static MqttClient client;
static MqttNet net;
static uint8_t mqtt_sendbuf[MQTT_TX_BUF_SIZE];
static uint8_t mqtt_recvbuf[MQTT_RX_BUF_SIZE];

/* In non-blocking mode wolfMQTT keeps the progress of a command inside its
 * object, so these must live across mqtt_handle() calls (not on the stack)
 * and be cleared only when a new command starts. */
static union {
    MqttConnect   connect;
    MqttSubscribe subscribe;
    MqttPublish   publish;
    MqttPing      ping;
} op;
static MqttTopic sub_topics[1];

static int mqtt_message_cb(MqttClient *cl, MqttMessage *msg, byte msg_new, byte msg_done);

/* Debug tracing: print every state change, and around the first call made
 * in each state, so a hang/crash inside a wolfMQTT call is visible.
 * Set to 0 to silence. */
#define MQTT_TRACE 1
#if MQTT_TRACE
static uint8_t trace_first = 0;    /* 1 = first call in this state not traced yet */
#endif

static void enter_state(state_t s) {
#if MQTT_TRACE
    printf_P(PSTR("MQTT state %u -> %u @%lu\r\n"), (unsigned)state, (unsigned)s, millis());
    trace_first = 1;
#endif
    state = s;
    state_timer = millis();
    memset(&op, 0, sizeof(op));
}

static void mqtt_client_reset(void) {
    MqttClientNetInit(&net);
    MqttClient_Init(&client, &net, mqtt_message_cb,
                    mqtt_sendbuf, sizeof(mqtt_sendbuf),
                    mqtt_recvbuf, sizeof(mqtt_recvbuf),
                    MQTT_CMD_TIMEOUT_MS);
}

/* Drop the connection and schedule a reconnect after MQTT_RECONNECT_MS. */
static void mqtt_fail(PGM_P what, int rc) {
    printf_P(PSTR("MQTT %S failed: %d\r\n"), what, rc);
    MqttClient_NetDisconnect(&client);
    mqtt_client_reset();               /* clear any half-finished read/write state */
    enter_state(MQTT_IDLE);
}

static uint8_t network_ready(void) {
    uint8_t ip[4];
    getSIPR(ip);
    return (ip[0] | ip[1] | ip[2] | ip[3]) != 0;
}

static uint8_t op_timed_out(void) {
    return (uint32_t)(millis() - state_timer) > MQTT_CMD_TIMEOUT_MS;
}

void mqtt_init(void) {
    mqtt_client_reset();
    enter_state(MQTT_IDLE);
    state_timer = millis() - MQTT_RECONNECT_MS;   /* first attempt without delay */
}

void mqtt_handle(void) {
    int rc = MQTT_CODE_CONTINUE;
#if MQTT_TRACE
    uint8_t traced = (trace_first && state != MQTT_IDLE);
    if (traced) {
        trace_first = 0;
        printf_P(PSTR("MQTT st %u: call...\r\n"), (unsigned)state);
    }
#endif

    switch (state) {
        case MQTT_IDLE:
            if ((uint32_t)(millis() - state_timer) > MQTT_RECONNECT_MS && network_ready()) {
                enter_state(MQTT_NET_CONNECT);
            }
        break;

        case MQTT_NET_CONNECT:
            rc = MqttClient_NetConnect(&client, MQTT_BROKER_HOST, MQTT_BROKER_PORT,
                                       MQTT_CMD_TIMEOUT_MS, 0, NULL);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            if (rc == MQTT_CODE_CONTINUE) {
                break;
            }
            if (rc != MQTT_CODE_SUCCESS) {
                mqtt_fail(PSTR("TCP connect"), rc);
                break;
            }
            enter_state(MQTT_CONNECT_TO_BROKER);
        break;

        case MQTT_CONNECT_TO_BROKER:
            if (op.connect.client_id == NULL) {     /* first call for this command */
                op.connect.client_id = MQTT_CLIENT_ID;
                op.connect.clean_session = 1;
                op.connect.keep_alive_sec = MQTT_KEEP_ALIVE_S;
            }
            rc = MqttClient_Connect(&client, &op.connect);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            if (rc == MQTT_CODE_CONTINUE) {
                if (op_timed_out()) mqtt_fail(PSTR("CONNECT timeout"), rc);
                break;
            }
            if (rc != MQTT_CODE_SUCCESS || op.connect.ack.return_code != MQTT_CONNECT_ACK_CODE_ACCEPTED) {
                mqtt_fail(PSTR("CONNECT"), (rc != MQTT_CODE_SUCCESS) ? rc : op.connect.ack.return_code);
                break;
            }
            printf_P(PSTR("MQTT connected\r\n"));
            last_tx = millis();
            enter_state(MQTT_SUBSCRIBE);
        break;

        case MQTT_SUBSCRIBE:
            if (op.subscribe.topics == NULL) {
                sub_topics[0].topic_filter = MQTT_TOPIC;
                sub_topics[0].qos = MQTT_QOS_0;
                op.subscribe.packet_id = 1;
                op.subscribe.topic_count = 1;
                op.subscribe.topics = sub_topics;
            }
            rc = MqttClient_Subscribe(&client, &op.subscribe);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            if (rc == MQTT_CODE_CONTINUE) {
                if (op_timed_out()) mqtt_fail(PSTR("SUBSCRIBE timeout"), rc);
                break;
            }
            if (rc != MQTT_CODE_SUCCESS) {
                mqtt_fail(PSTR("SUBSCRIBE"), rc);
                break;
            }
            last_tx = millis();
            enter_state(MQTT_PUBLISH_DISCOVERY);
        break;

        case MQTT_PUBLISH_DISCOVERY:
            if (op.publish.topic_name == NULL) {
                op.publish.topic_name = MQTT_TOPIC;
                op.publish.qos = MQTT_QOS_0;
                op.publish.buffer = (byte*)MQTT_MESSAGE;
                op.publish.total_len = sizeof(MQTT_MESSAGE) - 1;
            }
            rc = MqttClient_Publish(&client, &op.publish);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            /* PUB_CONTINUE: payload larger than TX buffer, next chunk pending */
            if (rc == MQTT_CODE_CONTINUE || rc == MQTT_CODE_PUB_CONTINUE) {
                if (op_timed_out()) mqtt_fail(PSTR("PUBLISH timeout"), rc);
                break;
            }
            if (rc != MQTT_CODE_SUCCESS) {
                mqtt_fail(PSTR("PUBLISH"), rc);
                break;
            }
            last_tx = millis();
            enter_state(MQTT_HANDLE_CONNECTION);
        break;

        case MQTT_HANDLE_CONNECTION:
            rc = MqttClient_WaitMessage(&client, 0);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            if (rc != MQTT_CODE_SUCCESS && rc != MQTT_CODE_CONTINUE) {
                mqtt_fail(PSTR("connection"), rc);
                break;
            }
            /* Keep-alive: ping at half the interval, but never in the middle
             * of receiving a packet. */
            if ((uint32_t)(millis() - last_tx) > (MQTT_KEEP_ALIVE_S * 1000UL / 2)
                    && !MqttClient_IsMessageActive(&client, NULL)) {
                enter_state(MQTT_PING);
            }
        break;

        case MQTT_PING:
            rc = MqttClient_Ping_ex(&client, &op.ping);
#if MQTT_TRACE
            if (traced) printf_P(PSTR("MQTT st %u: rc=%d\r\n"), (unsigned)state, rc);
#endif
            if (rc == MQTT_CODE_CONTINUE) {
                if (op_timed_out()) mqtt_fail(PSTR("PING timeout"), rc);
                break;
            }
            if (rc != MQTT_CODE_SUCCESS) {
                mqtt_fail(PSTR("PING"), rc);
                break;
            }
            last_tx = millis();
            enter_state(MQTT_HANDLE_CONNECTION);
        break;

        default:
            enter_state(MQTT_IDLE);
        break;
    }
}

/* Incoming PUBLISH. Payloads larger than the RX buffer arrive in several
 * calls: msg_new marks the first chunk, msg_done the last one. */
static int mqtt_message_cb(MqttClient *cl, MqttMessage *msg, byte msg_new, byte msg_done) {
    (void)cl;
    if (msg_new) {
        printf_P(PSTR("MQTT rx [%.*s] (%lu B): "),
                 (int)msg->topic_name_len, msg->topic_name, (unsigned long)msg->total_len);
    }
    printf_P(PSTR("%.*s"), (int)msg->buffer_len, (const char*)msg->buffer);
    if (msg_done) {
        printf_P(PSTR("\r\n"));
    }
    return MQTT_CODE_SUCCESS;
}
