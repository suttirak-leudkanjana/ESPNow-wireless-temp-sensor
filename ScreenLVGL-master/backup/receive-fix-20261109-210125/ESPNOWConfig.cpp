#include "ESPNOWConfig.h"
#include <atomic>

static std::atomic<bool> espnowReady{false};
static std::atomic<bool> sendPending{false};

/** This is all the data about the peer **/

/** RECEIVER MAC ADDRESS: 60:55:f9:af:83:ec **/
/** REPLACE WITH YOUR RECEIVER MAC Address **/

uint8_t MACAddress[] = {0x28, 0x56, 0x2F, 0x75, 0xA4, 0xF8};

esp_now_peer_info_t slave;

/** Structure example to receive data **/ 
/** Must match the sender structure **/ 

sw_state ledData;

sensor DHTsensorRecv;

volatile bool dataReceived = false; /** Check data **/

  /** The all important data! **/
  /** callback when data is sent from Master to Slave **/
  void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {


    // Wi-Fi callback: release the next send without blocking on Serial.
    sendPending.store(false);

  }

  /** callback function that will be executed when data is received **/ 
void OnDataRecv(const uint8_t * mac_addr, const uint8_t *incomingData, int len) { 
  /** Copies the sender mac address to a string **/ 
  char macStr[18];
  Serial.print("Packet received from: ");
  snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
           mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
  Serial.println(macStr);
  memcpy(&DHTsensorRecv, incomingData, sizeof(DHTsensorRecv));
  
  
  Serial.printf("Board ID %u: %u bytes\n", DHTsensorRecv.id, len);
  Serial.printf("t value: %4.2f \n", DHTsensorRecv.temp);
  Serial.printf("h value: %4.2f \n", DHTsensorRecv.hum);
  Serial.printf("readingID value: %d \n", DHTsensorRecv.readingId);
  Serial.println();

  dataReceived = true;
 
}


void Espnow_init(void* pvParams){
    WiFi.mode(WIFI_STA);

    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        vTaskDelete(NULL);
        return;
    }

    esp_now_register_send_cb(OnDataSent);

    memcpy(slave.peer_addr, MACAddress, 6);
    slave.channel = 0;  
    slave.encrypt = false;

    bool peerAdded = false;
    int retry = 0;
    while (!peerAdded && retry < 10) {
        if (esp_now_add_peer(&slave) == ESP_OK){
            Serial.println("Peer added successfully");
            peerAdded = true;
            espnowReady.store(true);
        } else {
            Serial.println("Failed to add peer. Retrying...");
            vTaskDelay(pdMS_TO_TICKS(500)); 
            retry++;
        }
    }

    if (!peerAdded) {
        Serial.println("Failed to add peer after retries");
    }

    vTaskDelete(NULL);  
}
void On_espnow(){
  if (xTaskCreatePinnedToCore(Espnow_init, "espnow start", 8192, NULL, 3, NULL, 0) != pdPASS) {
    Serial.println("Cannot create ESP-NOW initialization task");
  }
}
/** Send data to Slave **/
void dataSend(){
  if (!espnowReady.load() || sendPending.exchange(true)) return;

  ledData.switch_states[0] = switch_states[0];
  ledData.switch_states[1] = switch_states[1];
  ledData.switch_states[2] = switch_states[2];
  ledData.switch_states[3] = switch_states[3];
  ledData.switch_states[4] = switch_states[4];

  if (esp_now_send(MACAddress, (uint8_t *) &ledData, sizeof(ledData)) != ESP_OK) {
    sendPending.store(false);
  }
  
}
