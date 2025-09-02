#include <TFT_eSPI.h>  // TFT display library
#include <SPI.h>
#include <esp_now.h>
#include <WiFi.h>
#include "HX710B.h"
#include <Wire.h>

const int DOUT_Pin = 15;   
const int SCK_Pin  = 17;    
#define channelA 13
#define channelB 12
#define BUTTON_1 0  
#define BUTTON_2 35 

const float CalibFactor[4] = {8.4745763, 10.4166667, 8.7719298, 10.5263158};
const char* labels[] = {"LftBuc", "AntLng", "RgtBuc", "PstLng"};

TFT_eSPI tft = TFT_eSPI(); 
HX710B pressure_sensor;

int ofs[4];
float data[4];

typedef struct struct_message {
    float sensorData[4];
} struct_message;

typedef struct ack_message {
    bool received;
} ack_message;

struct_message outgoingData;
ack_message ackResponse;
esp_now_peer_info_t peerInfo;
uint8_t receiverMAC[] = {0xC8, 0xF0, 0x9E, 0xF2, 0x74, 0x2C}; // Replace with your receiver's MAC

void OnDataSent(const uint8_t *mac, esp_now_send_status_t status) {
    tft.fillRect(10, 100, 220, 20, TFT_BLACK);  
    tft.setCursor(10, 100);
    tft.setTextSize(2);
    if (status == ESP_NOW_SEND_SUCCESS) {
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.println("Sent");
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.println("Fail");
    }
}

void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
    memcpy(&ackResponse, incomingData, sizeof(ackResponse));
    tft.fillRect(10, 120, 220, 20, TFT_BLACK);
    tft.setCursor(10, 120);
    tft.setTextSize(2);
    if (ackResponse.received) {
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.println("ACK");
    }
}

void setup() {
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    
    // Initialize display
    tft.init();
    tft.setRotation(3);
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);

    if (esp_now_init() != ESP_OK) {
        tft.fillScreen(TFT_BLACK);
        tft.setCursor(0, 50);
        tft.println("ESP-NOW init failed");
        delay(1000);
        ESP.restart();
    }

    esp_now_register_send_cb(OnDataSent);
    esp_now_register_recv_cb(OnDataRecv);
    memcpy(peerInfo.peer_addr, receiverMAC, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        tft.fillScreen(TFT_BLACK);
        tft.setCursor(0, 50);
        tft.println("Failed to add peer");
        delay(1000);
        ESP.restart();
    }

    pressure_sensor.begin(DOUT_Pin, SCK_Pin, 128);

    // Multiplexer setup
    pinMode(channelA, OUTPUT);
    pinMode(channelB, OUTPUT);
    digitalWrite(channelA, LOW);
    digitalWrite(channelB, LOW);
    delay(500);

    // Calibration
    tft.fillScreen(TFT_BLACK);
    tft.setCursor(0, 10);
    tft.println("Calibrating...");
    for (byte i = 0; i < 4; i++) {
        int A = bitRead(i, 0);
        int B = bitRead(i, 1);
        digitalWrite(channelA, A);
        digitalWrite(channelB, B);
        delay(500);
        ofs[i] = pressure_sensor.read_average();
        tft.print("Offset ");
        tft.print(i);
        tft.print(" = ");
        tft.println(ofs[i]);
        delay(500);
    }

    delay(1000);
    tft.fillScreen(TFT_BLACK);
}

void loop() {
    for (byte i = 0; i < 4; i++) {
        int A = bitRead(i, 0);
        int B = bitRead(i, 1);
        digitalWrite(channelA, A);
        digitalWrite(channelB, B);
        delay(10);
        pressure_sensor.set_offset(ofs[i]);
        data[i] = pressure_sensor.pascal() * CalibFactor[i];
        delay(10);
        outgoingData.sensorData[i] = data[i];
    }

    updateDisplay();
    
    int retryCount = 0;
    esp_err_t result;
    do {
        result = esp_now_send(receiverMAC, (uint8_t *) &outgoingData, sizeof(outgoingData));
        if (result != ESP_OK) {
            tft.fillRect(10, 100, 220, 20, TFT_BLACK);
            tft.setCursor(10, 100);
            tft.setTextColor(TFT_RED, TFT_BLACK);
            tft.print("Retry ");
            tft.println(retryCount + 1);
            delay(500);
        }
        retryCount++;
    } while (result != ESP_OK && retryCount < 3);

    delay(500);
}

void updateDisplay() {
    tft.fillScreen(TFT_BLACK);
    
    // Print sensor values
    for (byte i = 0; i < 4; i++) {
        tft.setCursor(10, 10 + (i * 20));
        tft.print(labels[i]);
        tft.print(": ");
        float val = fabs(data[i]);
        if (val >= 10) {
            tft.println(val, 3);
        } else {
            tft.println(val, 4);
        }
    }

    // Reserve space for transmission status (middle)
    tft.fillRect(10, 100, 220, 20, TFT_BLACK);
    tft.setCursor(10, 100);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.println("...");

    // Reserve space for acknowledgment response (bottom)
    tft.fillRect(10, 120, 220, 20, TFT_BLACK);
    tft.setCursor(10, 120);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.println("...");
} 
