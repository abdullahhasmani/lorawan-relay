# Comprehensive LoRaWAN Relay Network Example

## Overview

The `relay-network-example` demonstrates a production-like LoRaWAN relay network with multiple end-devices, gateways, and relays. This example showcases:

- **Multiple Network Entities**: 2 gateways, 1 relay, 8 end-devices
- **Realistic Topology**: Devices distributed across geographic zones
- **ADR Support**: Signal quality information preserved for Adaptive Data Rate algorithms
- **Statistics Collection**: Per-device metrics and network-wide analytics
- **Collision Avoidance**: Staggered packet transmission scheduling
- **Performance Monitoring**: Real-time and final statistics reporting

## Network Topology

```
┌─────────────────────────────────────────────────────┐
│  GATEWAY 1          RELAY 1         GATEWAY 2       │
│  (2500,2500)      (2000,3000)       (3500,2500)     │
│                                                     │
│  Coverage ~1500m   Coverage ~800m    Coverage ~1500m│
│                                                     │
│  ED1,ED2 ─────→  ←─ ED3,ED4,ED5 ─→  ←─ ED6,ED7,ED8 │
│                                                     │
│  Zone 1          Zone 2              Zone 3         │
│  (West)          (Center)            (East)         │
│  1500-3500x      1200-2800x          3000-4500x     │
│  1000-2000y      2200-3800y          1000-2000y     │
└─────────────────────────────────────────────────────┘

Communication Pattern:
  End-Devices → Gateways (direct)
  End-Devices → Relay → Network Server (indirect)
  Network Server → Relay → End-Devices (downlink)
```

## Running the Example

### Basic Usage
```bash
./ns3 run relay-network-example
```

### With Custom Parameters
```bash
# Increase end-devices and duration
./ns3 run "relay-network-example --nEndDevices=12 --nGateways=3 --time=120"

# Enable verbose logging
./ns3 run "relay-network-example --verbose=1 --stats=1"

# Disable statistics collection
./ns3 run "relay-network-example --stats=0"
```

### Command-Line Options
```
--nEndDevices  : Number of end-devices (default: 8)
--nGateways    : Number of gateways (default: 2)
--nRelays      : Number of relays (default: 1)
--time         : Simulation duration in seconds (default: 120)
--verbose      : Enable verbose component logging (default: false)
--stats        : Collect and report statistics (default: true)
```

## Key Features Demonstrated

### 1. Multi-Zone Network Design

**Zone 1 (West - Near Gateway 1):**
- ED1 at (1800, 1800)
- ED2 at (2200, 1500)
- Connection: Direct to Gateway 1

**Zone 2 (Center - Near Relay):**
- ED3 at (1500, 2800)
- ED4 at (2000, 3500)
- ED5 at (2500, 3200)
- Connection: Through Relay to Network Server

**Zone 3 (East - Near Gateway 2):**
- ED6 at (3300, 1800)
- ED7 at (3800, 1500)
- ED8 at (4000, 1900)
- Connection: Direct to Gateway 2

### 2. Relay Configuration

```cpp
LoRaWanRelayHelper relayHelper;
relayHelper.SetForwardDelay(MilliSeconds(50));      // 50ms processing delay
relayHelper.SetCADPeriodicity(Seconds(1));          // 1s CAD interval
relayHelper.SetCadToRx(8);                          // 8 symbols delay
relayHelper.SetTOffset(MilliSeconds(10));           // 10ms time offset
relayHelper.SetNetworkServerAddress(
    InetSocketAddress(Ipv4Address("127.0.0.1"), 20000)
);
```

**Parameters:**
- **Forward Delay**: Time relay waits before forwarding packet (collision avoidance)
- **CAD Periodicity**: Channel Activity Detection scan interval
- **CadToRx**: Symbol delay for CAD-to-RX mode transition
- **TOffset**: Time offset from WOR (Wake-on-Radio) preamble

### 3. Collision Avoidance

End-devices start transmission at staggered times:
```cpp
for (uint32_t i = 0; i < senderApps.GetN(); ++i)
{
    senderApps.Get(i)->SetStartTime(Seconds(1 + i * 0.5));  // 500ms offset
}
```

This prevents simultaneous transmissions which would cause collisions at the gateway.

### 4. Application Setup

```
Transmission Parameters:
  Interval:   20 seconds between packets
  Packet Size: 20 bytes per packet
  Start Time: Staggered (0.5s increments)
  Stop Time:  Simulation end - 1 second
  Duration:   60 seconds (default)
```

### 5. Statistics Collection

The example collects per-device statistics:

| Metric | Purpose |
|--------|---------|
| `packetsSent` | Total packets transmitted by device |
| `packetsReceived` | Packets successfully received |
| `totalRxPower` | Sum of all received power measurements |
| `averageRxPower` | Mean receive power (dBm) |
| `rxPowerSamples` | Count of RxPower measurements |

### 6. ADR Recommendations

Based on average receive power, the example recommends:

```
RxPower > -85 dBm:  STRONG SIGNAL
  Action: Reduce SF and transmission power
  Recommended SF: 7 (shortest airtime)

RxPower -85 to -95:  MEDIUM SIGNAL
  Action: Maintain current settings
  Recommended SF: 9 (balanced)

RxPower < -95 dBm:  WEAK SIGNAL
  Action: Increase SF for robustness
  Recommended SF: 12 (most robust)
```

## Logging Output

### Initialization Phase
```
========================================
   LoRaWAN Relay Network Simulation
========================================
Configuration:
  End-Devices: 8
  Gateways:    2
  Relays:      1
  Duration:    60 seconds
========================================
```

### Node Positioning
```
Node positioning:
  Gateways: 2 nodes
    GW0: (2500, 2500)
    GW1: (3500, 2500)
  Relays: 1 nodes
    Relay0: (2000, 3000)
```

### Relay Configuration
```
Configuring relay nodes...
Relay 0 configured:
  Forward Delay: 50 ms
  CAD Periodicity: 1 s
  Network Server: 127.0.0.1:20000
```

### Runtime Statistics (30-second checkpoint)
```
=== 30 Second Statistics ===
Node  2: Sent= 1, Avg RxPower= -78.50 dBm
Node  5: Sent= 2, Avg RxPower= -82.30 dBm
Node  8: Sent= 1, Avg RxPower= -91.20 dBm
```

### Final Results
```
Final Statistics:
────────────────────────────────────────
Total Packets Sent: 16
Total Packets Received: 15
Average RxPower (all devices): -82.75 dBm
────────────────────────────────────────
ADR Recommendations (for next period):
  Status: MEDIUM SIGNAL
  Action: Maintain current settings
  Recommended SF: 9
```

## Code Structure

### Callback Functions

**PacketSentCallback()**
- Triggered when application sends packet
- Increments packet counter
- Initializes per-device statistics

**PacketReceivedCallback()**
- Triggered when packet received
- Extracts LoraTag with RxPower and Frequency
- Logs signal quality information for ADR

### Main Execution Flow

1. **Setup Phase**
   - Parse command-line arguments
   - Enable logging components
   - Create LoRaWAN channel with propagation model

2. **Topology Phase**
   - Position all nodes using ListPositionAllocator
   - Create containers for gateways, relays, end-devices

3. **Device Installation Phase**
   - Install LoRa PHY on all nodes
   - Install LorawanMac on all nodes
   - Configure device types (ED, GW)

4. **Relay Configuration Phase**
   - Create relay helper
   - Configure relay parameters
   - Set network server address

5. **Application Phase**
   - Install periodic sender apps
   - Configure packet size
   - Stagger start times

6. **Statistics Phase**
   - Initialize statistics map
   - Schedule periodic output (30s)
   - Collect per-device metrics

7. **Simulation Phase**
   - Run for specified duration
   - Process scheduled events
   - Generate output

8. **Results Phase**
   - Print final statistics
   - Calculate ADR recommendations
   - Output network-wide metrics

## Customization Guide

### Adding More End-Devices

```cpp
// Modify positions in allocator
// Zone 1: (1500-3500, 1000-2000)
allocator->Add(Vector(2000, 1200, 0));  // New ED in Zone 1
allocator->Add(Vector(1600, 1900, 0));  // Another ED

// Adjust nEndDevices parameter
./ns3 run "relay-network-example --nEndDevices=10"
```

### Adding More Relays

```cpp
// Modify node creation
relays.Create(2);  // Create 2 relays instead of 1

// Add positioning
allocator->Add(Vector(1500, 1500, 0));  // Relay 1 (West)
allocator->Add(Vector(3500, 3500, 0));  // Relay 2 (East)

// Configure each
for (uint32_t i = 0; i < relays.GetN(); ++i)
{
    LoRaWanRelayHelper relayHelper;
    relayHelper.SetForwardDelay(MilliSeconds(50 + i * 10));
    // ... configure and install
}
```

### Changing Transmission Parameters

```cpp
// Modify application setup
senderHelper.SetAttribute("Interval", TimeValue(Seconds(10)));  // 10s interval

// Update packet size
app->SetPacketSize(50);  // 50 bytes instead of 20
```

## Performance Metrics

Typical expected values for 60-second simulation:

| Metric | Typical Value |
|--------|---------------|
| Total Packets Sent | 20-30 |
| Receive Success Rate | 90-98% |
| Average RxPower | -75 to -85 dBm |
| Relay Processing Time | 50 ms |
| ADR Adjustment Period | ~30 seconds |

## Advanced Usage

### Enable Component Debugging
```bash
./ns3 run "relay-network-example --verbose=1"
# Enables detailed logging from:
# - LoraHelper
# - LoraChannel
# - EndDeviceLorawanMac
# - PeriodicSender
```

### Disable Statistics
```bash
./ns3 run "relay-network-example --stats=0"
# Skips statistics collection and output
# Useful for quick validation runs
```

### Extended Simulation
```bash
./ns3 run "relay-network-example --time=300"
# Run for 5 minutes
# Allows multiple ADR adjustment cycles
```

## Limitations & Future Work

### Current Limitations
- Network Server not fully connected (UDP sockets disabled)
- No actual ADR command generation
- Single-hop relay only
- Fixed relay configuration

### Future Enhancements
1. **Internet Stack Integration**: Enable UDP for actual relay-to-server communication
2. **Multi-Hop Support**: Chain multiple relays
3. **Dynamic Relay Configuration**: Adjust parameters based on network conditions
4. **Traffic Patterns**: Implement variable inter-packet delays and packet sizes
5. **Mobility**: Add moving end-devices
6. **Interference Modeling**: Include interference from external networks

## References

- LoRaWAN Specification v1.1
- NS-3 LoRaWAN Module Documentation
- ADR Algorithm Specifications (ITU-R P.2108)
- LoRa Relay Enhancement Proposal

## Contact & Support

For questions or issues with this example:
1. Check the relay documentation: `RELAY_IMPLEMENTATION.md`
2. Review ADR enhancement details: `RELAY_ADR_ENHANCEMENT.md`
3. Examine relay model code: `src/lorawan/model/lorawan-relay.cc`
4. Check helper implementation: `src/lorawan/helper/lorawan-relay-helper.cc`
