#include <WiFi.h>
#include <WebServer.h>

#define LORA_RX 18
#define LORA_TX 17
#define LORA_AUX 16

HardwareSerial LoRaSerial(2);

const char* ssid = "ASOIU";
const char* password = "12345678";

WebServer server(80);

// -------------------- Real values --------------------
float currentTemp = 25.0;
float currentHum = 60.0;
int soil1 = 40;
int soil2 = 50;
int soil3 = 60;
int tankLevel = 70;
bool radioConnected = false;
unsigned long lastLoRaReceive = 0;

// -------------------- STATES --------------------
int ch1State = 0;
int ch2State = 0;

int autoTempThreshold = 50;
int autoHumThreshold = 50;
int autoSoilThreshold = 50;
int autoDurationHours = 1;

String incomingBuffer = "";

// -------------------- LoRa SEND FUNCTION --------------------
void sendLoRaList() {
  String data = "";

  data += String(ch1State) + ",";
  data += String(ch2State) + ",";
  data += String(autoTempThreshold) + ",";
  data += String(autoHumThreshold) + ",";
  data += String(autoSoilThreshold) + ",";
  data += String(autoDurationHours);

  LoRaSerial.println(data);

  Serial.println("LoRa SENT:");
  Serial.println(data);
}

// -------------------- Parse incoming sensor data --------------------
// Expected format from Nano: temp,humidity
void parseSensorData(String data) {
  data.trim();

  int commaIndex = data.indexOf(',');
  if (commaIndex <= 0) {
    Serial.println("Invalid sensor packet");
    return;
  }

  String tempStr = data.substring(0, commaIndex);
  String humStr  = data.substring(commaIndex + 1);

  currentTemp = tempStr.toFloat();
  currentHum  = humStr.toFloat();

  radioConnected = true;
  lastLoRaReceive = millis();

  Serial.print("Updated Temp: ");
  Serial.println(currentTemp);
  Serial.print("Updated Humidity: ");
  Serial.println(currentHum);
}

// -------------------- HTML (YOUR ORIGINAL HTML, ONLY JS updateData CHANGED) --------------------
const char htmlPage[] PROGMEM = R"====(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
  <title>Smart Irrigation System</title>

  <style>
    * {
      box-sizing: border-box;
      -webkit-tap-highlight-color: transparent;
    }

    html, body {
      margin: 0;
      padding: 0;
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Arial, sans-serif;
      background: linear-gradient(135deg, #4da3ff 0%, #1cc7f2 100%);
      color: #1f1f1f;
      touch-action: manipulation;
      min-height: 100%;
    }

    body {
      min-height: 100vh;
    }

    .wrapper {
      max-width: 920px;
      margin: 0 auto;
      padding: 20px 16px 30px;
    }

    .header {
      text-align: center;
      color: #ffffff;
      margin-bottom: 18px;
    }

    .header h1 {
      margin: 0;
      font-size: 2.1rem;
      line-height: 1.2;
      font-weight: 700;
    }

    .header p {
      margin: 10px 0 0;
      font-size: 1rem;
      opacity: 0.96;
    }

    .card {
      background: rgba(245, 248, 250, 0.94);
      border-radius: 24px;
      padding: 22px;
      margin-bottom: 18px;
      box-shadow: 0 10px 28px rgba(0,0,0,0.10);
    }

    .section-title {
      font-size: 1rem;
      color: #5b6570;
      margin-bottom: 10px;
      font-weight: 500;
    }

    .value-big {
      font-size: 2rem;
      font-weight: 700;
      line-height: 1.1;
    }

    .env-grid {
      display: grid;
      grid-template-columns: repeat(2, 1fr);
      gap: 18px;
    }

    .status-line {
      display: flex;
      align-items: center;
      gap: 10px;
      flex-wrap: wrap;
      font-size: 1.15rem;
    }

    .status-badge {
      font-weight: 700;
    }

    .connected {
      color: #2dbc67;
    }

    .disconnected {
      color: #e04646;
    }

    .soil-container {
      display: flex;
      gap: 14px;
      margin-top: 8px;
      margin-bottom: 12px;
    }

    .soil-bar {
      flex: 1;
      height: 170px;
      background: #dcdcdc;
      border-radius: 18px;
      overflow: hidden;
      position: relative;
    }

    .soil-fill {
      position: absolute;
      left: 0;
      bottom: 0;
      width: 100%;
      height: 0%;
      background: #31b25f;
      transition: height 0.3s ease;
    }

    .avg-text {
      font-size: 1rem;
      font-weight: 700;
    }

    .tank-bar {
      width: 100%;
      height: 30px;
      background: #dcdcdc;
      border-radius: 999px;
      overflow: hidden;
      margin-top: 10px;
      margin-bottom: 8px;
    }

    .tank-fill {
      width: 0%;
      height: 100%;
      background: #10c851;
      transition: width 0.3s ease;
    }

    .tank-value {
      font-size: 1rem;
      font-weight: 700;
    }

    .control-row {
      display: flex;
      align-items: center;
      flex-wrap: wrap;
      gap: 10px;
      margin-bottom: 16px;
      font-size: 1rem;
    }

    .device-label {
      min-width: 145px;
      font-weight: 500;
    }

    .device-state {
      min-width: 42px;
      font-weight: 700;
    }

    .btn {
      border: none;
      border-radius: 14px;
      padding: 12px 22px;
      font-size: 1rem;
      font-weight: 600;
      cursor: pointer;
      color: #ffffff;
      transition: opacity 0.2s ease, transform 0.05s ease;
      touch-action: manipulation;
    }

    .btn:active {
      transform: scale(0.98);
    }

    .btn-on {
      background: #0aa315;
    }

    .btn-off {
      background: #ff1b1b;
    }

    .btn-mode {
      background: #2f5cf0;
      width: 100%;
      margin-top: 8px;
      margin-bottom: 10px;
    }

    .btn-send {
      background: #059b00;
      width: 100%;
      margin-top: 12px;
    }

    .disabled {
      opacity: 0.45;
      pointer-events: none;
    }

    .mode-line {
      font-size: 1.05rem;
      font-weight: 700;
    }

    .auto-panel {
      display: none;
    }

    .auto-panel.show {
      display: block;
    }

    .slider-group {
      margin-bottom: 18px;
    }

    .slider-label {
      font-size: 1.05rem;
      font-weight: 500;
      margin-bottom: 8px;
    }

    .slider {
      width: 100%;
      accent-color: #1f7cff;
    }

    .send-status {
      margin-top: 12px;
      font-size: 0.98rem;
      font-weight: 600;
      color: #187b1f;
      min-height: 20px;
    }

    .duration-options {
      display: flex;
      gap: 10px;
      flex-wrap: wrap;
      margin-top: 8px;
    }

    .dur-btn {
      flex: 1;
      min-width: 52px;
      border: 2px solid #1f7cff;
      border-radius: 12px;
      padding: 10px 6px;
      font-size: 0.95rem;
      font-weight: 700;
      background: #ffffff;
      color: #1f7cff;
      cursor: pointer;
      text-align: center;
      transition: background 0.15s, color 0.15s;
      touch-action: manipulation;
    }

    .dur-btn.active {
      background: #1f7cff;
      color: #ffffff;
    }

    .dur-btn:active {
      transform: scale(0.97);
    }

    @media (max-width: 700px) {
      .header h1 {
        font-size: 1.8rem;
      }

      .header p {
        font-size: 0.95rem;
      }

      .card {
        padding: 18px;
        border-radius: 22px;
      }

      .soil-bar {
        height: 140px;
      }

      .env-grid {
        grid-template-columns: 1fr;
        gap: 12px;
      }

      .device-label {
        min-width: 120px;
      }

      .btn {
        padding: 11px 18px;
      }
    }
  </style>
</head>
<body>
  <div class="wrapper">
    <div class="header">
      <h1>Smart Irrigation System</h1>
      <p>Azerbaijan State Oil and Industry University</p>
    </div>

    <div class="card">
      <div class="status-line">
        <span>Radio Status:</span>
        <span id="radioStatus" class="status-badge connected">Connected</span>
      </div>
    </div>

    <div class="card">
      <div class="env-grid">
        <div>
          <div class="section-title">Temperature</div>
          <div class="value-big" id="temp">25 C</div>
        </div>
        <div>
          <div class="section-title">Humidity</div>
          <div class="value-big" id="hum">60%</div>
        </div>
      </div>
    </div>

    <div class="card">
      <div class="section-title">Soil Moisture</div>
      <div class="soil-container">
        <div class="soil-bar"><div class="soil-fill" id="s1"></div></div>
        <div class="soil-bar"><div class="soil-fill" id="s2"></div></div>
        <div class="soil-bar"><div class="soil-fill" id="s3"></div></div>
      </div>
      <div class="avg-text">Average: <span id="soilAvg">50%</span></div>
    </div>

    <div class="card">
      <div class="section-title">Water Tank</div>
      <div class="tank-bar">
        <div class="tank-fill" id="tank"></div>
      </div>
      <div class="tank-value" id="tankText">50%</div>
    </div>

    <div class="card">
      <div style="font-size: 1.1rem; font-weight: 700; margin-bottom: 14px;">Control</div>

      <div class="control-row">
        <span class="device-label">Water Pump:</span>
        <span class="device-state" id="ch1Status">OFF</span>
        <button class="btn btn-on control-btn" onclick="setCh(1,1)">ON</button>
        <button class="btn btn-off control-btn" onclick="setCh(1,0)">OFF</button>
      </div>

      <div class="control-row" style="margin-bottom: 10px;">
        <span class="device-label">Humidifier:</span>
        <span class="device-state" id="ch2Status">OFF</span>
        <button class="btn btn-on control-btn" onclick="setCh(2,1)">ON</button>
        <button class="btn btn-off control-btn" onclick="setCh(2,0)">OFF</button>
      </div>

      <button class="btn btn-mode" id="modeBtn" onclick="toggleMode()">Switch to Automatic</button>
      <div class="mode-line">Mode: <span id="modeText">Manual</span></div>
    </div>

    <div class="card auto-panel" id="autoPanel">
      <div style="font-size: 1.1rem; font-weight: 700; margin-bottom: 16px;">Automatic Thresholds</div>

      <div class="slider-group">
        <div class="slider-label">Temp: <span id="tVal">50</span>%</div>
        <input type="range" min="0" max="100" value="50" class="slider" id="tempSlider">
      </div>

      <div class="slider-group">
        <div class="slider-label">Humidity: <span id="hVal">50</span>%</div>
        <input type="range" min="0" max="100" value="50" class="slider" id="humSlider">
      </div>

      <div class="slider-group">
        <div class="slider-label">Soil: <span id="sVal">50</span>%</div>
        <input type="range" min="0" max="100" value="50" class="slider" id="soilSlider">
      </div>

      <div class="slider-group">
        <div class="slider-label">Run Duration</div>
        <div class="duration-options">
          <div class="dur-btn active" onclick="selectDuration(this, 1)">1 hr</div>
          <div class="dur-btn" onclick="selectDuration(this, 3)">3 hrs</div>
          <div class="dur-btn" onclick="selectDuration(this, 6)">6 hrs</div>
          <div class="dur-btn" onclick="selectDuration(this, 12)">12 hrs</div>
          <div class="dur-btn" onclick="selectDuration(this, 24)">24 hrs</div>
        </div>
      </div>

      <button class="btn btn-send" onclick="sendThresholds()">Send</button>
      <div class="send-status" id="sendStatus"></div>
    </div>
  </div>

  <script>
    var autoMode = false;
    var selectedDuration = 1;

    function selectDuration(el, hours) {
      selectedDuration = hours;
      var buttons = document.querySelectorAll(".dur-btn");
      for (var i = 0; i < buttons.length; i++) {
        buttons[i].classList.remove("active");
      }
      el.classList.add("active");
    }

    function toggleMode() {
      autoMode = !autoMode;

      document.getElementById("modeText").innerText = autoMode ? "Automatic" : "Manual";
      document.getElementById("modeBtn").innerText = autoMode ? "Switch to Manual" : "Switch to Automatic";

      var buttons = document.querySelectorAll(".control-btn");
      for (var i = 0; i < buttons.length; i++) {
        if (autoMode) {
          buttons[i].classList.add("disabled");
        } else {
          buttons[i].classList.remove("disabled");
        }
      }

      var panel = document.getElementById("autoPanel");
      if (autoMode) {
        panel.classList.add("show");
      } else {
        panel.classList.remove("show");
        document.getElementById("sendStatus").innerText = "";
      }
    }

    function setCh(ch, val) {
      if (autoMode) return;

      document.getElementById("ch" + ch + "Status").innerText = val ? "ON" : "OFF";

      fetch("/setch?ch=" + ch + "&val=" + val)
        .then(response => response.text())
        .then(data => {
          console.log(data);
        })
        .catch(error => {
          console.log("Channel send error:", error);
        });
    }

    document.getElementById("tempSlider").oninput = function() {
      document.getElementById("tVal").innerText = this.value;
    };

    document.getElementById("humSlider").oninput = function() {
      document.getElementById("hVal").innerText = this.value;
    };

    document.getElementById("soilSlider").oninput = function() {
      document.getElementById("sVal").innerText = this.value;
    };

    function updateData() {
      fetch("/data")
        .then(response => response.json())
        .then(data => {
          var t = data.temp;
          var h = data.hum;

          document.getElementById("temp").innerText = t + " C";
          document.getElementById("hum").innerText = h + "%";

          var soilValues = [data.soil1, data.soil2, data.soil3];
          for (var i = 1; i <= 3; i++) {
            document.getElementById("s" + i).style.height = soilValues[i - 1] + "%";
          }

          var avg = Math.round((soilValues[0] + soilValues[1] + soilValues[2]) / 3);
          document.getElementById("soilAvg").innerText = avg + "%";

          var tank = data.tank;
          document.getElementById("tank").style.width = tank + "%";
          document.getElementById("tankText").innerText = tank + "%";

          document.getElementById("ch1Status").innerText = data.ch1 ? "ON" : "OFF";
          document.getElementById("ch2Status").innerText = data.ch2 ? "ON" : "OFF";

          var statusEl = document.getElementById("radioStatus");
          statusEl.innerText = data.connected ? "Connected" : "Disconnected";
          statusEl.className = "status-badge " + (data.connected ? "connected" : "disconnected");
        })
        .catch(error => {
          console.log("Fetch error:", error);
          var statusEl = document.getElementById("radioStatus");
          statusEl.innerText = "Disconnected";
          statusEl.className = "status-badge disconnected";
        });
    }

    function sendThresholds() {
      var temp = document.getElementById("tempSlider").value;
      var hum = document.getElementById("humSlider").value;
      var soil = document.getElementById("soilSlider").value;
      var dur = selectedDuration;

      fetch("/send?temp=" + temp + "&hum=" + hum + "&soil=" + soil + "&dur=" + dur)
        .then(response => response.text())
        .then(data => {
          document.getElementById("sendStatus").innerText =
            "Thresholds sent (" + dur + " hr" + (dur > 1 ? "s" : "") + ")";
          console.log("Sent:", data);
        })
        .catch(error => {
          document.getElementById("sendStatus").innerText = "Send failed";
          console.log("Send error:", error);
        });
    }

    updateData();
    setInterval(updateData, 2000);

    var lastTouchEnd = 0;
    document.addEventListener("touchend", function(event) {
      var now = new Date().getTime();
      if (now - lastTouchEnd <= 300) {
        event.preventDefault();
      }
      lastTouchEnd = now;
    }, { passive: false });
  </script>
</body>
</html>
)====";

// -------------------- HANDLERS --------------------
void handleRoot() {
  server.send_P(200, "text/html", htmlPage);
}

void handleData() {
  if (millis() - lastLoRaReceive > 5000) {
    radioConnected = false;
  }

  String json = "{";
  json += "\"temp\":" + String(currentTemp, 2) + ",";
  json += "\"hum\":" + String(currentHum, 2) + ",";
  json += "\"soil1\":" + String(soil1) + ",";
  json += "\"soil2\":" + String(soil2) + ",";
  json += "\"soil3\":" + String(soil3) + ",";
  json += "\"tank\":" + String(tankLevel) + ",";
  json += "\"connected\":" + String(radioConnected ? "true" : "false") + ",";
  json += "\"ch1\":" + String(ch1State) + ",";
  json += "\"ch2\":" + String(ch2State);
  json += "}";

  server.send(200, "application/json", json);
}

void handleSend() {
  if (server.hasArg("temp")) {
    autoTempThreshold = server.arg("temp").toInt();
  }
  if (server.hasArg("hum")) {
    autoHumThreshold = server.arg("hum").toInt();
  }
  if (server.hasArg("soil")) {
    autoSoilThreshold = server.arg("soil").toInt();
  }
  if (server.hasArg("dur")) {
    autoDurationHours = server.arg("dur").toInt();
  }

  Serial.println("=================================");
  Serial.println("AUTO MODE THRESHOLDS RECEIVED");
  Serial.print("Temp: "); Serial.println(autoTempThreshold);
  Serial.print("Hum: "); Serial.println(autoHumThreshold);
  Serial.print("Soil: "); Serial.println(autoSoilThreshold);
  Serial.print("Duration: "); Serial.println(autoDurationHours);
  Serial.println("=================================");

  sendLoRaList();

  server.send(200, "text/plain", "OK");
}

void handleSetCh() {
  int ch = server.arg("ch").toInt();
  int val = server.arg("val").toInt();

  if (ch == 1) ch1State = val;
  if (ch == 2) ch2State = val;

  Serial.print("Manual control -> Channel ");
  Serial.print(ch);
  Serial.print(": ");
  Serial.println(val ? "ON" : "OFF");

  sendLoRaList();

  server.send(200, "text/plain", "CH OK");
}

// -------------------- SETUP --------------------
void setup() {
  Serial.begin(115200);

  LoRaSerial.begin(9600, SERIAL_8N1, LORA_RX, LORA_TX);
  pinMode(LORA_AUX, INPUT);

  WiFi.softAP(ssid, password);

  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/send", handleSend);
  server.on("/setch", handleSetCh);
  server.on("/data", handleData);

  server.begin();

  Serial.println("HTTP server started");
}

// -------------------- LOOP --------------------
void loop() {
  while (LoRaSerial.available()) {
    char c = LoRaSerial.read();

    if (c == '\n') {
      if (incomingBuffer.length() > 0) {
        Serial.print("Received from LoRa: ");
        Serial.println(incomingBuffer);
        parseSensorData(incomingBuffer);
        incomingBuffer = "";
      }
    } else if (c != '\r') {
      incomingBuffer += c;
    }
  }

  server.handleClient();
}