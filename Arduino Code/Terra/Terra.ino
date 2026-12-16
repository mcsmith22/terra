// Code inspired by Modem Works Terra Project
// https://modemworks.com/projects/terra/

#include "config.h"         
#include "assets.h"  

#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <driver/i2s.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_DRV2605.h>
#include <TinyGPS++.h>

// sensor objects
Adafruit_GC9A01A tft = Adafruit_GC9A01A(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);
Adafruit_DRV2605 drv;
HardwareSerial GPS(1); 
TinyGPSPlus tinyGPS; 

// global variables
const int maxAudioSize = SAMPLE_RATE * 2 * MAX_RECORD_TIME; 
const int maxWavSize = HEADER_SIZE + maxAudioSize;
uint8_t* wavBuffer; 
int actualWavSize = 0; 

int lastSwitchState = LOW; 
unsigned long lastSensorCheck = 0;

struct Waypoint {
  double lat;
  double lng;
};


Waypoint currentRoute[MAX_WAYPOINTS];
int totalWaypoints = 0;
int currentWaypointIndex = 0;
bool isNavigating = false;
bool pendingScreenDrawn = false; 

void setup() {
  Serial.begin(115200);
  pinMode(BTN_PIN, INPUT_PULLDOWN); 
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  tft.begin();
  tft.fillScreen(GC9A01A_BLACK);
  tft.setTextColor(GC9A01A_WHITE);
  tft.setTextSize(2);

  wavBuffer = (uint8_t*)malloc(maxWavSize);
  if (!wavBuffer) { tft.println("RAM ERROR"); while(1); }

  Wire.begin();
  drv.begin();
  drv.selectLibrary(3);
  drv.setMode(DRV2605_MODE_INTTRIG); 

  GPS.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

  tft.setCursor(30, 100);
  tft.println("WIFI CONNECTING");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(100);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = 512,
    .use_apll = false 
  };


  i2s_pin_config_t pin_config = {
    .bck_io_num = MIC_BCLK,
    .ws_io_num = MIC_WS,
    .data_out_num = -1,
    .data_in_num = MIC_DOUT
  };

  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);

  lastSwitchState = digitalRead(BTN_PIN);
  tft.fillScreen(GC9A01A_BLACK);
}


void loop() {
  int currentSwitchState = digitalRead(BTN_PIN);

  // on button press
  if (currentSwitchState == HIGH && lastSwitchState == LOW) {
    recordAudio(); 
    String transcription = sendToOpenAI(); 
    
    //print api text
    Serial.print("\n[VOICE API RAW RETURN]: ");
    Serial.println(transcription);
    
    if (transcription != "API ERROR") {
      generateRouteFromAI(transcription);
    }
  }
  lastSwitchState = currentSwitchState;

  // read from GPS
  while (GPS.available()) {
    tinyGPS.encode(GPS.read());
  }

  // ui
  if (millis() - lastSensorCheck > 2000) { 
    // serial monitor sensor data
    printSensorData();

    if (isNavigating) {
      updateNavigationDashboard();
      pendingScreenDrawn = false;
    } else {
      
      if (!pendingScreenDrawn) {
        showPendingScreen();
        pendingScreenDrawn = true;
      }
    }
    lastSensorCheck = millis();
  }
  delay(10);
}
