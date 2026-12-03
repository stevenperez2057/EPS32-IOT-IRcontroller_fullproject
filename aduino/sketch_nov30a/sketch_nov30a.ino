#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <IRremote.hpp>

constexpr char WIFI_SSID[] = "YOUR_2.4_GHZ_WIFI_NAME";
constexpr char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";

constexpr uint8_t OUTPUT_PIN = 23;
constexpr uint8_t AM2302_PIN = 27;
constexpr uint8_t IR_RX_PIN = 32;
constexpr uint8_t IR_TX_PIN = 33;
constexpr unsigned long SENSOR_INTERVAL_MS = 2500;

WebServer server(80);
DHT am2302(AM2302_PIN, DHT22);

bool outputOn = false;
bool sensorValid = false;
float temperatureC = 0.0f;
float humidityPct = 0.0f;
unsigned long lastSensorRead = 0;

decode_type_t irProtocol = UNKNOWN;
uint16_t irAddress = 0;
uint16_t irCommand = 0;

bool serverStarted = false;
bool wasConnected = false;

const char DASHBOARD[] = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 IoT Control</title>
  <style>
    body { font: 16px system-ui; max-width: 36rem; margin: 2rem auto;
           padding: 0 1rem; }
    section { border: 1px solid #aaa; border-radius: .75rem;
              padding: 1rem; margin: 1rem 0; }
    button { font: inherit; padding: .55rem .9rem; margin-right: .4rem; }
  </style>
</head>
<body>
  <h1>ESP32 IoT Control</h1>
  <section>
    <h2>GPIO23 output</h2>
    <p id="output">Reading output state…</p>
    <button onclick="sendCommand('/gpio/on')">ON</button>
    <button onclick="sendCommand('/gpio/off')">OFF</button>
  </section>
  <section>
    <h2>AM2302 sensor</h2>
    <p id="sensor">Waiting for a sensor reading…</p>
  </section>
  <section>
    <h2>Infrared remote</h2>
    <p id="ir">Press a button on your NEC or NEC2 remote.</p>
    <button id="irSend" onclick="sendCommand('/ir/send')" disabled>
      Send captured IR command
    </button>
  </section>
  <p id="message" role="status"></p>

  <script>
    const byId = (id) => document.getElementById(id);

    async function refresh() {
      try {
        const response = await fetch('/status', {cache: 'no-store'});
        if (!response.ok) throw new Error('Status request failed');
        const state = await response.json();

        byId('output').textContent = state.output_on ? 'ON' : 'OFF';
        byId('sensor').textContent = state.sensor_valid
          ? `${state.temperature_c.toFixed(1)} °C | ${state.humidity_pct.toFixed(1)} % RH`
          : 'AM2302 reading unavailable';

        byId('ir').textContent = state.ir_ready
          ? `${state.ir_protocol} · Address 0x${state.ir_address.toString(16)} · Command 0x${state.ir_command.toString(16)}`
          : 'Press a button on your NEC or NEC2 remote.';
        byId('irSend').disabled = !state.ir_ready;
        return true;
      } catch {
        byId('irSend').disabled = true;
        byId('message').textContent = 'Cannot reach the ESP32.';
        return false;
      }
    }

    async function sendCommand(path) {
      try {
        const response = await fetch(path, {method: 'POST'});
        const message = await response.text();
        if (!response.ok) throw new Error(message);
        if (await refresh()) byId('message').textContent = message;
      } catch (error) {
        byId('message').textContent = error.message;
      }
    }

    async function pollStatus() {
      await refresh();
      setTimeout(pollStatus, 2500);
    }

    pollStatus();
  </script>
</body>
</html>
)HTML";

void setOutput(bool on) {
  digitalWrite(OUTPUT_PIN, on ? HIGH : LOW);
  outputOn = on;
}

void readSensor() {
  const unsigned long now = millis();
  if (now - lastSensorRead < SENSOR_INTERVAL_MS) {
    return;
  }
  lastSensorRead = now;

  const float humidity = am2302.readHumidity();
  const float temperature = am2302.readTemperature();
  sensorValid = !isnan(humidity) && !isnan(temperature);

  if (sensorValid) {
    temperatureC = temperature;
    humidityPct = humidity;
    Serial.printf("AM2302: %.1f C, %.1f %% RH\n", temperatureC, humidityPct);
  } else {
    Serial.println("AM2302 read failed. Check wiring and pull-up.");
  }
}

void captureIr() {
  if (!IrReceiver.decode()) {
    return;
  }

  const auto& data = IrReceiver.decodedIRData;
  constexpr uint8_t ignoredFlags = IRDATA_FLAGS_IS_REPEAT |
      IRDATA_FLAGS_WAS_OVERFLOW | IRDATA_FLAGS_PARITY_FAILED;

  if (!(data.flags & ignoredFlags)) {
    IrReceiver.printIRResultShort(&Serial);

    if (data.protocol == NEC || data.protocol == NEC2) {
      irProtocol = data.protocol;
      irAddress = data.address;
      irCommand = data.command;
      Serial.println("IR command saved.");
    }
  }

  IrReceiver.resume();
}

bool replayIr() {
  if (irProtocol == UNKNOWN) {
    return false;
  }

  // Pause reception while our own IR LED is transmitting.
  IrReceiver.stop();
  if (irProtocol == NEC2) {
    IrSender.sendNEC2(irAddress, irCommand, 0);
  } else {
    IrSender.sendNEC(irAddress, irCommand, 0);
  }
  IrReceiver.start();

  Serial.println("IR command transmitted.");
  return true;
}

void sendStatus() {
  char temperature[20] = "null";
  char humidity[20] = "null";
  if (sensorValid) {
    snprintf(temperature, sizeof(temperature), "%.1f", temperatureC);
    snprintf(humidity, sizeof(humidity), "%.1f", humidityPct);
  }

  const char* protocol = "";
  if (irProtocol == NEC) {
    protocol = "NEC";
  } else if (irProtocol == NEC2) {
    protocol = "NEC2";
  }

  char json[256];
  snprintf(json, sizeof(json),
           "{\"output_on\":%s,\"sensor_valid\":%s,"
           "\"temperature_c\":%s,\"humidity_pct\":%s,"
           "\"ir_ready\":%s,\"ir_protocol\":\"%s\","
           "\"ir_address\":%u,\"ir_command\":%u}",
           outputOn ? "true" : "false", sensorValid ? "true" : "false",
           temperature, humidity, irProtocol != UNKNOWN ? "true" : "false",
           protocol, static_cast<unsigned>(irAddress),
           static_cast<unsigned>(irCommand));

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);

  pinMode(OUTPUT_PIN, OUTPUT);
  setOutput(false);

  am2302.begin();
  lastSensorRead = millis();
  IrReceiver.begin(IR_RX_PIN, DISABLE_LED_FEEDBACK);
  IrSender.begin(IR_TX_PIN);

  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html; charset=utf-8", DASHBOARD);
  });
  server.on("/status", HTTP_GET, sendStatus);

  server.on("/gpio/on", HTTP_POST, []() {
    setOutput(true);
    server.send(200, "text/plain", "GPIO23 is ON.");
  });

  server.on("/gpio/off", HTTP_POST, []() {
    setOutput(false);
    server.send(200, "text/plain", "GPIO23 is OFF.");
  });

  server.on("/ir/send", HTTP_POST, []() {
    if (replayIr()) {
      server.send(200, "text/plain", "IR command transmitted.");
    } else {
      server.send(409, "text/plain", "Capture an NEC or NEC2 command first.");
    }
  });

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("Connecting to Wi-Fi...");
}

void loop() {
  captureIr();
  readSensor();

  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    if (!serverStarted) {
      server.begin();
      serverStarted = true;
    }
    Serial.print("Open http://");
    Serial.println(WiFi.localIP());
  }
  wasConnected = connected;

  if (connected) {
    server.handleClient();
  }
  delay(1);
}