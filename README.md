# ESP32 RSSI-Based Toggle System

A complete IoT system that uses RSSI (Received Signal Strength Indicator) to determine which ESP32 device has the best WiFi signal and sends toggle commands only to that device.

## System Architecture

```
┌─────────────┐                                    ┌──────────────┐
│   ESP32 #1  │───┐                                │   Node.js    │
│  (RSSI: -45)│   │                                │   Backend    │
└─────────────┘   │                                │              │
                  │    ① Publish RSSI              │ ③ Compare    │
┌─────────────┐   ├──────────────────────►         │    All RSSI  │
│   ESP32 #2  │   │                       │        │              │
│  (RSSI: -67)│───┤    MQTT Broker        │        │ ④ Decide     │
└─────────────┘   │   (Mosquitto)         │◄───────┤    Best      │
                  │                       │        │    ESP32     │
┌─────────────┐   │    ② Subscribe        │        │              │
│   ESP32 #3  │───┤       to Topics       │        │ ⑤ Wait 0.5s  │
│  (RSSI: -52)│   │                       │        │              │
└─────────────┘   │                       │        └──────────────┘
      ▲           │                       │                │
      │           └───────────────────────┘                │
      │                                                    │
      └──────────────── ⑥ Toggle Command ─────────────────┘
```

## Features

✅ **Scalable**: Add unlimited ESP32 devices by changing device_id  
✅ **Reliable**: MQTT QoS 1 ensures message delivery  
✅ **Fast**: 500ms comparison cycle (configurable)  
✅ **Simple**: Central decision-making in Node.js  
✅ **Production-Ready**: Error handling & reconnection logic  

## Project Structure

```
mqtt/
├── backend/
│   ├── package.json
│   ├── server.js
│   └── config.js
├── esp32/
│   └── esp32_code.ino
├── mosquitto/
│   ├── config/
│   │   └── mosquitto.conf
│   ├── data/
│   └── log/
├── docker-compose.yml
└── README.md
```

## MQTT Topics

- `esp32/rssi` - All ESP32s publish RSSI values here
- `esp32/toggle/{device_id}` - Backend publishes toggle commands
- `esp32/status/{device_id}` - ESP32s publish status (optional)

## Prerequisites

### For MQTT Broker
- Docker and Docker Compose (recommended)
- OR Mosquitto installed locally

### For Backend
- Node.js (v14 or higher)
- npm or yarn

### For ESP32
- Arduino IDE or PlatformIO
- ESP32 board support
- Libraries:
  - WiFi (included)
  - PubSubClient

## Installation & Setup

### Step 1: Setup MQTT Broker

#### Option A: Using Docker (Recommended)

```bash
# Start the MQTT broker
docker-compose up -d

# Check if it's running
docker ps

# View logs
docker logs mqtt-broker

# Stop the broker
docker-compose down
```

#### Option B: Local Installation

```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install mosquitto mosquitto-clients

# macOS
brew install mosquitto

# Start service
sudo systemctl start mosquitto
sudo systemctl enable mosquitto
```

### Step 2: Deploy Node.js Backend

```bash
cd backend

# Install dependencies
npm install

# Run the server
npm start

# Or with custom configuration
MQTT_BROKER=mqtt://192.168.1.100:1883 COMPARISON_INTERVAL=1000 npm start

# Enable debug mode
DEBUG=true npm start
```

The backend will:
- Connect to the MQTT broker
- Subscribe to `esp32/rssi` topic
- Compare RSSI values every 500ms
- Send toggle commands to the best ESP32

### Step 3: Configure and Flash ESP32

1. **Open the Arduino IDE**

2. **Install required libraries**:
   - Go to Sketch → Include Library → Manage Libraries
   - Install "PubSubClient" by Nick O'Leary

3. **Configure the code** (`esp32/esp32_code.ino`):
   ```cpp
   // Change these for EACH ESP32 device
   const char* ssid = "Your_WiFi_SSID";
   const char* password = "Your_WiFi_Password";
   const char* mqtt_server = "192.168.1.100"; // Your broker IP
   const char* device_id = "ESP32_001"; // UNIQUE: ESP32_001, ESP32_002, etc.
   const int LED_PIN = 2; // GPIO pin for LED/relay
   ```

4. **Flash the ESP32**:
   - Select Tools → Board → ESP32 Dev Module
   - Select the correct Port
   - Click Upload

5. **Repeat for all ESP32 devices** (change `device_id` for each)

### Step 4: Verify Everything Works

```bash
# Terminal 1: Watch MQTT traffic
mosquitto_sub -h localhost -t "esp32/#" -v

# Terminal 2: Manually publish test data
mosquitto_pub -h localhost -t "esp32/rssi" \
  -m '{"device_id":"ESP32_001","rssi":-45}'

mosquitto_pub -h localhost -t "esp32/rssi" \
  -m '{"device_id":"ESP32_002","rssi":-67}'
```

## Configuration

### Backend Environment Variables

| Variable | Default | Description |
|----------|---------|-------------|
| `MQTT_BROKER` | `mqtt://localhost:1883` | MQTT broker URL |
| `COMPARISON_INTERVAL` | `500` | Comparison interval in ms |
| `DEBUG` | `false` | Enable debug logging |

### ESP32 Configuration

Edit these constants in `esp32_code.ino`:

```cpp
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const char* mqtt_server = "192.168.1.100";
const char* device_id = "ESP32_001"; // MUST BE UNIQUE
const int LED_PIN = 2;
const long publishInterval = 100; // Publish interval in ms
```

## Testing

### Test 1: Check MQTT Broker

```bash
# Subscribe to all topics
mosquitto_sub -h localhost -t "#" -v

# Should see messages from ESP32s
```

### Test 2: Simulate ESP32 RSSI

```bash
# Simulate multiple ESP32 devices
mosquitto_pub -h localhost -t "esp32/rssi" -m '{"device_id":"TEST_001","rssi":-45}'
mosquitto_pub -h localhost -t "esp32/rssi" -m '{"device_id":"TEST_002","rssi":-67}'
mosquitto_pub -h localhost -t "esp32/rssi" -m '{"device_id":"TEST_003","rssi":-52}'

# Backend should choose TEST_001 (best RSSI: -45)
```

### Test 3: Monitor ESP32 Serial Output

Open Arduino IDE Serial Monitor (115200 baud):
```
====================================
  ESP32 RSSI Toggle System
====================================
Device ID: ESP32_001

Connecting to WiFi...
✅ WiFi connected
IP address: 192.168.1.123
Initial RSSI: -45 dBm
Attempting MQTT connection... connected ✅
Subscribed to: esp32/toggle/ESP32_001
📡 Published RSSI: -45 dBm
✅ Toggle command received!
🔄 Toggled LED/Relay to: ON
```

## Troubleshooting

### ESP32 Not Connecting to WiFi
- Check SSID and password
- Ensure WiFi is 2.4GHz (ESP32 doesn't support 5GHz)
- Check signal strength

### ESP32 Not Connecting to MQTT
- Verify broker IP address is correct
- Check firewall settings
- Ensure broker is running: `docker ps`
- Check ESP32 and broker are on same network

### Backend Not Receiving RSSI
- Check MQTT broker logs: `docker logs mqtt-broker`
- Verify topic names match exactly
- Enable debug mode: `DEBUG=true npm start`

### No Toggle Commands Sent
- Ensure at least one ESP32 is publishing RSSI
- Check comparison interval isn't too fast
- Verify topic subscriptions

## System Behavior

```
Time: 0.0s  → ESP32_001 publishes RSSI: -45 dBm
              ESP32_002 publishes RSSI: -67 dBm
              ESP32_003 publishes RSSI: -52 dBm

Time: 0.5s  → Backend compares: -45 > -52 > -67
              Backend sends toggle to ESP32_001
              Buffer cleared

Time: 1.0s  → Repeat cycle...
```

## Production Deployment

### Security Considerations

1. **Enable MQTT Authentication**:
   ```conf
   # mosquitto/config/mosquitto.conf
   allow_anonymous false
   password_file /mosquitto/config/passwd
   ```

2. **Use TLS/SSL**:
   ```conf
   listener 8883
   certfile /mosquitto/certs/server.crt
   keyfile /mosquitto/certs/server.key
   ```

3. **Firewall Rules**:
   ```bash
   # Only allow local network
   sudo ufw allow from 192.168.1.0/24 to any port 1883
   ```

### Scaling

- Backend is stateless and can be clustered
- Use external MQTT broker (AWS IoT, HiveMQ Cloud)
- Add database for logging decisions
- Implement monitoring (Prometheus, Grafana)

## Advanced Features (Optional)

### Add Web Dashboard
```bash
cd backend
npm install express socket.io
# Implement real-time RSSI visualization
```

### Add Database Logging
```bash
npm install mongodb
# Log all decisions and RSSI values
```

### Add Auto-Discovery
- ESP32s announce themselves on `esp32/discovery`
- Backend maintains active device list

## License

MIT

## Support

For issues, questions, or contributions, please open an issue on GitHub.

---

**Happy Building! 🚀**
# MQTT
