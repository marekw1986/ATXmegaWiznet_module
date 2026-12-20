#ifndef MQTT_NET_H
#define MQTT_NET_H

#include "mqtt_socket.h"

#ifdef	__cplusplus
extern "C" {
#endif

/* W5100 socket used for the MQTT TCP connection (0..3; DHCP=1, SNTP=2) */
#ifndef MQTT_NET_SOCKET
#define MQTT_NET_SOCKET 0
#endif

int MqttClientNetInit(MqttNet* net);

#ifdef	__cplusplus
}
#endif

#endif // MQTT_NET_H
