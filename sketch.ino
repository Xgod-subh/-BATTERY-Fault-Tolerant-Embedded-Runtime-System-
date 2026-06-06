#define BLYNK_TEMPLATE_ID "TMPL37cxBqtRD"
#define BLYNK_TEMPLATE_NAME "Fault Tolerant Embedded Runtime System"
#define BLYNK_AUTH_TOKEN "0T_GWl6SXMBpp9ul8-y_ytn8IwwQulzM"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

char ssid[] = "Wokwi-GUEST";
char pass[] = "";

#define POT_PIN      34
#define BUTTON_PIN   27
#define GREEN_LED    18
#define RED_LED      19

LiquidCrystal_I2C lcd(0x27, 16, 2);

// Runtime Modes
enum RuntimeMode {
  NORMAL,
  DEGRADED,
  FAILSAFE,
  SHUTDOWN
};

RuntimeMode currentMode = NORMAL;

// Fault Log
String faultLog[20];
int logIndex = 0;

// ADC Monitoring
float previousVoltage = 0;
unsigned long lastVoltageChange = 0;

// Timers
unsigned long lcdTimer = 0;
unsigned long blinkTimer = 0;
unsigned long blynkTimer = 0;

bool greenBlinkState = false;

// Fault Flags
bool sensorFault = false;
bool invalidReadingFault = false;
bool frozenADCFault = false;
bool relayMismatchFault = false;

// ------------------------------------------------

float readVoltage() {
  int adc = analogRead(POT_PIN);
  return (adc / 4095.0) * 3.3;
}

// ------------------------------------------------

void logFault(String fault) {

  if (logIndex < 20) {

    faultLog[logIndex] =
      String(millis() / 1000) + "s " + fault;

    Serial.println(faultLog[logIndex]);

    logIndex++;
  }
}

// ------------------------------------------------

void updateFaults(float voltage) {

  // Sensor Disconnect Simulation
  sensorFault = (digitalRead(BUTTON_PIN) == LOW);

  // Invalid Reading
  invalidReadingFault =
      (voltage < 0.05 || voltage > 3.25);

  // Frozen ADC Detection
  if (abs(voltage - previousVoltage) > 0.02) {

    previousVoltage = voltage;
    lastVoltageChange = millis();
  }

  frozenADCFault =
      (millis() - lastVoltageChange > 5000);

  // Relay Mismatch Simulation
  relayMismatchFault =
      (sensorFault && frozenADCFault);
}

// ------------------------------------------------

void determineMode() {

  if (relayMismatchFault) {

    currentMode = SHUTDOWN;
  }

  else if (invalidReadingFault ||
           frozenADCFault) {

    currentMode = FAILSAFE;
  }

  else if (sensorFault) {

    currentMode = DEGRADED;
  }

  else {

    currentMode = NORMAL;
  }
}

// ------------------------------------------------

String getModeString() {

  switch (currentMode) {

    case NORMAL:
      return "NORMAL";

    case DEGRADED:
      return "DEGRADED";

    case FAILSAFE:
      return "FAILSAFE";

    case SHUTDOWN:
      return "SHUTDOWN";
  }

  return "UNKNOWN";
}

// ------------------------------------------------

String getActiveFault() {

  if (relayMismatchFault)
    return "RELAY_MISMATCH";

  if (invalidReadingFault)
    return "INVALID_READING";

  if (frozenADCFault)
    return "ADC_FROZEN";

  if (sensorFault)
    return "SENSOR_DISCONNECT";

  return "NONE";
}

// ------------------------------------------------

void updateLCD(float voltage) {

  if (millis() - lcdTimer < 500)
    return;

  lcdTimer = millis();

  lcd.clear();

  switch (currentMode) {

    case NORMAL:

      lcd.setCursor(0, 0);
      lcd.print("MODE:NORMAL");

      lcd.setCursor(0, 1);
      lcd.print("V:");
      lcd.print(voltage, 2);

      break;

    case DEGRADED:

      lcd.setCursor(0, 0);
      lcd.print("MODE:DEGRADED");

      lcd.setCursor(0, 1);
      lcd.print("SENSOR LOST");

      break;

    case FAILSAFE:

      lcd.setCursor(0, 0);
      lcd.print("MODE:FAILSAFE");

      lcd.setCursor(0, 1);

      if (invalidReadingFault)
        lcd.print("INVALID ADC");
      else
        lcd.print("ADC FROZEN");

      break;

    case SHUTDOWN:

      lcd.setCursor(0, 0);
      lcd.print("MODE:SHUTDOWN");

      lcd.setCursor(0, 1);
      lcd.print("SERVICE REQD");

      break;
  }
}

// ------------------------------------------------

void updateLEDs() {

  switch (currentMode) {

    case NORMAL:

      digitalWrite(GREEN_LED, HIGH);
      digitalWrite(RED_LED, LOW);

      break;

    case DEGRADED:

      digitalWrite(RED_LED, LOW);

      if (millis() - blinkTimer > 500) {

        blinkTimer = millis();

        greenBlinkState = !greenBlinkState;

        digitalWrite(GREEN_LED,
                     greenBlinkState);
      }

      break;

    case FAILSAFE:

      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, HIGH);

      break;

    case SHUTDOWN:

      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, HIGH);

      break;
  }
}

// ------------------------------------------------

void updateBlynk(float voltage) {

  if (millis() - blynkTimer < 1000)
    return;

  blynkTimer = millis();

  Blynk.virtualWrite(V0, voltage);

  Blynk.virtualWrite(V1,
                     getModeString());

  Blynk.virtualWrite(V2,
                     getActiveFault());

  Blynk.virtualWrite(V3,
                     logIndex);

  if (currentMode == NORMAL)
    Blynk.virtualWrite(V4,
                       "RECOVERED");
  else
    Blynk.virtualWrite(V4,
                       "NOT RECOVERED");

  if (invalidReadingFault)
    Blynk.virtualWrite(V5,
                       "INVALID");

  else if (frozenADCFault)
    Blynk.virtualWrite(V5,
                       "FROZEN");

  else
    Blynk.virtualWrite(V5,
                       "HEALTHY");

  if (sensorFault)
    Blynk.virtualWrite(V6,
                       "DISCONNECTED");
  else
    Blynk.virtualWrite(V6,
                       "CONNECTED");
}

// ------------------------------------------------

void setup() {

  Serial.begin(115200);

  pinMode(BUTTON_PIN,
          INPUT_PULLUP);

  pinMode(GREEN_LED,
          OUTPUT);

  pinMode(RED_LED,
          OUTPUT);

  lcd.init();
  lcd.backlight();

  Blynk.begin(BLYNK_AUTH_TOKEN,
              ssid,
              pass);

  lastVoltageChange = millis();

  lcd.setCursor(0, 0);
  lcd.print("Runtime System");

  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  delay(1500);

  lcd.clear();
}

// ------------------------------------------------

void loop() {

  Blynk.run();

  float voltage = readVoltage();

  updateFaults(voltage);

  determineMode();

  updateLEDs();

  updateLCD(voltage);

  updateBlynk(voltage);

  static bool prevSensor = false;
  static bool prevInvalid = false;
  static bool prevFrozen = false;
  static bool prevRelay = false;

  if (sensorFault && !prevSensor)
    logFault("SENSOR_DISCONNECT");

  if (invalidReadingFault &&
      !prevInvalid)
    logFault("INVALID_READING");

  if (frozenADCFault &&
      !prevFrozen)
    logFault("ADC_FROZEN");

  if (relayMismatchFault &&
      !prevRelay)
    logFault("RELAY_MISMATCH");

  prevSensor = sensorFault;
  prevInvalid = invalidReadingFault;
  prevFrozen = frozenADCFault;
  prevRelay = relayMismatchFault;
}