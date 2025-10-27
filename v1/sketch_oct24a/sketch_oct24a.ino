/**
 * @file esp32_temp_websocket.ino
 * @brief ESP32 temperature mock sensor sending readings via WebSocket to a web client.
 *
 * This code demonstrates how to:
 * - Connect the ESP32 to Wi-Fi using WiFiManager (no hardcoded credentials)
 * - Start an asynchronous WebSocket server on port 80
 * - Generate and send mock temperature readings every second
 * - Allow a web frontend to connect and receive temperature updates in real time
 *
 * @note The static IP is set to 192.168.1.200 for predictable access.
 * @author 
 * Mark Jayson Lanuzo
 * @date 2025-10-25
 */

#include <WiFiManager.h>           ///< Manages Wi-Fi configuration via captive portal
#include <ESPAsyncWebServer.h>     ///< Asynchronous HTTP and WebSocket server
#include <AsyncTCP.h>              ///< TCP library required for ESPAsyncWebServer
#include <ArduinoJson.h>           ///< Used for creating and sending JSON payloads

// -------------------- GLOBAL OBJECTS --------------------
AsyncWebServer server(80);         ///< Web server running on port 80 (default HTTP port)
AsyncWebSocket ws("/ws");          ///< WebSocket endpoint available at ws://<IP>/ws

unsigned long lastSendTime = 0;    ///< Tracks last temperature send time (ms)

/**
 * @brief Generates a mock temperature reading.
 * @return Random float between 24.0°C and 30.0°C.
 */
float getMockTemperature() {
  return 24.0 + (random(0, 600) / 10.0); // Simulate small variations in temperature
}

/**
 * @brief Handles WebSocket events (connect, disconnect, and incoming data).
 *
 * @param server Pointer to the AsyncWebSocket server instance.
 * @param client Pointer to the connected WebSocket client.
 * @param type   Type of WebSocket event.
 * @param arg    Additional event arguments.
 * @param data   Incoming data (if any).
 * @param len    Length of the data received.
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
    // Null-terminate incoming data for printing
    data[len] = 0;
    Serial.printf("📩 Message from client: %s\n", (char *)data);
  }
}

/**
 * @brief Sends the current mock temperature to all connected WebSocket clients.
 */
void sendTemperatureToClients() {
  float temp = getMockTemperature();

  // Create a small JSON object: {"temperature": value}
  StaticJsonDocument<100> doc;
  doc["temperature"] = temp;
  
  String json;
  serializeJson(doc, json);

  // Broadcast to all WebSocket clients
  ws.textAll(json);

  Serial.printf("📤 Sent temperature: %.2f°C\n", temp);
}

/**
 * @brief Arduino setup function.
 * Initializes Wi-Fi, WebSocket, and web server.
 */
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nStarting WiFiManager + WebSocket mock test...");

  randomSeed(analogRead(0)); // Seed for random temperature generation

  WiFiManager wm;
  // wm.resetSettings(); // Uncomment if you need to clear previous Wi-Fi settings

  // Configure static IP to make it easier for frontend connection
  IPAddress staticIP(192, 168, 1, 200);
  IPAddress gateway(192, 168, 1, 1);
  IPAddress subnet(255, 255, 255, 0);
  IPAddress dns(8, 8, 8, 8);
  wm.setSTAStaticIPConfig(staticIP, gateway, subnet, dns);

  // Start WiFiManager portal if no saved Wi-Fi credentials
  bool res = wm.autoConnect("ESP32-Setup", "12345678");
  if (!res) {
    Serial.println("❌ Failed to connect or timeout occurred.");
    return;
  }

  Serial.println("✅ Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  // Initialize WebSocket and assign event handler
  ws.onEvent(onWebSocketEvent);
  server.addHandler(&ws);

  // Simple HTTP GET endpoint for testing
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", "ESP32 WebSocket running at /ws");
  });

  // Start the server
  server.begin();
  Serial.println("🌐 WebSocket server started on port 80 at /ws");
}

/**
 * @brief Arduino loop function.
 * Cleans up disconnected WebSocket clients and sends data every 1 second.
 */
void loop() {
  ws.cleanupClients(); // Free memory for disconnected clients

  if (millis() - lastSendTime > 1000) { // Send every 1 second
    sendTemperatureToClients();
    lastSendTime = millis();
  }
}
