#include <SPI.h>
#include <RF24.h>
#include <Arduino.h>
#include "esp_bt.h"
#include "esp_wifi.h"

#define NRF1_CE_PIN 5
#define NRF1_CSN_PIN 6
#define NRF2_CE_PIN 7
#define NRF2_CSN_PIN 8

const uint8_t PAYLOAD_SIZE = 32;
const uint32_t HOP_INTERVAL_US = 100; // 10 kHz hop rate
const uint32_t SPIKE_INTERVAL_US = 10000; // 10ms burst interval
const uint32_t CHIRP_INTERVAL_US = 500;   // 500us sweep step
const uint8_t START_CHANNEL = 2;  // 2402 MHz
const uint8_t END_CHANNEL = 80;   // 2480 MHz

RF24 radio1(NRF1_CE_PIN, NRF1_CSN_PIN);
RF24 radio2(NRF2_CE_PIN, NRF2_CSN_PIN);

static volatile bool jammersActive = false;
static volatile uint8_t currentChannel = START_CHANNEL;
static volatile uint32_t lastHopTime = 0;
static volatile uint32_t lastSpikeTime = 0;
static volatile uint32_t lastChirpTime = 0;
static volatile int8_t chirpDirection = 1;
static volatile bool spikeMode = false;
static volatile bool chirpMode = false;
static uint8_t payload[PAYLOAD_SIZE];
static char serialBuffer[64];
static uint8_t serialIndex = 0;

void disableESP32Radios();
void setupRadios();
void transmitNoise();
void generateNoisePayload();
void handleSerialCommand(const String& command);

void setup() {
  Serial.begin(115200);
  
  disableESP32Radios();
  
  SPI.begin();
  
  setupRadios();
  
  Serial.println("ESP32+nRF24 Jammer Initialized");
  Serial.println("Commands: start, stop, spike, chirp, status");
}

void disableESP32Radios() {
  esp_wifi_disconnect();
  esp_wifi_stop();
  esp_wifi_deinit();
  esp_bt_controller_deinit();
  esp_bt_controller_disable();
  esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
  Serial.println("ESP32 Internal Radios Disabled");
}

void setupRadios() {
  if (!radio1.begin()) {
    Serial.println("ERROR: Radio 1 not detected!");
    return;
  }
  if (!radio2.begin()) {
    Serial.println("ERROR: Radio 2 not detected!");
    return;
  }
  radio1.setChannel(START_CHANNEL);
  radio1.setPALevel(RF24_PA_MAX);
  radio1.setDataRate(RF24_2MBPS);
  radio1.setCRCLength(RF24_CRC_DISABLED);
  radio1.setAutoAck(false);
  radio1.openWritingPipe(0xFFFFFFFF);
  radio1.stopListening();
  
  radio2.setChannel(START_CHANNEL);
  radio2.setPALevel(RF24_PA_MAX);
  radio2.setDataRate(RF24_2MBPS);
  radio2.setCRCLength(RF24_CRC_DISABLED);
  radio2.setAutoAck(false);
  radio2.openWritingPipe(0xFFFFFFFF);
  radio2.stopListening();
  
  generateNoisePayload();
  Serial.println("Radios configured and ready");
}

void loop() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      serialBuffer[serialIndex] = '\0';
      String command = String(serialBuffer);
      command.trim();
      handleSerialCommand(command);
      serialIndex = 0;
    } else {
      if (serialIndex < sizeof(serialBuffer) - 1) {
        serialBuffer[serialIndex++] = c;
      }
    }
  }

  if (!jammersActive) return;

  uint32_t now = micros();

  if (spikeMode) {
    if (now - lastSpikeTime >= SPIKE_INTERVAL_US) {
      lastSpikeTime = now;
      generateNoisePayload();
      radio1.write(payload, PAYLOAD_SIZE);
      radio2.write(payload, PAYLOAD_SIZE);
    }
  }
  else if (chirpMode) {
    if (now - lastChirpTime >= CHIRP_INTERVAL_US) {
      lastChirpTime = now;
      
      if (chirpDirection == 1) {
        if (currentChannel >= END_CHANNEL) chirpDirection = -1;
        else currentChannel++;
      } else {
        if (currentChannel <= START_CHANNEL) chirpDirection = 1;
        else currentChannel--;
      }
      
      radio1.setChannel(currentChannel);
      radio2.setChannel(currentChannel);
      
      for (int i = 0; i < PAYLOAD_SIZE; i++) payload[i] = 0xFF;
      
      radio1.write(payload, PAYLOAD_SIZE);
      radio2.write(payload, PAYLOAD_SIZE);
    }
  }
  else {
    if (now - lastHopTime >= HOP_INTERVAL_US) {
      lastHopTime = now;
      
      if (currentChannel >= END_CHANNEL) {
        currentChannel = START_CHANNEL;
      } else {
        currentChannel++;
      }
      
      radio1.setChannel(currentChannel);
      radio2.setChannel(currentChannel);
      
      generateNoisePayload();
      transmitNoise();
    }
  }
}

void transmitNoise() {
  if (!radio1.txStandBy() || !radio2.txStandBy()) {
    return;
  }
  radio1.write(payload, PAYLOAD_SIZE);
  radio2.write(payload, PAYLOAD_SIZE);
}

void generateNoisePayload() {
  for (int i = 0; i < PAYLOAD_SIZE; i++) {
    payload[i] = random(0, 255);
  }
}

void handleSerialCommand(const String& command) {
  if (command.equalsIgnoreCase("start")) {
    if (!jammersActive) {
      jammersActive = true;
      spikeMode = false;
      chirpMode = false;
      currentChannel = START_CHANNEL;
      lastHopTime = micros();
      generateNoisePayload();
      Serial.println("Jammers activated (Default Hop Mode)");
    }
  }
  else if (command.equalsIgnoreCase("spike")) {
    jammersActive = true;
    spikeMode = true;
    chirpMode = false;
    lastSpikeTime = micros();
    Serial.println("Spike Jammer Activated");
  }
  else if (command.equalsIgnoreCase("chirp")) {
    jammersActive = true;
    chirpMode = true;
    spikeMode = false;
    currentChannel = START_CHANNEL;
    chirpDirection = 1;
    lastChirpTime = micros();
    Serial.println("Chirp Jammer Activated");
  }
  else if (command.equalsIgnoreCase("stop")) {
    if (jammersActive) {
      jammersActive = false;
      spikeMode = false;
      chirpMode = false;
      radio1.powerDown();
      radio2.powerDown();
      Serial.println("Jammers deactivated");
    }
  }
  else if (command.equalsIgnoreCase("status")) {
    Serial.print("Active: ");
    Serial.println(jammersActive ? "Yes" : "No");
    Serial.print("Mode: ");
    if (spikeMode) Serial.println("Spike");
    else if (chirpMode) Serial.println("Chirp");
    else Serial.println("Hop");
    Serial.print("Channel: ");
    Serial.println(currentChannel);
  }
  else {
    Serial.println("Unknown command. Options: start, stop, spike, chirp, status");
  }
}
