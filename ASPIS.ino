#include <SPI.h>
#include <SD.h>
#include <DHT.h>
#include <Wire.h> 
#include <LiquidCrystal_I2C.h>

#define DHTPIN 4
#define DHTTYPE DHT22
#define DHT_VCC 5          
const int FAN_RELAY = 2;    
const int PUMP_RELAY = 3;   
const int SD_CS = 10;
const int SOIL_A = A0;

// --- TIMING ---
unsigned long lastDHTRead = 0;
const unsigned long dhtInterval = 1000;    
unsigned long lastSDLog = 0;
const unsigned long sdInterval = 300000;   
unsigned long lastLCDRefresh = 0;
const unsigned long lcdRefreshInterval = 3000; 

// --- OFFSET RESTART TIMER ---
unsigned long lastDHTRestart = 0;
const unsigned long dhtRestartInterval = 60000; 

float t = 0; float h = 0; int avgVwc = 0;
String pumpSt = "OFF"; String fanSt = "OFF";

LiquidCrystal_I2C lcd(0x27, 16, 2); 
DHT dht(DHTPIN, DHTTYPE);

void setup() {
  pinMode(FAN_RELAY, OUTPUT); pinMode(PUMP_RELAY, OUTPUT); pinMode(DHT_VCC, OUTPUT);
  digitalWrite(FAN_RELAY, HIGH); digitalWrite(PUMP_RELAY, HIGH); 
  digitalWrite(DHT_VCC, HIGH); // Power ON at start

  Wire.begin();
  Wire.setWireTimeout(3000, true); 
  lcd.init(); lcd.backlight();
  dht.begin();
  
  if (SD.begin(SD_CS)) {
    File f = SD.open("DATA.CSV", FILE_WRITE);
    if(f) { f.println("Elapsed_Time,Temp_C,RH_Pct,VWC_Pct,Fan_Act,Pump_Act"); f.close(); }
  }
  lcd.clear();
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. PHYSICAL RESTART (Every 1 Minute)
  if (currentMillis - lastDHTRestart >= dhtRestartInterval) {
    lastDHTRestart = currentMillis;
    digitalWrite(DHT_VCC, LOW);  
    delay(1000); // Power cut                 
    digitalWrite(DHT_VCC, HIGH); 
    dht.begin();                 
  }

  // 2. INSTANT CONTROLS
  avgVwc = constrain(map(analogRead(SOIL_A), 1023, 200, 0, 100), 0, 100);
  if (avgVwc < 30) { digitalWrite(PUMP_RELAY, LOW); pumpSt = "ON "; } 
  else if (avgVwc > 55) { digitalWrite(PUMP_RELAY, HIGH); pumpSt = "OFF"; }

  // 3. OFFSET DATA ACQUISITION
  // We wait until 10 seconds AFTER the restart to take a reading
  if (currentMillis - lastDHTRestart >= 10000 && currentMillis - lastDHTRead >= dhtInterval) {
      float nt = dht.readTemperature(); 
      float nh = dht.readHumidity();
      
      // Update variables ONLY if data is not 0 and not NaN
      if (!isnan(nt) && nt > 0.5) t = nt; 
      if (!isnan(nh) && nh > 0.5) h = nh;
      
      lastDHTRead = currentMillis;
  }

  if (t > 32.0 && t != 0) { digitalWrite(FAN_RELAY, LOW); fanSt = "ON "; } 
  else { digitalWrite(FAN_RELAY, HIGH); fanSt = "OFF"; }

  // 4. LCD REFRESH
  if (currentMillis - lastLCDRefresh >= lcdRefreshInterval) {
    lastLCDRefresh = currentMillis;
    lcd.setCursor(0, 0);
    lcd.print("T:"); lcd.print(t, 1); lcd.print("C H:"); lcd.print(h, 0); lcd.print("%");
    lcd.setCursor(0, 1);
    lcd.print("VWC:"); lcd.print(avgVwc); lcd.print("% P:"); lcd.print(pumpSt);
  }

  // 5. SD LOGGING (5 Minutes)
  if (currentMillis - lastSDLog >= sdInterval) {
    lastSDLog = currentMillis;
    unsigned long s = currentMillis / 1000;
    File df = SD.open("DATA.CSV", FILE_WRITE);
    if (df) {
      if((s/3600) < 10) df.print("0"); df.print(s/3600); df.print(":");
      if(((s/60)%60) < 10) df.print("0"); df.print((s/60)%60); df.print(":");
      if((s%60) < 10) df.print("0"); df.print(s%60);
      df.print(","); df.print(t); df.print(","); df.print(h);
      df.print(","); df.print(avgVwc); df.print(","); df.print(fanSt);
      df.print(","); df.println(pumpSt);
      df.close();
    }
  }
}