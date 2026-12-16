// wifi + api creds (replace placeholders locally; never commit real keys)
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* openai_key = "YOUR_OPENAI_API_KEY"; 

// screen
#define TFT_MOSI 14
#define TFT_SCLK 32
#define TFT_CS   15  
#define TFT_DC   33
#define TFT_RST  13  
#define TFT_BL   39   

// mic
#define MIC_WS   26  
#define MIC_DOUT 25  
#define MIC_BCLK 19

// button
#define BTN_PIN  27  

// gps
#define GPS_RX 7
#define GPS_TX 8     

// audio buff
#define SAMPLE_RATE 16000
#define MAX_RECORD_TIME 4 
#define HEADER_SIZE 44

// max waypoints
#define MAX_WAYPOINTS 10
