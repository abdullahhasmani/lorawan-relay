#!/bin/bash
#
# Quick test script for the LoRaWAN relay implementation
# This script configures, builds, and optionally runs the relay example
#

set -e  # Exit on any error

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
NS3_ROOT="$SCRIPT_DIR"

echo "=========================================="
echo "LoRaWAN Relay Implementation Build Script"
echo "=========================================="
echo ""

# Step 1: Configure
echo "[Step 1] Configuring ns-3 with relay support..."
cd "$NS3_ROOT"
./ns3 configure --enable-examples --enable-modules lorawan

echo "✓ Configuration complete"
echo ""

# Step 2: Build
echo "[Step 2] Building relay implementation..."
./ns3 build examples/lorawan-relay

if [ $? -eq 0 ]; then
    echo "✓ Build successful"
    echo ""
else
    echo "✗ Build failed"
    exit 1
fi

# Step 3: Optional - Run example
echo "[Step 3] Running relay example..."
echo "To run the example, use:"
echo "  ./ns3 run relay-example"
echo ""
echo "With custom parameters:"
echo "  ./ns3 run \"relay-example --nDevices=10 --time=200 --verbose=true\""
echo ""

echo "=========================================="
echo "Build Complete!"
echo "=========================================="
