void recordAudio() {
  // try and avoid noise
  digitalWrite(TFT_BL, LOW); 
  digitalWrite(TFT_CS, HIGH); 

  Serial.println("Recording...");

  delay(100);

  int32_t sample32 = 0;
  size_t bytesRead = 0;
  int bufferIndex = 44;

  // recording loop
  while (digitalRead(BTN_PIN) == HIGH && bufferIndex < maxWavSize - 2) {
    i2s_read(I2S_NUM_0, &sample32, sizeof(sample32), &bytesRead, portMAX_DELAY);
    
    int16_t sample16 = sample32 >> 14; 
    wavBuffer[bufferIndex++] = sample16 & 0xFF;
    wavBuffer[bufferIndex++] = (sample16 >> 8) & 0xFF;

  }

  if (bufferIndex < 2000) { 
      Serial.println("Recording too short.");
      digitalWrite(TFT_CS, LOW);
      digitalWrite(TFT_BL, HIGH);
      return; 

  }

  actualWavSize = bufferIndex;
  createWavHeader(wavBuffer, actualWavSize, SAMPLE_RATE);

  digitalWrite(TFT_CS, LOW);
  digitalWrite(TFT_BL, HIGH);
  Serial.println("Done recording");

}

String sendToOpenAI() {
  
  // status notification text
  tft.fillScreen(GC9A01A_BLACK);
  tft.setCursor(60, 110);
  tft.setTextColor(GC9A01A_CYAN);
  tft.setTextSize(2);
  tft.println("THINKING");

  HTTPClient http;
  http.setTimeout(20000);
  http.begin("https://api.openai.com/v1/audio/transcriptions");
  http.addHeader("Authorization", String("Bearer ") + openai_key);
  
  String boundary = "----TerraBoundary";
  http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

  String head = "--" + boundary + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"audio.wav\"\r\nContent-Type: audio/wav\r\n\r\n";
  String tail = "\r\n--" + boundary + "\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\nwhisper-1\r\n--" + boundary + "--\r\n";

  uint32_t totalLength = head.length() + actualWavSize + tail.length();

  uint8_t* payload = (uint8_t*)malloc(totalLength);
  if(!payload) {
    return "RAM ERROR";
  } 

  memcpy(payload, head.c_str(), head.length());
  memcpy(payload + head.length(), wavBuffer, actualWavSize);
  memcpy(payload + head.length() + actualWavSize, tail.c_str(), tail.length());

  Serial.println("Sending to OpenAI...");
  int httpResponseCode = http.POST(payload, totalLength);
  String response = http.getString();
  
  free(payload);
  http.end();

  if (httpResponseCode == 200) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, response);
   
    if (error) {
       return "JSON ERROR";
    }

    return doc["text"].as<String>();


  } else {
    
    Serial.print("HTTP Error: ");
    Serial.println(httpResponseCode);
    return "API ERROR " + String(httpResponseCode);
  }
}


void createWavHeader(uint8_t* header, int totalSize, int sampleRate) {
  int byteRate = sampleRate * 2;
  int dataSize = totalSize - 44;
 
  uint8_t h[44] = {
    'R','I','F','F',
    (uint8_t)(totalSize - 8), (uint8_t)((totalSize - 8) >> 8), (uint8_t)((totalSize - 8) >> 16), (uint8_t)((totalSize - 8) >> 24),
    'W','A','V','E',
    'f','m','t',' ',
    16, 0, 0, 0, 1, 0, 1, 0,
    (uint8_t)sampleRate, (uint8_t)(sampleRate >> 8), (uint8_t)(sampleRate >> 16), (uint8_t)(sampleRate >> 24),
    (uint8_t)byteRate, (uint8_t)(byteRate >> 8), (uint8_t)(byteRate >> 16), (uint8_t)(byteRate >> 24),
    2, 0, 16, 0,
    'd','a','t','a',
    (uint8_t)dataSize, (uint8_t)(dataSize >> 8), (uint8_t)(dataSize >> 16), (uint8_t)(dataSize >> 24)
  };

  memcpy(header, h, 44);
}
