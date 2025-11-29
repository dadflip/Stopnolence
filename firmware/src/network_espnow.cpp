#include "network_espnow.h"
#include <Arduino.h>

// ----------------------- VARIABLES GLOBALES -----------------------
uint8_t channel_number = 6;
int intervalVibration = 0;
bool flag_start = false;

esp_now_encoder_data_t encoder_msg;
std::vector<ESP_NOW_Peer_Class> masters;

// ----------------------- ESP_NOW_PEER CLASS -----------------------
ESP_NOW_Peer_Class::ESP_NOW_Peer_Class(const uint8_t *mac_addr, uint8_t channel, wifi_interface_t iface, const uint8_t *lmk)
    : ESP_NOW_Peer(mac_addr, channel, iface, lmk) {}

bool ESP_NOW_Peer_Class::add_peer() {
    if (!add()) {
        log_e("Failed to register the broadcast peer");
        return false;
    }
    return true;
}

void ESP_NOW_Peer_Class::onReceive(const uint8_t *data, size_t len, bool broadcast) {
    Serial.printf("Received a message from master " MACSTR " (%s)\n", MAC2STR(addr()), broadcast ? "broadcast" : "unicast");
    Serial.printf("  Message: %s\n", (char *)data);

    esp_now_encoder_data_t *msg = (esp_now_encoder_data_t *)data;
    Serial.printf("encoder 1: %d\n", msg->encoder1);
    Serial.printf("encoder 2: %d\n", msg->encoder2);

    encoder_msg = *msg;
    intervalVibration = msg->encoder2;
    flag_start = true;  // Message reçu
}

// ----------------------- CALLBACKS -----------------------
void register_new_master(const esp_now_recv_info_t *info, const uint8_t *data, int len, void *arg) {
    if (memcmp(info->des_addr, ESP_NOW.BROADCAST_ADDR, 6) == 0) {
        Serial.printf("Unknown peer " MACSTR " sent a broadcast message\n", MAC2STR(info->src_addr));
        Serial.println("Registering the peer as a master");

        ESP_NOW_Peer_Class new_master(info->src_addr, channel_number, WIFI_IF_STA, NULL);
        masters.push_back(new_master);
        if (!masters.back().add_peer()) {
            Serial.println("Failed to register the new master");
            return;
        }
    } else {
        log_v("Received a unicast message from " MACSTR, MAC2STR(info->src_addr));
        log_v("Ignoring the message");
    }
}

// ----------------------- INIT ESP-NOW -----------------------
void initESPNOW() {
    WiFi.mode(WIFI_STA);
    WiFi.setChannel(channel_number, WIFI_SECOND_CHAN_NONE);
    while (!WiFi.STA.started()) {
        delay(100);
    }

    Serial.println("ESP-NOW Example - Broadcast Slave");
    Serial.println("Wi-Fi parameters:");
    Serial.println("  Mode: STA");
    Serial.println("  MAC Address: " + WiFi.macAddress());
    Serial.printf("  Channel: %d\n", channel_number);

    if (!ESP_NOW.begin()) {
        Serial.println("Failed to initialize ESP-NOW");
        Serial.println("Rebooting in 5 seconds...");
        delay(5000);
        ESP.restart();
    }

    ESP_NOW.onNewPeer(register_new_master, NULL);

    Serial.println("Setup complete. Waiting for a master to broadcast a message...");
}
