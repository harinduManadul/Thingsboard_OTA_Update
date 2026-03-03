#include <Arduino.h>
#include <WiFi.h>
#include <ThingsBoard.h>
#include <Arduino_MQTT_Client.h>
#include <OTA_Firmware_Update.h>
#include <OTA_Update_Callback.h>
#include <Arduino_ESP32_Updater.h>
#include <esp_ota_ops.h>
#include <Update.h>

//led timer
unsigned long led_timer_start;

// WiFi credentials
const char* ssid = "AndroidAP";
const char* password = "hoshimimiyabi";

// ThingsBoard server details
const char* thingsboardServer = "eu.thingsboard.cloud";  // or your ThingsBoard server IP
const char* accessToken = "9eSTuaICxLz5TcNKy72q";    // Replace with your device token

// Initialize ThingsBoard client with increased buffer sizes
WiFiClient wifiClient;
Arduino_MQTT_Client mqttClient(wifiClient);
constexpr uint16_t MAX_MESSAGE_SIZE = 256U;  // Increased from default 64
ThingsBoard tb(mqttClient, MAX_MESSAGE_SIZE, MAX_MESSAGE_SIZE);  // receive_buffer, send_buffer

// Create OTA Firmware Update Handler
OTA_Firmware_Update<> otaUpdate;

// Create ESP32 Updater
Arduino_ESP32_Updater updater;

// Firmware version info
const char* CURRENT_FIRMWARE_TITLE = "esp32_ota";
const char* CURRENT_FIRMWARE_VERSION = "1.0.0";

// Set to true when you want to enable OTA updates from ThingsBoard
bool ENABLE_OTA_UPDATES = true;  // Change to true when you configure OTA in ThingsBoard

// Periodic check interval (in milliseconds) - default 5 minutes
const unsigned long OTA_CHECK_INTERVAL = 5 * 60 * 1000;  // 5 minutes
unsigned long lastOTACheck = 0;

// Firmware validation flag
boolean firmwareValidated = false;

// Callback when OTA update finishes
void onOTAUpdateFinished(bool success) {
  Serial.println(success ? "OTA Update successful! Rebooting..." : "OTA Update failed!");
  if (success) {
    delay(2000);
    ESP.restart();
  }
}

// Callback for OTA update progress
void onOTAProgress(size_t current, size_t total) {
  Serial.printf("OTA Progress: %d/%d (%d%%)\n", current, total, (current * 100) / total);
}

// Callback before OTA update starts
void onOTAUpdateStarting() {
  Serial.println("OTA Update starting...");
  // You can stop any background tasks here
}

// Global OTA callback (needs to persist)
OTA_Update_Callback otaCallback(
  CURRENT_FIRMWARE_TITLE,
  CURRENT_FIRMWARE_VERSION,
  &updater,
  onOTAUpdateFinished,
  onOTAProgress,
  onOTAUpdateStarting
);

// Check and handle OTA partition state on boot
void checkOTARollbackStatus() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t ota_state;
  
  if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
    Serial.println("\n=== OTA Partition Status ===");
    Serial.printf("Running partition: %s\n", running->label);
    
    switch (ota_state) {
      case ESP_OTA_IMG_NEW:
        Serial.println("Status: NEW - First boot after OTA update");
        Serial.println("Firmware not yet validated!");
        Serial.println("Will validate on successful connection...");
        break;
      case ESP_OTA_IMG_PENDING_VERIFY:
        Serial.println("Status: PENDING - Waiting for validation");
        Serial.println("Firmware not yet validated!");
        break;
      case ESP_OTA_IMG_VALID:
        Serial.println("Status: VALID - Firmware validated");
        Serial.println("This firmware is stable and won't rollback");
        firmwareValidated = true;
        break;
      case ESP_OTA_IMG_INVALID:
        Serial.println("Status: INVALID - Firmware marked bad");
        Serial.println("This shouldn't happen!");
        break;
      case ESP_OTA_IMG_ABORTED:
        Serial.println("Status: ABORTED - Update was cancelled");
        break;
      default:
        Serial.println("Status: UNDEFINED");
        break;
    }
    Serial.println("===========================\n");
    
    // Check if we rolled back from a bad update
    esp_ota_img_states_t last_state;
    const esp_partition_t *last_invalid = esp_ota_get_last_invalid_partition();
    if (last_invalid != NULL) {
      Serial.println("ROLLBACK DETECTED!");
      Serial.printf("Previous firmware in partition '%s' failed and was rolled back\n", last_invalid->label);
      Serial.println("Current firmware is the stable version\n");
    }
  }
}

// Mark current firmware as valid (call after successful operation)
void validateFirmware() {
  if (!firmwareValidated) {
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;
    
    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
      if (ota_state == ESP_OTA_IMG_PENDING_VERIFY || ota_state == ESP_OTA_IMG_NEW) {
        Serial.println("\nFirmware validation successful!");
        Serial.println("Marking current firmware as VALID...");
        
        if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
          Serial.println("Firmware marked as valid - Rollback disabled");
          Serial.println("This firmware version is now stable\n");
          firmwareValidated = true;
          
          // Send validation status to ThingsBoard
          tb.sendTelemetryData("fw_validated", true);
        } else {
          Serial.println("Failed to mark firmware as valid");
        }
      } else if (ota_state == ESP_OTA_IMG_VALID) {
        // Firmware already valid, just set the flag
        firmwareValidated = true;
      }
    }
  }
}

// Function to manually check for firmware updates
void checkForFirmwareUpdate() {
  Serial.println("[OTA] Checking for firmware updates...");
  if (otaUpdate.Start_Firmware_Update(otaCallback)) {
    Serial.println("[OTA] Update check initiated");
  } else {
    Serial.println("[OTA] No update available or already on latest version");
  }
  lastOTACheck = millis();
}

void connectToThingsBoard() {
  if (!tb.connected()) {
    Serial.print("Connecting to ThingsBoard...");
    if (tb.connect(thingsboardServer, accessToken)) {
      Serial.println(" connected!");
    } else {
      Serial.println(" failed!");
    }
  }
}

void send_current_firmware_info() {
  Serial.printf("Current Firmware: %s v%s\n", CURRENT_FIRMWARE_TITLE, CURRENT_FIRMWARE_VERSION);
  tb.sendAttributeData("current_fw_title", CURRENT_FIRMWARE_TITLE);
  tb.sendAttributeData("current_fw_version", CURRENT_FIRMWARE_VERSION);
  
  // Also send as telemetry for monitoring
  tb.sendTelemetryData("fw_title", CURRENT_FIRMWARE_TITLE);
  tb.sendTelemetryData("fw_version", CURRENT_FIRMWARE_VERSION);
}

void connect_wifi() {
  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  led_timer_start = millis();
  delay(1000);  // Give serial time to initialize
  
  Serial.println("\n\n========================================");
  Serial.println("ESP32 OTA Update with Rollback Support");
  Serial.println("========================================");
  
  // Check OTA rollback status first
  checkOTARollbackStatus();
  
  // Connect to WiFi
  connect_wifi();

  // Subscribe the OTA Firmware Update API to ThingsBoard
  tb.Subscribe_API_Implementation(otaUpdate);

  // Connect to ThingsBoard
  connectToThingsBoard();
  
  // Wait for connection to stabilize
  delay(1000);
  
  // Send current firmware info as CLIENT ATTRIBUTES (required for OTA)
  send_current_firmware_info();
  
  // Give time for attributes to be sent
  tb.loop();
  delay(1000);
  
  // Validate firmware after successful boot and connection
  // If we boot successfully and connect, firmware is good!
  if (tb.connected() && !firmwareValidated) {
    Serial.println("\nThingsBoard connected successfully!");
    Serial.println("Boot successful - validating firmware...");
    validateFirmware();
  }
  
  Serial.println("\n=== Commands ===");
  Serial.println("Type 'check' to manually check for firmware updates");
  Serial.println("Type 'info' to see current firmware info");
  Serial.println("Type 'validate' to manually mark firmware as valid");
  Serial.println("Type 'rollback' to see rollback status");
  Serial.println("================\n");
}

void loop() {
  // Reconnect if connection is lost
  if (!tb.connected()) {
    connectToThingsBoard();
  }
  
  // Process ThingsBoard messages
  tb.loop();
  
  // Validate firmware on connection if not yet validated
  if (!firmwareValidated && tb.connected()) {
    validateFirmware();
  }
  
  // Periodic firmware update check (every 5 minutes)
  if (ENABLE_OTA_UPDATES && (millis() - lastOTACheck >= OTA_CHECK_INTERVAL)) {
    checkForFirmwareUpdate();
  }
  
  // Check for serial commands
  if (Serial.available() > 0) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    command.toLowerCase();
    
    if (command == "check") {
      checkForFirmwareUpdate();
    }
    else if (command == "validate") {
      validateFirmware();
    }
    else if (command == "rollback") {
      checkOTARollbackStatus();
    }
    else if (command == "info") {
      Serial.println("\n=== Firmware Info ===");
      Serial.printf("Title: %s\n", CURRENT_FIRMWARE_TITLE);
      Serial.printf("Version: %s\n", CURRENT_FIRMWARE_VERSION);
      Serial.printf("Validated: %s\n", firmwareValidated ? "Yes" : "No");
      Serial.printf("Connected: %s\n", tb.connected() ? "Yes" : "No");
      Serial.printf("OTA Enabled: %s\n", ENABLE_OTA_UPDATES ? "Yes" : "No");
      
      const esp_partition_t *running = esp_ota_get_running_partition();
      Serial.printf("Partition: %s\n", running->label);
      Serial.printf("Uptime: %lu seconds\n", millis() / 1000);
      Serial.printf("Next OTA check in: %lu seconds\n", (OTA_CHECK_INTERVAL - (millis() - lastOTACheck)) / 1000);
      Serial.println("===================\n");
    }
  }
  
  if(millis() - led_timer_start >= 1000) {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));  // Toggle LED every second
    led_timer_start = millis();
  }

  // delay(10);
}