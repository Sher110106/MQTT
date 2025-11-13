const mqtt = require('mqtt');
const config = require('./config');

// Connect to MQTT broker
const client = mqtt.connect(config.MQTT_BROKER, config.MQTT_OPTIONS);

// Store RSSI data from all ESP32s
let rssiBuffer = {};
let comparisonTimer = null;
let lastBestDevice = null;  // Track previous winner to only toggle on change

// Connection handler
client.on('connect', () => {
    console.log('✅ Connected to MQTT Broker');
    console.log(`📍 Broker: ${config.MQTT_BROKER}`);
    
    // Subscribe to RSSI topic
    client.subscribe(config.TOPICS.RSSI, (err) => {
        if (!err) {
            console.log(`📡 Subscribed to ${config.TOPICS.RSSI}`);
            startComparisonCycle();
        } else {
            console.error('❌ Subscription error:', err);
        }
    });
});

// Message handler
client.on('message', (topic, message) => {
    if (topic === config.TOPICS.RSSI) {
        try {
            const data = JSON.parse(message.toString());
            const { device_id, rssi, timestamp } = data;
            
            // Validate data
            if (!device_id || rssi === undefined) {
                console.error('❌ Invalid message format:', data);
                return;
            }
            
            // Store RSSI value
            rssiBuffer[device_id] = {
                rssi: rssi,
                timestamp: timestamp || Date.now()
            };
            
            if (config.DEBUG) {
                console.log(`📊 Received - Device: ${device_id}, RSSI: ${rssi} dBm`);
            }
            
        } catch (error) {
            console.error('❌ Parse error:', error.message);
        }
    }
});

// Comparison and decision logic
function compareAndDecide() {
    // Check if we have any data
    if (Object.keys(rssiBuffer).length === 0) {
        if (config.DEBUG) {
            console.log('⏳ No RSSI data received yet...');
        }
        return;
    }
    
    console.log('\n🔍 Starting RSSI Comparison...');
    
    if (config.DEBUG) {
        console.log('Current Buffer:', rssiBuffer);
    }
    
    // Find device with best (highest/least negative) RSSI
    let bestDevice = null;
    let bestRSSI = -Infinity;
    
    for (const [deviceId, data] of Object.entries(rssiBuffer)) {
        console.log(`  ${deviceId}: ${data.rssi} dBm`);
        if (data.rssi > bestRSSI) {
            bestRSSI = data.rssi;
            bestDevice = deviceId;
        }
    }
    
    if (bestDevice) {
        console.log(`🏆 Best RSSI: ${bestDevice} with ${bestRSSI} dBm`);
        
        // Only toggle if the winner changed (not every cycle)
        if (bestDevice !== lastBestDevice) {
            // Send toggle command only to the best device
            const toggleMessage = JSON.stringify({
                command: 'TOGGLE',
                timestamp: Date.now()
            });
            
            const toggleTopic = `${config.TOPICS.TOGGLE}/${bestDevice}`;
            client.publish(toggleTopic, toggleMessage, { qos: 1 }, (err) => {
                if (err) {
                    console.error(`❌ Failed to send toggle to ${bestDevice}:`, err);
                } else {
                    console.log(`✅ Toggle command sent to ${bestDevice}`);
                }
            });
            
            // Log which devices did NOT receive toggle (remain unchanged)
            const allDevices = Object.keys(rssiBuffer);
            const otherDevices = allDevices.filter(id => id !== bestDevice);
            if (otherDevices.length > 0) {
                console.log(`ℹ️  Other devices (${otherDevices.join(', ')}) remain unchanged - no toggle sent`);
            }
            
            // Update last winner
            lastBestDevice = bestDevice;
        } else {
            console.log(`ℹ️  Same winner (${bestDevice}) - no toggle sent (device remains in current state)`);
            // Log other devices remain unchanged
            const allDevices = Object.keys(rssiBuffer);
            const otherDevices = allDevices.filter(id => id !== bestDevice);
            if (otherDevices.length > 0) {
                console.log(`ℹ️  Other devices (${otherDevices.join(', ')}) remain unchanged`);
            }
        }
    }
    
    // Clear buffer for next cycle
    rssiBuffer = {};
    console.log('🧹 Buffer cleared for next cycle\n');
}

// Start comparison cycle
function startComparisonCycle() {
    console.log(`⏰ Starting comparison cycle (${config.COMPARISON_INTERVAL}ms interval)\n`);
    
    comparisonTimer = setInterval(() => {
        compareAndDecide();
    }, config.COMPARISON_INTERVAL);
}

// Error handler
client.on('error', (error) => {
    console.error('❌ MQTT Error:', error.message);
});

// Disconnect handler
client.on('close', () => {
    console.log('⚠️  Disconnected from MQTT Broker');
    if (comparisonTimer) {
        clearInterval(comparisonTimer);
    }
});

// Reconnect handler
client.on('reconnect', () => {
    console.log('🔄 Reconnecting to MQTT Broker...');
});

// Graceful shutdown
process.on('SIGINT', () => {
    console.log('\n🛑 Shutting down...');
    if (comparisonTimer) {
        clearInterval(comparisonTimer);
    }
    client.end();
    process.exit(0);
});

process.on('SIGTERM', () => {
    console.log('\n🛑 Received SIGTERM, shutting down...');
    if (comparisonTimer) {
        clearInterval(comparisonTimer);
    }
    client.end();
    process.exit(0);
});

console.log('🚀 ESP32 RSSI Backend Server Starting...');
console.log(`📋 Configuration:
  - MQTT Broker: ${config.MQTT_BROKER}
  - Comparison Interval: ${config.COMPARISON_INTERVAL}ms
  - Debug Mode: ${config.DEBUG}
`);
