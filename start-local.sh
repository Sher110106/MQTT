#!/bin/bash

# Script to start MQTT broker and backend locally

echo "🚀 Starting MQTT and Backend Services..."
echo ""

# Check if Docker is running
if ! docker info > /dev/null 2>&1; then
    echo "❌ Docker is not running. Please start Docker first."
    exit 1
fi

# Start MQTT broker
echo "📡 Starting MQTT Broker (Mosquitto)..."
docker-compose up -d

# Wait a moment for broker to start
sleep 2

# Check if broker is running
if docker ps | grep -q mqtt-broker; then
    echo "✅ MQTT Broker is running on port 1883"
else
    echo "❌ MQTT Broker failed to start"
    exit 1
fi

# Check if backend dependencies are installed
if [ ! -d "backend/node_modules" ]; then
    echo ""
    echo "📦 Installing backend dependencies..."
    cd backend
    npm install
    cd ..
fi

# Start backend
echo ""
echo "🔧 Starting Backend Server..."
cd backend
npm start

