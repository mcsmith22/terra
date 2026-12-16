bool generateRouteFromAI(String intention) {
  tft.fillScreen(GC9A01A_BLACK);
  tft.setCursor(30, 100);
  tft.setTextColor(GC9A01A_CYAN);
  tft.println("MAPPING...");
  
  if (!tinyGPS.location.isValid()) {

    tft.fillScreen(GC9A01A_BLACK);
    tft.setCursor(30, 100);
    tft.setTextColor(GC9A01A_RED);
    tft.println("NEED GPS LOCK");
    delay(2000);
    return false; 
  }

  HTTPClient http;
  http.setTimeout(15000); 
  http.begin("https://api.openai.com/v1/chat/completions");
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + openai_key);

  String payload = "{\n";
  payload += "\"model\": \"gpt-4o-mini\",\n";
  payload += "\"response_format\": { \"type\": \"json_object\" },\n";
  payload += "\"messages\": [\n";
  payload += "  {\"role\": \"system\", \"content\": \"You are a routing engine that must generate a walking path. Return only a JSON object with a key 'route' containing an array of objects with 'lat' and 'long' float values.\"},\n";
  payload += "  {\"role\": \"user\", \"content\": \"Current Location: " + String(tinyGPS.location.lat(), 6) + ", " + String(tinyGPS.location.lng(), 6) + ". Request: " + intention + "\"}\n";
  payload += "]\n}";

  int httpResponseCode = http.POST(payload);
  String response = http.getString();
  http.end();

  if (httpResponseCode == 200) {
    JsonDocument doc;
    deserializeJson(doc, response);
    String jsonContent = doc["choices"][0]["message"]["content"].as<String>();
    
    JsonDocument routeDoc;
    deserializeJson(routeDoc, jsonContent);
    JsonArray routeArray = routeDoc["route"].as<JsonArray>();

    totalWaypoints = 0;
    currentWaypointIndex = 0;

    for (JsonObject wp : routeArray) {
      
      if (totalWaypoints < MAX_WAYPOINTS) {
        currentRoute[totalWaypoints].lat = wp["lat"].as<double>();
        currentRoute[totalWaypoints].lng = wp["lng"] | wp["long"].as<double>();
        totalWaypoints++;
      }
    }

    routeCompleteDrawn = false;


    isNavigating = true;
    return true;
  }

  return false;
}
