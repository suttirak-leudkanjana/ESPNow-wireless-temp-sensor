#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <SPI.h>
#include <driver/gpio.h>

#define NUM_LED  4   
constexpr uint8_t led_pins[NUM_LED] = {0, 1, 10, 2};

/** Set your Board ID (ESP32 Sender #1 = BOARD_ID 1, ESP32 Sender #2 = BOARD_ID 2, etc) **/ 
#define BOARD_ID 2
//#define BOARD_ID 2
/** MAC Address of the receiver => Master**/
uint8_t MasterAddress[] = {0xC8, 0x8A, 0x7B, 0xBD, 0xFE, 0xA4};

// ESP32-C3 MAX6675 wiring: SO GPIO5, SCK GPIO4, CS1 GPIO7, CS2 GPIO3.
constexpr uint8_t MAX6675_SO_PIN = 5;
constexpr uint8_t MAX6675_SCK_PIN = 4;
constexpr uint8_t MAX6675_CS1_PIN = 7;
constexpr uint8_t MAX6675_CS2_PIN = 8;
constexpr uint32_t MAX6675_SPI_HZ = 100000;
bool max6675Ready = false;

typedef struct sw_state {
  bool switch_states[5];  /** Create switch state **/ 
} sw_state;

sw_state ledData;

/** Keep the receiver's packet layout: id, temperature 1, temperature 2, readingId. **/
typedef struct sensor {
    int id;
    float temp1;
    float temp2;
    int readingId;
} sensor;

static_assert(sizeof(sensor) == 16, "ESP-NOW sensor packet must remain 16 bytes.");

sensor sensorData;

unsigned long previousMillis = 0;   /** Stores last time temperature was published **/ 
const long interval = 500;          /** Publish sensor readings every 1 second. **/

unsigned int readingId = 0;

/** Read the MAX6675's 16-bit frame; CS high starts the next conversion. **/
float readMAX6675Celsius(uint8_t csPin) {
  if (!max6675Ready) {
    Serial.printf("[MAX6675 CS=%u] status=SPI_NOT_READY\n", csPin);
    return NAN;
  }

  SPI.beginTransaction(SPISettings(MAX6675_SPI_HZ, MSBFIRST, SPI_MODE0));
  // Observe the input pad directly without changing its SPI assignment.
  const int idleSO = gpio_get_level(static_cast<gpio_num_t>(MAX6675_SO_PIN));
  digitalWrite(csPin, LOW);
  delayMicroseconds(10);
  // Selecting MAX6675 should expose its leading zero bit before any clock.
  const int selectedSO = gpio_get_level(static_cast<gpio_num_t>(MAX6675_SO_PIN));
  uint16_t raw = static_cast<uint16_t>(SPI.transfer(0x00)) << 8;
  raw |= SPI.transfer(0x00);
  digitalWrite(csPin, HIGH);
  SPI.endTransaction();

  // Print the actual frame before any error is replaced with a wire fallback.
  // D15/D1 must be zero, D2 reports an open thermocouple, D0 is ignored.
  const char *status = "OK";
  if (raw == 0xFFFF) {
    status = "NO_RESPONSE";
  } else if (raw & 0x8002) {
    status = "INVALID_FRAME";
  } else if (raw & 0x0004) {
    status = "THERMOCOUPLE_OPEN";
  } else if ((raw & 0xFFF8) == 0) {
    status = "ZERO_READING";
  }
  Serial.printf("[MAX6675 CS=%u] raw=0x%04X status=%s idleSO=%d selectedSO=%d\n",
                csPin, static_cast<unsigned int>(raw), status, idleSO, selectedSO);

  if (raw & 0x8006) {
    return NAN;
  }

  if ((raw & 0xFFF8) == 0) {
    Serial.printf("[MAX6675 CS=%u] Zero data: genuine 0 C or SO held LOW; check SO/SCK/CS and module power.\n", csPin);
  }

  return ((raw >> 3) & 0x0FFF) * 0.25f;
}

/** Read both MAX6675 sensors sequentially on the shared SPI bus. **/
void readTemperatures(sensor &data) {
  data.temp1 = readMAX6675Celsius(MAX6675_CS1_PIN);
  data.temp2 = readMAX6675Celsius(MAX6675_CS2_PIN);
  const bool temperature1Valid = !isnan(data.temp1);
  const bool temperature2Valid = !isnan(data.temp2);

  // Keep each sensor's failure independent and retain the numeric wire format.
  if (!temperature1Valid) {
      Serial.println("MAX6675 #1 read failed: check thermocouple/SPI wiring. Sending 0 C.");
      data.temp1 = 0;
  }
  if (!temperature2Valid) {
      Serial.println("MAX6675 #2 read failed: check thermocouple/SPI wiring. Sending 0 C.");
      data.temp2 = 0;
  }
  String temperature1Text = temperature1Valid ? String(data.temp1) + " C" : "ERROR (sending 0 C)";
  String temperature2Text = temperature2Valid ? String(data.temp2) + " C" : "ERROR (sending 0 C)";
  Serial.println("MAX6675 Temp1: " + temperature1Text + ", MAX6675 Temp2: " + temperature2Text);
}

/** callback when data is recv from Master **/
void onDataRecv(const esp_now_recv_info_t *, const uint8_t *incomingData, int len) {

    if (len != sizeof(ledData)) return;
    memcpy(&ledData, incomingData, sizeof(ledData));

    // Serial.println("Data received!");
    // Serial.print("Switch states: ");
    // Serial.print(ledData.switch_states[0]);
    // Serial.print(", ");
    // Serial.print(ledData.switch_states[1]);
    // Serial.print(", ");
    // Serial.println(ledData.switch_states[2]);

    digitalWrite(led_pins[0], ledData.switch_states[1] ? HIGH : LOW);  // LED 1
    digitalWrite(led_pins[1], ledData.switch_states[2] ? HIGH : LOW);  // LED 2
    digitalWrite(led_pins[2], ledData.switch_states[3] ? HIGH : LOW);  // LED 3
    digitalWrite(led_pins[3], ledData.switch_states[4] ? HIGH : LOW);  // LED 4
}
/** Callback when data is sent to master **/ 
void OnDataSent(const esp_now_send_info_t *, esp_now_send_status_t status) {

  Serial.print("\r\nLast Packet Send Status:\t");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
  
}

void setup() {

  Serial.begin(115200);

  pinMode(MAX6675_CS1_PIN, OUTPUT);
  digitalWrite(MAX6675_CS1_PIN, HIGH);
  pinMode(MAX6675_CS2_PIN, OUTPUT);
  digitalWrite(MAX6675_CS2_PIN, HIGH);
  // MAX6675 is read-only and uses manual chip select.
  SPI.begin(MAX6675_SCK_PIN, MAX6675_SO_PIN, -1, -1);
  max6675Ready = SPI.bus() != nullptr;
  if (!max6675Ready) {
    Serial.println("Failed to initialize MAX6675 SPI bus!");
  } else {
    // pinMode(INPUT_PULLUP) would detach SPI on Arduino-ESP32 3.x.
    // Bias an undriven SO high without changing its SPI pin assignment.
    const bool pullupEnabled = gpio_pullup_en(static_cast<gpio_num_t>(MAX6675_SO_PIN)) == ESP_OK;
    Serial.printf("[MAX6675 dual] SO=%u SCK=%u CS1=%u CS2=%u SPI=%lu Hz MISO pull-up=%s\n",
                  MAX6675_SO_PIN, MAX6675_SCK_PIN, MAX6675_CS1_PIN, MAX6675_CS2_PIN,
                  static_cast<unsigned long>(MAX6675_SPI_HZ), pullupEnabled ? "ON" : "FAILED");
  }
  delay(250);  // MAX6675 conversion takes up to 220 ms before the first read.
  
  /** Set OUTPUT pin **/
  for (int i = 0; i < NUM_LED; i++) pinMode(led_pins[i], OUTPUT);

  WiFi.mode(WIFI_STA);
  Serial.println("ESP-NOW slave STA MAC: " + WiFi.macAddress());
  //WiFi.softAP("RX_1", "RX_1_Password", CHANNEL, 0);
  //Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  /** Once ESPNow is successfully Init, we will register for Send CB to **/ 
  /** Get the status of Trasnmitted packet **/ 
  esp_now_register_send_cb(OnDataSent);
  
  /** Register peer master **/
  esp_now_peer_info_t master;
  memset(&master, 0, sizeof(master));
  memcpy(master.peer_addr, MasterAddress, 6); /** Master and slave must be run on the same channel. I choose channel 6 **/
  master.channel = 0; 
  master.encrypt = false;
  
  /** Add peer  **/       
  if (esp_now_add_peer(&master) != ESP_OK){
    Serial.println("Failed to add peer");
    return;
  }
  
  esp_now_register_recv_cb(onDataRecv);
}

void loop() {

  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) 
  {
    /**  Save the last time a new reading was published **/
    previousMillis = currentMillis;
    /** Set values to send **/
    sensorData.id = BOARD_ID;
    readTemperatures(sensorData);
    sensorData.readingId = readingId++;
     
    /** Send message via ESP-NOW **/
    esp_err_t result = esp_now_send(MasterAddress, (uint8_t *) &sensorData, sizeof(sensorData));
    if (result == ESP_OK) 
    {
      Serial.println("Sent with success");
    }
    else 
    {
      Serial.println("Error sending the data");
    }
  }
}

