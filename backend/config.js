module.exports = {
    // MQTT Broker Configuration
    MQTT_BROKER: process.env.MQTT_BROKER || 'mqtt://localhost:1883',
    
    // MQTT Topics
    TOPICS: {
        RSSI: 'esp32/rssi',
        TOGGLE: 'esp32/toggle',
        STATUS: 'esp32/status'
    },
    
    // Timing Configuration
    COMPARISON_INTERVAL: parseInt(process.env.COMPARISON_INTERVAL) || 500, // ms
    
    // MQTT Client Options
    MQTT_OPTIONS: {
        clientId: 'backend-server',
        clean: true,
        reconnectPeriod: 1000,
        connectTimeout: 30 * 1000
    },
    
    // Logging
    DEBUG: process.env.DEBUG === 'true' || false
};
