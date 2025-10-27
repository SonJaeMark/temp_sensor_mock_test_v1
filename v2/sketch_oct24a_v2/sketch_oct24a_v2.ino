/**
 * @file esp32_temp_websocket.ino
 * @brief ESP32 mock temperature WebSocket server with recording control.
 *
 * Features:
 * - Connects to Wi-Fi using WiFiManager (no hardcoded credentials)
 * - Hosts WebSocket server at /ws for browser-based clients
 * - Sends mock temperature every 1s
 * - Responds to frontend commands:
 *      "test"          → reply { "status": "ok" }
 *      "start_record"  → begin saving temperature readings
 *      "end_record"    → stop recording
 *      "get_record"    → send full recorded dataset
 *
 * @note Static IP is set to 192.168.1.200 for consistent frontend access.
 * @author 
 * Mark Jayson Lanuzo
 * @date 2025-10-25
 */

#include <WiFiManager.h>           ///< Manages Wi-Fi configuration via captive portal
#include <ESPAsyncWebServer.h>     ///< Asynchronous HTTP and WebSocket server
#include <AsyncTCP.h>              ///< Required TCP library
#include <ArduinoJson.h>           ///< For creating/sending JSON messages
#include <vector>                  ///< To store recorded temperature data

// -------------------- GLOBAL OBJECTS --------------------
AsyncWebServer server(80);         ///< Web server running on port 80
AsyncWebSocket ws("/ws");          ///< WebSocket endpoint: ws://<IP>/ws

unsigned long lastSendTime = 0;    ///< Timestamp for last send interval
bool isRecording = false;          ///< Flag to indicate active recording
std::vector<float> recordedData;   ///< Stores recorded temperature values

// -------------------- MOCK TEMP GENERATOR --------------------
/**
 * @brief Simulates a temperature reading between 24°C and 30°C.
 * @return float Mock temperature value.
 */
float getMockTemperature() {
  return 24.0 + (random(0, 600) / 10.0);
}

// -------------------- DATA SENDER --------------------
/**
 * @brief Sends a JSON message to all connected WebSocket clients.
 * @param key   The JSON key to send.
 * @param value The JSON value (string form).
 */
void broadcastMessage(const char* key, const char* value) {
  StaticJsonDocument<100> doc;
  doc[key] = value;
  String json;
  serializeJson(doc, json);
  ws.textAll(json);
}

/**
 * @brief Sends the current temperature to all connected WebSocket clients.
 */
void sendTemperatureToClients() {
  float temp = getMockTemperature();

  // If recording is active, store each reading
  if (isRecording) {
    recordedData.push_back(temp);
  }

  // Prepare JSON message: {"temperature": value}
  StaticJsonDocument<100> doc;
  doc["temperature"] = temp;

  String json;
  serializeJson(doc, json);
  ws.textAll(json);

  Serial.printf("📤 Sent temperature: %.2f°C%s\n", temp, isRecording ? " (recording)" : "");
}

// -------------------- COMMAND HANDLER --------------------
/**
 * @brief Handles incoming WebSocket messages (commands from frontend).
 * 
 * Supported commands:
 * - "test"          → Responds with { "status": "ok" }
 * - "start_record"  → Begins saving temperature readings
 * - "end_record"    → Stops recording
 * - "get_record"    → Sends all recorded readings as JSON array
 */
void handleClientCommand(AsyncWebSocketClient *client, const char *msg) {
  String message = String(msg);

  if (message == "test") {
    // Test connection
    StaticJsonDocument<50> doc;
    doc["status"] = "ok";
    String json;
    serializeJson(doc, json);
    client->text(json);
    Serial.println("✅ Test connection OK");
  } 
  else if (message == "start_record") {
    isRecording = true;
    recordedData.clear();
    client->text("{\"recording\":\"started\"}");
    Serial.println("🎬 Recording started...");
  } 
  else if (message == "end_record") {
    isRecording = false;
    client->text("{\"recording\":\"stopped\"}");
    Serial.println("⏹️ Recording stopped.");
  } 
  else if (message == "get_record") {
    // Convert recorded data to JSON array
    StaticJsonDocument<1024> doc;
    JsonArray arr = doc.createNestedArray("data");
    for (float val : recordedData) {
      arr.add(val);
    }
    String json;
    serializeJson(doc, json);
    client->text(json);
    Serial.println("📤 Sent recorded data.");
  } 
  else {
    client->text("{\"error\":\"unknown command\"}");
    Serial.printf("⚠️ Unknown command: %s\n", msg);
  }
}

// -------------------- WEBSOCKET EVENTS --------------------
/**
 * @brief Handles connection, disconnection, and incoming WebSocket data.
 */
void onWebSocketEvent(AsyncWebSocket *server, AsyncWebSocketClient *client,
                      AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    Serial.printf("🔗 Client connected: %u\n", client->id());
  } 
  else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("❌ Client disconnected: %u\n", client->id());
  } 
  else if (type == WS_EVT_DATA) {
    data[len] = 0;  // Null terminate
    Serial.printf("📩 Received from client: %s\n", (char *)data);
    handleClientCommand(client, (char *)data);
  }
}

// -------------------- SETUP --------------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n🚀 Starting WiFiManager + WebSocket mock test...");

  randomSeed(analogRead(0));

  WiFiManager wm;

  // Optional: clear saved credentials
  // wm.resetSettings();

  // Configure static IP (for frontend consistency)
  IPAddress staticIP(192, 168, 1, 200);
  IPAddress gateway(192, 168, 1, 1);
  IPAddress subnet(255, 255, 255, 0);
  IPAddress dns(8, 8, 8, 8);
  wm.setSTAStaticIPConfig(staticIP, gateway, subnet, dns);

  // Attempt to connect or start config portal
  bool res = wm.autoConnect("ESP32-Setup", "12345678");
  if (!res) {
    Serial.println("❌ Failed to connect or timeout occurred.");
    return;
  }

  Serial.println("✅ Connected!");
  Serial.print("📡 IP Address: ");
  Serial.println(WiFi.localIP());

  // Attach WebSocket handler
  ws.onEvent(onWebSocketEvent);
  server.addHandler(&ws);

  // Simple test HTTP route
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", "ESP32 WebSocket active at /ws");
  });

  // Start server
  server.begin();
  Serial.println("🌐 WebSocket server started on port 80 at /ws");
}

// -------------------- LOOP --------------------
void loop() {
  ws.cleanupClients();

  if (millis() - lastSendTime > 1000) {
    sendTemperatureToClients();
    lastSendTime = millis();
  }
}
