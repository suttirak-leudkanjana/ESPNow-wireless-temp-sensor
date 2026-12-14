#include "ESPNOWConfig.h"
#include <atomic>
#include "freertos/queue.h"

static QueueHandle_t sensorQueue = nullptr;
static std::atomic<unsigned> rejectedPackets{0};
static_assert(sizeof(sensor) == 16, "Slave sensor packet must be 16 bytes");

static std::atomic<bool> espnowReady{false};
static std::atomic<bool> sendPending{false};

/** This is all the data about the peer **/

/** RECEIVER MAC ADDRESS: 60:55:f9:af:83:ec **/
/** REPLACE WITH YOUR RECEIVER MAC Address **/

//uint8_t MACAddress[] = {0x28, 0x56, 0x2F, 0x75, 0xA4, 0xF8};
uint8_t MACAddress[] = {0x7C, 0x4F, 0xAD, 0x76, 0x26, 0x1C};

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
  // Callback runs in the Wi-Fi task. Only validate and queue the latest sample.
  if (!incomingData || len != sizeof(sensor) || !sensorQueue) {
    rejectedPackets.fetch_add(1);
    return;
  }
  sensor sample;
  memcpy(&sample, incomingData, sizeof(sample));
  if (sample.id <= 0) {
    rejectedPackets.fetch_add(1);
    return;
  }
  xQueueOverwrite(sensorQueue, &sample);
}

bool readSensorData(sensor &sample) {
  static uint32_t lastReport = 0;
  if (millis() - lastReport >= 1000) {
    lastReport = millis();
    const unsigned rejected = rejectedPackets.exchange(0);
    if (rejected) Serial.printf("ESP-NOW: rejected %u packets; expected 16 bytes and ID > 0\n", rejected);
  }
  return sensorQueue && xQueueReceive(sensorQueue, &sample, 0) == pdTRUE;
}



void Espnow_init(void* pvParams){
    WiFi.mode(WIFI_STA);

    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        vTaskDelete(NULL);
        return;
    }

    if (esp_now_register_send_cb(OnDataSent) != ESP_OK ||
        esp_now_register_recv_cb(OnDataRecv) != ESP_OK) {
        Serial.println("Failed to register ESP-NOW callbacks");
        vTaskDelete(NULL);
        return;
    }
    Serial.printf("ESP-NOW receive enabled; Master MAC: %s; sensor packet: %u bytes\n",
                  WiFi.macAddress().c_str(), unsigned(sizeof(sensor)));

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
  sensorQueue = xQueueCreate(1, sizeof(sensor));
  if (!sensorQueue) {
    Serial.println("Cannot allocate ESP-NOW sensor queue");
    return;
  }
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
