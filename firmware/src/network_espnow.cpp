#include "network_espnow.h"
#include <Arduino.h>

// ---------------------------------------------------------------------
// ⚠ AUCUNE variable globale ne doit être définie ici
// elles sont déjà définies dans main.cpp (extern dans le .h)
// ---------------------------------------------------------------------

std::vector<ESP_NOW_Peer_Class> masters;

// ----------------------- ESP_NOW_PEER CLASS -----------------------
ESP_NOW_Peer_Class::ESP_NOW_Peer_Class(const uint8_t *mac_addr, uint8_t channel, wifi_interface_t iface, const uint8_t *lmk)
    : ESP_NOW_Peer(mac_addr, channel, iface, lmk) {}

bool ESP_NOW_Peer_Class::add_peer() {
    if (!add()) {
        log_e("Failed to register peer");
        return false;
    }
    Serial.printf("✔ Peer " MACSTR " registered\n", MAC2STR(addr()));
    return true;
}

void ESP_NOW_Peer_Class::onReceive(const uint8_t *data, size_t len, bool broadcast) {

    if (len == sizeof(esp_now_encoder_data_t)) {
        esp_now_encoder_data_t *msg = (esp_now_encoder_data_t*) data;

        encoder_msg = *msg;
        intervalVibration = msg->encoder2;
        flag_start = true;

        Serial.printf("\n RX from " MACSTR "\n", MAC2STR(addr()));
        Serial.printf(" encoder1 = %d\n", msg->encoder1);
        Serial.printf(" encoder2 = %d → vibration trigger\n\n", msg->encoder2);
    }
    else {
        Serial.println("⚠ Unknown payload received");
    }
}

// ----------------------- NEW PEER CALLBACK -----------------------
void register_new_master(const esp_now_recv_info_t *info, const uint8_t *data, int len, void *arg) {

    if (memcmp(info->des_addr, ESP_NOW.BROADCAST_ADDR, 6) == 0) {
        Serial.printf(" Broadcast received → pairing master " MACSTR "\n", MAC2STR(info->src_addr));

        ESP_NOW_Peer_Class new_master(info->src_addr, channel_number, WIFI_IF_STA, NULL);
        masters.push_back(new_master);
        masters.back().add_peer();
    }
}

// ----------------------- INIT ESP-NOW -----------------------
void initESPNOW() {

    WiFi.mode(WIFI_STA);
    WiFi.setChannel(channel_number, WIFI_SECOND_CHAN_NONE);

    Serial.printf("\n===== ESP-NOW SLAVE READY =====\n");
    Serial.printf("MAC     : %s\n", WiFi.macAddress().c_str());
    Serial.printf("CHANNEL : %d\n", channel_number);

    if (!ESP_NOW.begin()) {
        Serial.println("ESP-NOW init failed → reboot in 3s");
        delay(3000);
        ESP.restart();
    }

    ESP_NOW.onNewPeer(register_new_master, NULL);

    Serial.println("✔ Listening for masters...\n");
}
