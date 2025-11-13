
/*
 * ESP32 BLE RSSI Scanner with MQTT Communication (FIXED & OPTIMIZED)
 * 
 * IMPORTANT COMPILATION INSTRUCTION:
 * In Arduino IDE, you MUST change the partition scheme:
 * Tools → Partition Scheme → "Huge APP (3MB No OTA/1MB SPIFFS)"
 * OR
 * Tools → Partition Scheme → "No OTA (2MB APP/2MB SPIFFS)"
 * 
 * Without this, the sketch will be too large to compile!
 * 
 * FIXES APPLIED:
 * - Fixed memory leak in BLE callback
 * - Added RSSI timeout to prevent stale data
 * - Proper state management between scans
 * - All debug functionality maintained
 */

 #include "BLEDevice.h"
 #include <WiFi.h>
 #include <PubSubClient.h>
 
 // ============================================
 // CONFIGURATION
 // ============================================
 
 const char* ssid = "ultra";
 const char* password = "warehouse";
 const char* mqtt_server = "10.1.57.134";
 const int mqtt_port = 1883;
 
 const std::string address1 = "e2:15:00:01:b8:6f";
 const std::string address2 = "e2:15:00:01:b8:71";
 
 const char* device_id = "esp2";  // Change per device
 
 #define LED_PIN 4
 
 const unsigned long publishInterval = 100;
 const unsigned long scanInterval = 5000;
 const unsigned long rssiTimeout = 10000;  // NEW: RSSI data expires after 10s
 
 const int scanDuration = 5;
 const int scanInterval_ms = 100;
 const int scanWindow = 99;
 
 // ============================================
 // GLOBALS
 // ============================================
 
 WiFiClient espClient;
 PubSubClient mqttClient(espClient);
 
 String mac = "unknown";
 int bleRSSI = -99;
 bool bleDeviceFound = false;
 unsigned long lastPublish = 0;
 unsigned long lastScan = 0;
 unsigned long lastDeviceDetection = 0;  // NEW: Track last detection time
 bool ledState = false;
 bool isScanning = false;  // NEW: Prevent concurrent scans
 
 class MyAdvertisedDeviceCallbacks* bleCallback = nullptr;  // NEW: Reusable callback
 
 // ============================================
 // BLE CALLBACK
 // ============================================
 
 class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
     void onResult(BLEAdvertisedDevice advertisedDevice) {
         String advMac = advertisedDevice.getAddress().toString();
         
         if (advMac.equalsIgnoreCase(address1.c_str())) {
             mac = "e2:15:00:01:b8:6f";
             bleRSSI = advertisedDevice.getRSSI();
             Serial.print("✅ Detected Address 1 - RSSI: ");
             Serial.print(bleRSSI);
             Serial.println(" dBm");
             bleDeviceFound = true;
             lastDeviceDetection = millis();  // NEW: Update timestamp
         } 
         else if (advMac.equalsIgnoreCase(address2.c_str())) {
             mac = "e2:15:00:01:b8:71";
             bleRSSI = advertisedDevice.getRSSI();
             Serial.print("✅ Detected Address 2 - RSSI: ");
             Serial.print(bleRSSI);
             Serial.println(" dBm");
             bleDeviceFound = true;
             lastDeviceDetection = millis();  // NEW: Update timestamp
         }
     }
 };
 
 // ============================================
 // BLE SCAN
 // ============================================
 
 void scanBLE() {
     unsigned long currentTime = millis();
     
     if (currentTime - lastScan < scanInterval || isScanning) {
         return;
     }
     
     Serial.println("🔍 Starting BLE scan...");
     isScanning = true;  // NEW: Set scanning flag
     
     // NEW: Reset found flag at start of scan
     bool previouslyFound = bleDeviceFound;
     bleDeviceFound = false;
     
     if (!BLEDevice::getInitialized()) {
         BLEDevice::init("");
     }
     
     BLEScan* pBLEScan = BLEDevice::getScan();
     
     // FIX: Reuse callback instead of creating new ones
     if (bleCallback == nullptr) {
         bleCallback = new MyAdvertisedDeviceCallbacks();
     }
     pBLEScan->setAdvertisedDeviceCallbacks(bleCallback, false);
     
     pBLEScan->setInterval(scanInterval_ms);
     pBLEScan->setWindow(scanWindow);
     pBLEScan->setActiveScan(true);
     
    BLEScanResults* foundDevices = pBLEScan->start(scanDuration, false);
    
    Serial.print("📊 Scan complete. Found ");
    Serial.print(foundDevices->getCount());
    Serial.println(" devices total");
    
    // Debug: Show if target devices were found
    if (bleDeviceFound) {
        Serial.print("✅ Target device found! MAC: ");
        Serial.print(mac);
        Serial.print(", RSSI: ");
        Serial.print(bleRSSI);
        Serial.println(" dBm");
    } else {
        Serial.println("⚠️  Target devices not found in this scan");
        Serial.println("   Looking for: e2:15:00:01:b8:6f or e2:15:00:01:b8:71");
        Serial.println("\n📋 Detected BLE devices (first 10):");
        int count = foundDevices->getCount();
        int showCount = (count > 10) ? 10 : count;
        for (int i = 0; i < showCount; i++) {
            BLEAdvertisedDevice device = foundDevices->getDevice(i);
            Serial.print("   ");
            Serial.print(i + 1);
            Serial.print(". MAC: ");
            Serial.print(device.getAddress().toString().c_str());
            Serial.print(", RSSI: ");
            Serial.print(device.getRSSI());
            Serial.println(" dBm");
        }
        if (count > 10) {
            Serial.print("   ... and ");
            Serial.print(count - 10);
            Serial.println(" more devices");
        }
        Serial.println();
    }
    
    // NEW: Report if device disappeared
    if (!bleDeviceFound && previouslyFound) {
        Serial.println("⚠️  Target device no longer detected");
    }
     
     pBLEScan->clearResults();
     
     lastScan = currentTime;
     isScanning = false;  // NEW: Clear scanning flag
 }
 
 // ============================================
 // WIFI
 // ============================================
 
 void setup_wifi() {
     delay(10);
     Serial.println("Connecting to WiFi...");
     Serial.print("SSID: ");
     Serial.println(ssid);
     
     WiFi.mode(WIFI_STA);
     WiFi.begin(ssid, password);
     
     int attempts = 0;
     const int maxAttempts = 30;
     
     while (WiFi.status() != WL_CONNECTED && attempts < maxAttempts) {
         delay(500);
         Serial.print(".");
         attempts++;
     }
     
     if (WiFi.status() == WL_CONNECTED) {
         Serial.println("\n✅ WiFi connected");
         Serial.print("   IP address: ");
         Serial.println(WiFi.localIP());
         Serial.print("   WiFi RSSI: ");
         Serial.print(WiFi.RSSI());
         Serial.println(" dBm");
     } else {
         Serial.println("\n❌ WiFi connection failed!");
         Serial.println("Restarting in 5 seconds...");
         delay(5000);
         ESP.restart();
     }
 }
 
 // ============================================
 // MQTT CALLBACK
 // ============================================
 
 void mqttCallback(char* topic, byte* payload, unsigned int length) {
     String topicStr = String(topic);
     String expectedTopic = "esp32/toggle/" + String(device_id);
     
     if (topicStr == expectedTopic) {
         Serial.println("\n✅ Toggle command received!");
         
         String message = "";
         for (unsigned int i = 0; i < length; i++) {
             message += (char)payload[i];
         }
         
         Serial.print("   Message: ");
         Serial.println(message);
         
         ledState = !ledState;
         digitalWrite(LED_PIN, ledState ? HIGH : LOW);
         
         Serial.print("🔄 LED toggled to: ");
         Serial.println(ledState ? "ON ✅" : "OFF ❌");
     }
 }
 
 // ============================================
 // MQTT RECONNECT
 // ============================================
 
void reconnectMQTT() {
    int attempts = 0;
    const int maxAttempts = 5;
    
    while (!mqttClient.connected() && attempts < maxAttempts) {
        Serial.print("Attempting MQTT connection... ");
        Serial.print("(");
        Serial.print(attempts + 1);
        Serial.print("/");
        Serial.print(maxAttempts);
        Serial.print(") ");
        
        String clientId = "ESP32Client-" + String(device_id);
        
        // Try to connect with longer timeout
        bool connected = mqttClient.connect(clientId.c_str());
        
        if (connected) {
            Serial.println("connected ✅");
            
            String toggleTopic = "esp32/toggle/" + String(device_id);
            bool subscribed = mqttClient.subscribe(toggleTopic.c_str());
            
            if (subscribed) {
                Serial.print("   Subscribed to: ");
                Serial.println(toggleTopic);
            } else {
                Serial.println("   ❌ Subscription failed!");
            }
            
        } else {
            int state = mqttClient.state();
            Serial.print("failed, rc=");
            Serial.print(state);
            
            // Print human-readable error messages
            switch(state) {
                case -4:
                    Serial.println(" (Connection timeout)");
                    Serial.println("   ⚠️  Check if MQTT broker is running");
                    Serial.print("   ⚠️  Broker IP: ");
                    Serial.println(mqtt_server);
                    break;
                case -2:
                    Serial.println(" (Network unavailable)");
                    Serial.println("   ⚠️  Cannot reach MQTT broker");
                    Serial.print("   ⚠️  ESP32 IP: ");
                    Serial.println(WiFi.localIP());
                    Serial.print("   ⚠️  Broker IP: ");
                    Serial.println(mqtt_server);
                    Serial.println("   ⚠️  Check network connectivity and firewall");
                    break;
                case -1:
                    Serial.println(" (Connection lost)");
                    break;
                case 1:
                    Serial.println(" (Protocol version)");
                    break;
                case 2:
                    Serial.println(" (Client ID rejected)");
                    break;
                case 3:
                    Serial.println(" (Server unavailable)");
                    break;
                case 4:
                    Serial.println(" (Bad credentials)");
                    break;
                case 5:
                    Serial.println(" (Not authorized)");
                    break;
                default:
                    Serial.println();
            }
            
            Serial.println("   Retrying in 3 seconds...");
            delay(3000);
            attempts++;
        }
    }
    
    if (!mqttClient.connected()) {
        Serial.println("\n❌ MQTT connection failed after multiple attempts");
        Serial.println("   Possible issues:");
        Serial.println("   1. MQTT broker not running");
        Serial.println("   2. Wrong broker IP address");
        Serial.println("   3. Firewall blocking port 1883");
        Serial.println("   4. ESP32 and broker on different networks");
        Serial.println("\n   Will retry connection in 10 seconds...");
        Serial.println("   (ESP32 will continue running, just won't send data)");
        delay(10000);
    }
}
 
 // ============================================
 // PUBLISH
 // ============================================
 
 void publishRSSI() {
     unsigned long currentTime = millis();
     
     if (currentTime - lastPublish < publishInterval) {
         return;
     }
     
     // NEW: Check if RSSI data is stale
     if (bleDeviceFound && (currentTime - lastDeviceDetection > rssiTimeout)) {
         Serial.println("⚠️  RSSI data stale, device not seen recently");
         bleDeviceFound = false;
         mac = "unknown";
         bleRSSI = -99;
     }
     
     // Only publish if device was found recently
     if (!bleDeviceFound) {
         lastPublish = currentTime;  // NEW: Update time even when not publishing
         return;
     }
     
     if (!mqttClient.connected()) {
         reconnectMQTT();
         return;
     }
     
     String message = "{";
     message += "\"device_id\":\"" + String(device_id) + "\",";
     message += "\"rssi\":" + String(bleRSSI) + ",";
     message += "\"mac\":\"" + mac + "\",";  // NEW: Include MAC
     message += "\"timestamp\":" + String(millis());
     message += "}";
     
     bool published = mqttClient.publish("esp32/rssi", message.c_str());
     
     if (published) {
         Serial.print("📡 Published BLE RSSI: ");
         Serial.print(bleRSSI);
         Serial.print(" dBm (MAC: ");
         Serial.print(mac);
         Serial.println(")");
     } else {
         Serial.println("❌ Failed to publish RSSI");
     }
     
     lastPublish = currentTime;
 }
 
 // ============================================
 // SETUP
 // ============================================
 
 void setup() {
     Serial.begin(115200);
     delay(1000);
     
     Serial.println("\n\n");
     Serial.println("====================================");
     Serial.println("  ESP32 BLE RSSI Scanner (FIXED)");
     Serial.println("====================================");
     Serial.print("Device ID: ");
     Serial.println(device_id);
     Serial.println();
     
     pinMode(LED_PIN, OUTPUT);
     digitalWrite(LED_PIN, LOW);
     ledState = false;
     
     setup_wifi();
     
    mqttClient.setServer(mqtt_server, mqtt_port);
    mqttClient.setCallback(mqttCallback);
    mqttClient.setKeepAlive(60);
    mqttClient.setSocketTimeout(60);  // Increased from 30 to 60 seconds for network issues
     
     Serial.println("✅ Setup complete");
     Serial.print("📋 Configuration:");
     Serial.print("\n   MQTT Broker: ");
     Serial.print(mqtt_server);
     Serial.print(":");
     Serial.print(mqtt_port);
     Serial.print("\n   Publish Interval: ");
     Serial.print(publishInterval);
     Serial.println(" ms");
     Serial.print("   BLE Scan Interval: ");
     Serial.print(scanInterval / 1000);
     Serial.println(" seconds");
     Serial.print("   RSSI Timeout: ");
     Serial.print(rssiTimeout / 1000);
     Serial.println(" seconds");
     Serial.println();
 }
 
 // ============================================
 // LOOP
 // ============================================
 
 void loop() {
     if (WiFi.status() != WL_CONNECTED) {
         Serial.println("⚠️  WiFi disconnected, reconnecting...");
         setup_wifi();
     }
     
     if (!mqttClient.connected()) {
         reconnectMQTT();
     }
     
     mqttClient.loop();
     scanBLE();
     publishRSSI();
     
     delay(10);
 }
 