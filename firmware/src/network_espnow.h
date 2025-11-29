#ifndef NETWORK_ESPNOW_H
#define NETWORK_ESPNOW_H

#include "ESP32_NOW.h"
#include "WiFi.h"
#include <esp_mac.h>
#include <vector>

// ----------------------- VARIABLES GLOBALES -----------------------
extern uint8_t channel_number;
extern int intervalVibration;
extern bool flag_start;

// ----------------------- STRUCTS -----------------------
typedef struct
{
    int encoder1 = 0;
    int encoder2 = 0;
} __attribute__((packed)) esp_now_encoder_data_t;

extern esp_now_encoder_data_t encoder_msg;

// ----------------------- CLASSE ESP_NOW PEER -----------------------
class ESP_NOW_Peer_Class : public ESP_NOW_Peer {
public:
    ESP_NOW_Peer_Class(const uint8_t *mac_addr, uint8_t channel, wifi_interface_t iface, const uint8_t *lmk);

    ~ESP_NOW_Peer_Class() {}

    bool add_peer();

    void onReceive(const uint8_t *data, size_t len, bool broadcast);
};

// ----------------------- GLOBALS -----------------------
extern std::vector<ESP_NOW_Peer_Class> masters;

// ----------------------- CALLBACK -----------------------
void register_new_master(const esp_now_recv_info_t *info, const uint8_t *data, int len, void *arg);

// ----------------------- INIT -----------------------
void initESPNOW();

#endif // NETWORK_ESPNOW_H