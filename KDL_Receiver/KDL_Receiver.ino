#include <SPI.h>
#include <SD.h>
#include <esp_now.h>
#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const int chipSelect = 5; // Adjust according to your SD module wiring

struct struct_message {
    float sensorData[4];
};

typedef struct ackPayload {
    bool received;
} ack_t;

struct_message receivedData;
ack_t ackResponse;
File logFile;

void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
    memcpy(&receivedData, incomingData, sizeof(receivedData));

    String dataLine = String(millis()) + ","; // Timestamp
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.println("Data Received:");

    for (int i = 0; i < 4; i++) {
        dataLine += String(receivedData.sensorData[i], 4);
        if (i < 3) dataLine += ",";
    }

    display.println("LB: " + String(receivedData.sensorData[0], 4) + "  " +
                     "AL: " + String(receivedData.sensorData[1], 4));
    display.println();
    display.setCursor(0, 16);
    display.println("RB: " + String(receivedData.sensorData[2], 4) + "  PL: " +
                     String(receivedData.sensorData[3], 4));

    display.display();
    logToSD(dataLine);

    // Send acknowledgment back
    ackResponse.received = true;
    esp_now_send(mac, (uint8_t *)&ackResponse, sizeof(ackResponse));

    display.setCursor(0, 24);
    display.println("ACK sent");
    display.display();
}

void logToSD(String data) {
    logFile = SD.open("/datalog.csv", FILE_APPEND);
    if (logFile) {
        logFile.println(data);
        logFile.close();
        display.setCursor(64, 24);
        display.println("SD Log: OK");
    } else {
        display.setCursor(64, 24);
        display.println("LOG FAILED");
    }
    display.display();
}

void setup() {
    WiFi.mode(WIFI_STA);

    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { // Check OLED initialization
        while (true);
    }
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("Receiver Init...");
    display.display();

    if (esp_now_init() != ESP_OK) {
        display.setCursor(0, 10);
        display.println("ESP-NOW Failed!");
        display.display();
        delay(1000);
        ESP.restart();
    }
    esp_now_register_recv_cb(OnDataRecv);

    if (!SD.begin(chipSelect)) {
        display.setCursor(0, 20);
        display.println("SD Fail! Reboot...");
        display.display();
        delay(1000);
        ESP.restart();
    }

    logFile = SD.open("/datalog.csv", FILE_APPEND);
    if (logFile) {
        logFile.println("Timestamp,LftBuc,AntLng,RgtBuc,PstLng");
        logFile.close();
    }

    display.setCursor(0, 20);
    display.println("Ready.");
    display.display();
}

void loop() {
    // Receiver remains idle, only responds when data is received
}
