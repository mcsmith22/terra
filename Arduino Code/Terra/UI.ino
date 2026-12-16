unsigned long lastHeartbeat = 0;
int heartbeatInterval = 1000;
int lastDistance = -1;
String lastRelativeDirection = "";
bool routeCompleteDrawn = false;

void showPendingScreen() {
  tft.fillScreen(GC9A01A_BLACK);
  tft.drawBitmap(0, 0, pending, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE); 
}

void printSensorData() {
  Wire.beginTransmission(0x60);
  Wire.write(2); 
  Wire.endTransmission(false);
  Wire.requestFrom((uint16_t)0x60, (uint8_t)2, true);
  int heading = 0;
  if (Wire.available() >= 2) {
    heading = ((Wire.read() << 8) + Wire.read()) / 10;
  }

  // print sensor data
  Serial.print("[BACKGROUND SENSORS] ");
  
  if (tinyGPS.location.isValid()) {
    Serial.print("LAT: "); Serial.print(tinyGPS.location.lat(), 6);
    Serial.print(" | LNG: "); Serial.print(tinyGPS.location.lng(), 6);
  } else {
    Serial.print("GPS: Searching for satellites...");
  }
  
  Serial.print(" | COMPASS: ");
  Serial.print(heading);
  Serial.println(" deg");
}

void updateNavigationDashboard() {
  
  // if all waypoints reached
  if (currentWaypointIndex >= totalWaypoints) {
    if (!routeCompleteDrawn) {
      tft.fillScreen(GC9A01A_BLACK);
      tft.setCursor(50, 100);
      tft.setTextColor(GC9A01A_GREEN);
      tft.println("ROUTE");
      tft.println("  COMPLETE");

      routeCompleteDrawn = true;
    }

    isNavigating = false;
    return;

  }

  double targetLat = currentRoute[currentWaypointIndex].lat;
  double targetLng = currentRoute[currentWaypointIndex].lng;
  
  // dist and angle calculations
  double distanceToTarget = tinyGPS.distanceBetween(tinyGPS.location.lat(), tinyGPS.location.lng(), targetLat, targetLng);
  double bearingToTarget = tinyGPS.courseTo(tinyGPS.location.lat(), tinyGPS.location.lng(), targetLat, targetLng);

  // read compass
  Wire.beginTransmission(0x60);
  Wire.write(2); 
  Wire.endTransmission(false);
  Wire.requestFrom((uint16_t)0x60, (uint8_t)2, true);
  int currentHeading = 0;
  
  if (Wire.available() >= 2) {
    currentHeading = ((Wire.read() << 8) + Wire.read()) / 10;
  }

  int stableDist = constrain((int)distanceToTarget, 15, 100);
  heartbeatInterval = map(stableDist, 15, 100, 300, 2000);

  if (millis() - lastHeartbeat >= heartbeatInterval) {
    drv.setWaveform(0, 1);
    drv.setWaveform(1, 0);
    drv.go();
    lastHeartbeat = millis();

  }

  // when dist <15m move on
  if (distanceToTarget < 15.0) {
    currentWaypointIndex++;
    // haptic buzz at stop
    drv.setWaveform(0, 1);
    drv.setWaveform(1, 0);
    drv.go();
    return; 

  }

  // arrows
  int relativeAngle = (int) (bearingToTarget - currentHeading + 360) % 360;
  
  String currentDir = getCardinalDirection(relativeAngle);

  if (currentDir != lastRelativeDirection) {
    
    if (currentDir == "N") {
      tft.drawBitmap(0, 0, arrow_N, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "NE") {
      tft.drawBitmap(0, 0, arrow_NE, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "E") {
      tft.drawBitmap(0, 0, arrow_E, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "SE") {
      tft.drawBitmap(0, 0, arrow_SE, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "S") {
      tft.drawBitmap(0, 0, arrow_S, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "SW") {
      tft.drawBitmap(0, 0, arrow_SW, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "W") {
      tft.drawBitmap(0, 0, arrow_W, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    } 
    else if (currentDir == "NW") {
      tft.drawBitmap(0, 0, arrow_NW, 240, 240, GC9A01A_BLACK, GC9A01A_WHITE);
    }

    lastRelativeDirection = currentDir;
    lastDistance = -1;
  }

  int currentDist = (int)distanceToTarget;
  if (currentDist != lastDistance) {

    tft.fillRect(70, 200, 100, 30, GC9A01A_BLACK); 
    
    tft.setCursor(70, 200);
    tft.setTextColor(GC9A01A_CYAN);
    tft.setTextSize(2);
    tft.print(currentDist);
    tft.print(" meters");
    lastDistance = currentDist;
  }
}

String getCardinalDirection(int heading) {
  if (heading >= 338 || heading < 23)  return "N";
  if (heading >= 23  && heading < 68)  return "NE";
  if (heading >= 68  && heading < 113) return "E";
  if (heading >= 113 && heading < 158) return "SE";
  if (heading >= 158 && heading < 203) return "S";
  if (heading >= 203 && heading < 248) return "SW";
  if (heading >= 248 && heading < 293) return "W";
  if (heading >= 293 && heading < 338) return "NW";
  return "?"; 
}
