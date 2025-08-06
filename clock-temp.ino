#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "DHT.h"

#define BUTTON_PIN_OUT 33  // OutTemp
#define BUTTON_PIN_IN 32  // InTemp
#define DHTPin 25  // DHT 25

// Initialize DHT sensor.
DHT dht(DHTPin, DHT11);   

const char* ssid = "SSID";
const char* password = "PASSWORD";

const char* apiUrl = "http://api.weatherapi.com/v1/current.json?key=API_KEY=CITY&aqi=no";

// Segment pins A-G
const int segmentPins[8] = {2, 4, 5, 18, 19, 21, 22}; // A, B, C, D, E, F, G
// Digit control pins (common anode)
const int digitPins[4] = {13, 12, 14, 27}; // DIG1 to DIG4

// Digits 0–9 segment encoding (common anode: 1 = OFF, 0 = ON)
const byte digitSegments[10] = {
// .GFEDCBA 
  B01000000, // 0
  B01111001, // 1
  B00100100, // 2
  B00110000, // 3
  B00011001, // 4
  B00010010, // 5
  B00000010, // 6
  B01111000, // 7
  B00000000, // 8
  B00010000  // 9
};

const byte fiSegments[2] {
  B00001110, // F
  B01111001  // I
};

// Timing variables
uint8_t hours = 12;
uint8_t minutes = 34;
uint8_t seconds = 0;
unsigned long lastSecond = 0;
unsigned long lastBlink = 0;

// wifi timeout variables
unsigned long wifiStart = millis();
const unsigned long wifiTimeout = 15000; // 10 seconds

// Outside Temp variables
uint8_t outTempD1 = 0;
uint8_t outTempD2 = 0;

// Outside humidity variables
uint8_t outHumD1 = 0;
uint8_t outHumD2 = 0;


// Inside Temp variables
uint8_t inTempD1 = 0;
uint8_t inTempD2 = 0;

// Inside humidity variables
uint8_t inHumD1 = 0;
uint8_t inHumD2 = 0;


 // Controls the colon blinking
bool blinkColon = false; 

uint8_t displayDigits[4] = {0, 0, 0, 0}; // Digits to display
uint8_t tempDisplayDigits[2] = {0, 0}; // Temp Digits to display
uint8_t humDisplayDigits[2] = {0, 0}; // Hum Digits to display

void setup() {

  // segments pinmode
  for (uint8_t i = 0; i < 8; i++) {
    pinMode(segmentPins[i], OUTPUT);
    digitalWrite(segmentPins[i], HIGH); // Turn OFF segment (common anode)
  }

  // digits pinMode
  for (uint8_t i = 0; i < 4; i++) {
    pinMode(digitPins[i], OUTPUT);
    digitalWrite(digitPins[i], LOW); // Deactivate digit
  }

  // DP pinmode
  pinMode(23, OUTPUT); // DP
  digitalWrite(23, HIGH); // Turn colon OFF initially

  // inside and outside pinModes
  pinMode(BUTTON_PIN_OUT, INPUT_PULLUP);
  pinMode(BUTTON_PIN_IN, INPUT_PULLUP);

  // dht init and pinMode
  pinMode(DHTPin, INPUT);
  dht.begin();    


  Serial.begin(115200);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {

    showFI();

    if (millis() - wifiStart > wifiTimeout) {
      break;  // Exit loop after 10 seconds
    }
  }

  fetchTimeFromAPI();  // Sync once on boot

  lastBlink = millis();
  lastSecond = millis();

  updateDisplayDigits(); // Initialize display

}

void loop() {

  unsigned long currentTime = millis();

  if (digitalRead(BUTTON_PIN_OUT) == LOW) {  // button pressed
    clearDigits();
    fetchOutTempFromAPI();  // fetch from your API
    displayTemperature();   // show temp on display
  }

  if (digitalRead(BUTTON_PIN_IN) == LOW) {  // button pressed
    clearDigits();
    measureInsideTemp();  // measure the temp from dht sensor
    displayTemperature();   // show temp on display
  }

  // Update seconds every 1000ms (exactly 1 second)
  if (currentTime - lastSecond >= 1000) {
    
    seconds++;

    if (seconds >= 60) {
      minutes++;
      seconds = 0;
      if (minutes >= 60) {
        minutes = 0;
        hours++;
        if (hours >= 24) {
          hours = 0;
        }
      }
    }
    
    // Update display only when time changes
    updateDisplayDigits();
  
    lastSecond = currentTime;
  }
  

  // Blink colon every 500ms
  if (currentTime - lastBlink >= 500) {
    blinkColon = !blinkColon;
    displayColon();
    lastBlink = currentTime;
  }


    // Continuously refresh all 4 digits for multiplexing
  for (uint8_t i = 0; i < 4; i++) {
    showDigit(i, displayDigits[i]);
    delay(2); // Short multiplexing delay
  }
  
}

void displayColon() {
  digitalWrite(23, blinkColon ? LOW : HIGH);
}

// Updates displayDigits[] from hours and minutes
void updateDisplayDigits() {
  displayDigits[0] = hours / 10;
  displayDigits[1] = hours % 10;
  displayDigits[2] = minutes / 10;
  displayDigits[3] = minutes % 10;
}

void showDigit(uint8_t digitIndex, uint8_t number) {

  // Turn off all digits first
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(digitPins[i], LOW); // Deactivate all digits
  }
  
  // Set segment states for the number
  byte segments = digitSegments[number];
  for (uint8_t i = 0; i < 8; i++) {
    bool isOn = !(segments & (1 << i)); // invert for common anode
    digitalWrite(segmentPins[i], isOn ? LOW : HIGH);
  }

  // Enable only the current digit
  digitalWrite(digitPins[digitIndex], HIGH); // Activate current digit
}

void fetchTimeFromAPI() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(apiUrl);
    int httpCode = http.GET();

    if (httpCode == 200) {
      String payload = http.getString();

      StaticJsonDocument<512> doc;
      DeserializationError err = deserializeJson(doc, payload);
      if (!err) {
        String localtime = doc["location"]["localtime"];
        
        uint8_t hour = localtime.substring(11, 13).toInt();
        uint8_t minute = localtime.substring(14, 16).toInt();
        uint8_t second = localtime.substring(17, 19).toInt();

        // Update your global variables
        hours = hour;
        minutes = minute;
        seconds = second;

      } 
    }
    http.end();
  }
}

void fetchOutTempFromAPI() {
  if (WiFi.status() == WL_CONNECTED) {

    HTTPClient http;
    http.begin(apiUrl);
    int httpCode = http.GET();

    if (httpCode == 200) {
      String payload = http.getString();

      StaticJsonDocument<512> doc;
      DeserializationError err = deserializeJson(doc, payload);
      if (!err) {
        float outTemp = doc["current"]["temp_c"];
        float outHum = doc["current"]["humidity"];

        uint8_t tempInt = (uint8_t)outTemp;
        uint8_t humInt = (uint8_t)outHum;

        // Update your global variables
        outTempD1 = tempInt / 10;
        outTempD2 = tempInt % 10;

         // Update your global variables
        outHumD1 = humInt / 10;
        outHumD2 = humInt % 10;

        tempDisplayDigits[0] = outTempD1;
        tempDisplayDigits[1] = outTempD2;

        humDisplayDigits[0] = outHumD1;
        humDisplayDigits[1] = outHumD2;

      } 
    }
    http.end();
  }
}

void measureInsideTemp() {

  float temp = dht.readTemperature(); // Gets the values of the temperature
  float humidity = dht.readHumidity(); // Gets the values of the humidity 

  uint8_t tempInt = (uint8_t)temp;
  uint8_t humInt = (uint8_t)humidity;

  // Update your global variables
  inTempD1 = tempInt / 10;
  inTempD2 = tempInt % 10;

  // Update your global variables
  inHumD1 = humInt / 10;
  inHumD2 = humInt % 10;


  tempDisplayDigits[0] = inTempD1;
  tempDisplayDigits[1] = inTempD2;

  humDisplayDigits[0] = inHumD1;
  humDisplayDigits[1] = inHumD2;
  
}

void displayTemperature() {

  clearDigits();

  unsigned long showUntil = millis() + 5000;
  while (millis() < showUntil) {
    for (uint8_t i = 0; i < 3; i++) {
      if (i == 2) {
        showC();
        delay(2); // Short multiplexing delay
      } else {
        showDigit(i, tempDisplayDigits[i]);
        delay(2); // Short multiplexing delay
      }
    }
  }

  clearDigits();

  while (millis() < showUntil + 5000) {
    for (uint8_t i = 0; i < 3; i++) {
      if (i == 2) {
        showH();
        delay(2); // Short multiplexing delay
      } else {
        showDigit(i, humDisplayDigits[i]);
        delay(2); // Short multiplexing delay
      }
    }
  }

  for (uint8_t j = 0; j < 2; j++) {
    tempDisplayDigits[j] = 0;
    humDisplayDigits[j] = 0;
  }
}

void showC() {
    // Turn off all digits first
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(digitPins[i], LOW); // Deactivate all digits
  }
  
  for (uint8_t i = 0; i < 8; i++) {
    bool isOn = !(B01000110 & (1 << i)); // invert for common anode
    digitalWrite(segmentPins[i], isOn ? LOW : HIGH);
  }

  // Enable only the current digit
  digitalWrite(digitPins[3], HIGH); // Activate current digit
}

void showH() {
    // Turn off all digits first
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(digitPins[i], LOW); // Deactivate all digits
  }
  
  for (uint8_t i = 0; i < 8; i++) {
    bool isOn = !(B00001001 & (1 << i)); // invert for common anode
    digitalWrite(segmentPins[i], isOn ? LOW : HIGH);
  }

  // Enable only the current digit
  digitalWrite(digitPins[3], HIGH); // Activate current digit
}

void showFI() {

  for (uint8_t c = 0; c < 2; c++) {
     
    // Turn off all digits first
    for (uint8_t j = 0; j < 4; j++) {
      digitalWrite(digitPins[j], LOW); // Deactivate all digits
    }
    
    for (uint8_t i = 0; i < 8; i++) {
      bool isOn = !(fiSegments[c] & (1 << i)); // invert for common anode
      digitalWrite(segmentPins[i], isOn ? LOW : HIGH);
    }

    // Enable only the current digit
    digitalWrite(digitPins[c], HIGH); // Activate current digit
    delay(2); 
  }
}

void clearDigits() {
   // Turn off all digits first
    for (uint8_t j = 0; j < 4; j++) {
      digitalWrite(digitPins[j], LOW); // Deactivate all digits
    }
}

