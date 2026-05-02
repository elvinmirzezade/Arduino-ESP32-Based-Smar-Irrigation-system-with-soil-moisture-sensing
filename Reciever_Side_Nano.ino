#include <SoftwareSerial.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>

// -------------------- PINS --------------------
#define LORA_RX   10
#define LORA_TX   11
#define LORA_AUX   2

#define MOSFET1    5
#define MOSFET2    6

#define RGB_GREEN  4
#define RGB_RED    9
#define RGB_BLUE  12

#define SOIL1_PIN    A0
#define SOIL2_PIN    A1
#define SOIL3_PIN    A2
#define FLOAT_SWITCH  3

// -------------------- Calibration --------------------
#define SOIL_DRY  600
#define SOIL_WET  300

// -------------------- Objects --------------------
SoftwareSerial LoRaSerial(LORA_RX, LORA_TX);
Adafruit_AHTX0 aht;

// -------------------- STATES --------------------
int ch1State = 0;
int ch2State = 0;
String incomingBuffer = "";

unsigned long lastReceiveTime = 0;
const unsigned long TIMEOUT_MS = 10000;
bool radioConnected = false;

// -------------------- AUTO MODE --------------------
bool autoMode = false;

int autoTempThresh = 50;
int autoHumThresh  = 50;
int autoSoilThresh = 50;
int autoDurHours   = 1;

unsigned long autoActiveStart = 0;
unsigned long autoPauseStart  = 0;
bool autoInActiveCycle        = false;

// -------------------- RGB --------------------
void setLedConnected() {
  digitalWrite(RGB_GREEN, HIGH);
  digitalWrite(RGB_RED,   LOW);
  digitalWrite(RGB_BLUE,  LOW);
}

void setLedDisconnected() {
  digitalWrite(RGB_GREEN, LOW);
  digitalWrite(RGB_RED,   HIGH);
  digitalWrite(RGB_BLUE,  LOW);
}

// -------------------- Soil --------------------
int readSoilPercent(int pin) {
  int raw = analogRead(pin);
  int pct = map(raw, SOIL_DRY, SOIL_WET, 0, 100);
  return constrain(pct, 0, 100);
}

// -------------------- MOSFET helpers --------------------
void setPump(bool on) {
  digitalWrite(MOSFET1, on ? HIGH : LOW);
  Serial.print("Pump: "); Serial.println(on ? "ON" : "OFF");
}

void setHumidifier(bool on) {
  digitalWrite(MOSFET2, on ? HIGH : LOW);
  Serial.print("Humidifier: "); Serial.println(on ? "ON" : "OFF");
}

// -------------------- AUTO LOGIC --------------------
void runAutoLogic() {
  unsigned long durMs = (unsigned long)autoDurHours * 3600000UL;
  unsigned long now   = millis();

  if (autoInActiveCycle) {
    if (now - autoActiveStart >= durMs) {
      setPump(false);
      setHumidifier(false);
      autoInActiveCycle = false;
      autoPauseStart    = now;
      Serial.println("Auto: Active cycle done. Pausing...");
    }
  } else {
    if (now - autoPauseStart >= durMs) {
      sensors_event_t humEvent, tempEvent;
      aht.getEvent(&humEvent, &tempEvent);

      float temp = tempEvent.temperature;
      float hum  = humEvent.relative_humidity;
      int   soil = (readSoilPercent(SOIL1_PIN) +
                    readSoilPercent(SOIL2_PIN) +
                    readSoilPercent(SOIL3_PIN)) / 3;

      Serial.println("--- Auto Check ---");
      Serial.print("Temp: ");  Serial.print(temp);
      Serial.print(" Thresh: "); Serial.println(autoTempThresh);
      Serial.print("Hum: ");   Serial.print(hum);
      Serial.print(" Thresh: "); Serial.println(autoHumThresh);
      Serial.print("Soil: ");  Serial.print(soil);
      Serial.print(" Thresh: "); Serial.println(autoSoilThresh);

      bool needPump       = false;
      bool needHumidifier = false;

      if (soil < autoSoilThresh) {
        needPump = true;
        Serial.println("Trigger: Soil dry → Pump ON");
      }
      if (hum < autoHumThresh) {
        needHumidifier = true;
        Serial.println("Trigger: Humidity low → Humidifier ON");
      }
      if (temp > autoTempThresh) {
        needPump       = true;
        needHumidifier = true;
        Serial.println("Trigger: Temp high → Pump + Humidifier ON");
      }

      if (needPump || needHumidifier) {
        setPump(needPump);
        setHumidifier(needHumidifier);
        autoInActiveCycle = true;
        autoActiveStart   = now;
        Serial.print("Auto: Active cycle started for ");
        Serial.print(autoDurHours);
        Serial.println(" hour(s)");
      } else {
        autoPauseStart = now;
        Serial.println("Auto: All OK. No action needed.");
      }
    }
  }
}

// -------------------- Send sensor data --------------------
// Format: temp,hum,soil1,soil2,soil3,water
void sendSensorData() {
  sensors_event_t humidity, temp;
  aht.getEvent(&humidity, &temp);

  int soil1 = readSoilPercent(SOIL1_PIN);
  int soil2 = readSoilPercent(SOIL2_PIN);
  int soil3 = readSoilPercent(SOIL3_PIN);
  int water = digitalRead(FLOAT_SWITCH);   // 1 = water present, 0 = empty

  while (digitalRead(LORA_AUX) == LOW) delay(10);

  String payload = String(temp.temperature, 2) + "," +
                   String(humidity.relative_humidity, 2) + "," +
                   String(soil1) + "," +
                   String(soil2) + "," +
                   String(soil3) + "," +
                   String(water);

  LoRaSerial.println(payload);

  Serial.print("Sent: ");
  Serial.println(payload);
}

// -------------------- Parse incoming CSV --------------------
void parseData(String data) {
  data.trim();

  int values[6] = {0, 0, 0, 0, 0, 0};
  int idx   = 0;
  int start = 0;

  for (int i = 0; i <= (int)data.length(); i++) {
    if (i == (int)data.length() || data[i] == ',') {
      if (idx < 6) {
        values[idx] = data.substring(start, i).toInt();
        idx++;
      }
      start = i + 1;
    }
  }

  if (idx < 2) {
    Serial.println("Parse error: not enough values");
    return;
  }

  lastReceiveTime = millis();
  if (!radioConnected) {
    radioConnected = true;
    setLedConnected();
    Serial.println("Radio: Connected");
  }

  if (idx >= 6) {
    autoTempThresh = values[2];
    autoHumThresh  = values[3];
    autoSoilThresh = values[4];
    autoDurHours   = max(1, values[5]);

    Serial.println("Thresholds updated:");
    Serial.print("  Temp:  "); Serial.println(autoTempThresh);
    Serial.print("  Hum:   "); Serial.println(autoHumThresh);
    Serial.print("  Soil:  "); Serial.println(autoSoilThresh);
    Serial.print("  Dur:   "); Serial.println(autoDurHours);
  }

  bool isManualCommand = (values[0] != 0 || values[1] != 0);

  if (isManualCommand || !autoMode) {
    autoMode = false;
    autoInActiveCycle = false;

    ch1State = values[0];
    ch2State = values[1];
    setPump(ch1State);
    setHumidifier(ch2State);

    Serial.println("Mode: Manual");
  } else {
    autoMode = true;
    autoInActiveCycle = false;
    autoPauseStart    = 0;
    Serial.println("Mode: Automatic");
  }

  sendSensorData();
}

// -------------------- SETUP --------------------
void setup() {
  Serial.begin(115200);
  LoRaSerial.begin(9600);

  pinMode(LORA_AUX,     INPUT);
  pinMode(FLOAT_SWITCH, INPUT_PULLUP);
  pinMode(MOSFET1,      OUTPUT);
  pinMode(MOSFET2,      OUTPUT);
  pinMode(RGB_GREEN,    OUTPUT);
  pinMode(RGB_RED,      OUTPUT);
  pinMode(RGB_BLUE,     OUTPUT);

  digitalWrite(MOSFET1, LOW);
  digitalWrite(MOSFET2, LOW);
  setLedDisconnected();

  Wire.begin();
  aht.begin();

  Serial.println("Receiver ready. Waiting for LoRa data...");
}

// -------------------- LOOP --------------------
void loop() {
  if (radioConnected && (millis() - lastReceiveTime > TIMEOUT_MS)) {
    radioConnected = false;
    setLedDisconnected();
    Serial.println("Radio: Disconnected (timeout)");
  }

  if (autoMode) {
    runAutoLogic();
  }

  while (LoRaSerial.available()) {
    char c = LoRaSerial.read();
    if (c == '\n') {
      if (incomingBuffer.length() > 0) {
        Serial.print("Received: ");
        Serial.println(incomingBuffer);
        parseData(incomingBuffer);
        incomingBuffer = "";
      }
    } else if (c != '\r') {
      incomingBuffer += c;
    }
  }
}