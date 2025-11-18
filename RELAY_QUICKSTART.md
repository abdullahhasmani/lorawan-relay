# LoRaWAN Relay - Quick Start Guide

## Building the Relay Module

### 1. **Configure ns-3 with Relay Support**
```bash
cd /Users/abdullahhasmani/Ns3/ns3/ns-3-dev
./ns3 configure --enable-examples --enable-modules lorawan
```

### 2. **Build the Relay Implementation**
```bash
./ns3 build examples/lorawan-relay
```

Or use the provided build script:
```bash
chmod +x build-relay.sh
./build-relay.sh
```

### 3. **Run the Relay Example**
```bash
./ns3 run relay-example
```

## Using the Relay Helper in Your Code

### Basic Setup
```cpp
#include "ns3/lorawan-relay-helper.h"

// Create the relay helper
LoRaWanRelayHelper relayHelper;

// Configure relay parameters
relayHelper.SetForwardDelay(MilliSeconds(100));        // Delay before forwarding
relayHelper.SetCADPeriodicity(Seconds(1));             // CAD scan period
relayHelper.SetCadToRx(8);                             // Symbol delay for RX
relayHelper.SetTOffset(MilliSeconds(50));              // Time offset

// Set network server address (relay forwards packets here)
relayHelper.SetNetworkServerAddress(InetSocketAddress(
    Ipv4Address("192.168.1.100"), 20000));

// Install relay on a node
Ptr<Node> relayNode = CreateObject<Node>();
ApplicationContainer relayApps = relayHelper.Install(relayNode);

// Start/stop the relay
relayApps.Start(Seconds(0));
relayApps.Stop(Seconds(100));
```

## Relay Attributes

The `LoRaWanRelay` class exposes the following attributes via the helper:

| Attribute | Type | Default | Description |
|-----------|------|---------|-------------|
| `ForwardDelay` | Time | 100 ms | Delay before forwarding a received packet |
| `CADPeriodicity` | Time | 1 s | Time between consecutive CAD scans |
| `CadToRx` | uint32_t | 8 | Number of symbols for CAD-to-RX switching |
| `TOffset` | Time | 0 s | Time offset from scan start to WOR preamble end |

## MAC Commands

The relay processes two types of MAC commands:

### Command 0x40: RelayConfReq (Update Forward Delay)
- **Length**: 3 bytes total (1 cmd ID + 2 data)
- **Format**: `[0x40][DelayMS_Lo][DelayMS_Hi]`
- **Effect**: Updates the packet forwarding delay

### Command 0x41: Timing Update
- **Length**: 10 bytes total (1 cmd ID + 9 data)
- **Format**: `[0x41][CADPeriod_0][CADPeriod_1][CADPeriod_2][CADPeriod_3][CadToRx][TOffset_0][TOffset_1][TOffset_2][TOffset_3]`
- **Effect**: Updates CAD periodicity, RX delay, and time offset

## Packet Flow

```
End-Device sends uplink packet
    ↓
Relay receives on port 10000
    ↓
Check if MAC command (PROPRIETARY type)?
    ├─ YES: Process command, don't forward
    └─ NO: Continue to next step
    ↓
Verify MIC
    ├─ FAILED: Drop packet
    └─ SUCCESS: Continue to next step
    ↓
Check filter rules
    ├─ FILTERED (Join-Request/Join-Accept): Drop packet
    └─ ALLOWED: Continue to next step
    ↓
Wait for ForwardDelay milliseconds
    ↓
Forward uplink to Network Server
```

## Network Server Communication

### Uplink (End-Device → Relay → Network Server)
- **Relay listens**: UDP port 10000
- **Relay sends**: Network Server address configured via `SetNetworkServerAddress()`
- **Protocol**: UDP/IP (or can be integrated with LoRa devices directly)

### Downlink (Network Server → Relay → End-Device)
- **Relay listens**: UDP port 30000 for downlink packets
- **Relay forwards**: UDP broadcast on port 10001 to all end-devices
- **Protocol**: UDP broadcast

## Logging & Debugging

### Enable Relay Logging
```cpp
// Enable the relay component logging
LogComponentEnable("LoRaWanRelay", LOG_LEVEL_DEBUG);
LogComponentEnable("LoRaWanRelayHelper", LOG_LEVEL_DEBUG);
```

### Run Example with Verbose Output
```bash
./ns3 run "relay-example --verbose=true"
```

### Log Output Levels
- `LOG_LEVEL_ALL` - All messages (most verbose)
- `LOG_LEVEL_DEBUG` - Debug and higher priority
- `LOG_LEVEL_INFO` - Info and higher priority (default)
- `LOG_LEVEL_WARN` - Warnings and errors
- `LOG_LEVEL_ERROR` - Errors only

## Example: Custom Relay Scenario

```cpp
#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/lora-helper.h"
#include "ns3/lorawan-relay-helper.h"

using namespace ns3;
using namespace lorawan;

int main(int argc, char* argv[])
{
    // Create nodes
    NodeContainer endDevices;
    endDevices.Create(5);
    
    NodeContainer relay;
    relay.Create(1);
    
    // Setup LoRaWAN
    LoraHelper helper;
    // ... configure helper ...
    helper.Install(endDevices);
    helper.Install(relay);
    
    // Setup relay
    LoRaWanRelayHelper relayHelper;
    relayHelper.SetForwardDelay(MilliSeconds(50));
    relayHelper.SetNetworkServerAddress(
        InetSocketAddress(Ipv4Address("10.0.0.1"), 20000));
    
    ApplicationContainer relayApps = relayHelper.Install(relay);
    relayApps.Start(Seconds(0));
    relayApps.Stop(Seconds(100));
    
    // ... rest of simulation ...
    
    Simulator::Stop(Seconds(100));
    Simulator::Run();
    Simulator::Destroy();
    
    return 0;
}
```

## Files Overview

| File | Purpose |
|------|---------|
| `src/lorawan/model/lorawan-relay.h` | Relay model header |
| `src/lorawan/model/lorawan-relay.cc` | Relay model implementation |
| `src/lorawan/helper/lorawan-relay-helper.h` | Relay helper header |
| `src/lorawan/helper/lorawan-relay-helper.cc` | Relay helper implementation |
| `src/lorawan/examples/relay-example.cc` | Complete working example |

## Troubleshooting

### Build Fails with "Cannot find lorawan-relay-helper"
- Make sure you ran `./ns3 configure --enable-modules lorawan` first
- Check that the files are in `src/lorawan/helper/` directory

### Relay Not Receiving Packets
- Verify LoRa devices are transmitting on the correct channel
- Check that the relay is on the same LoRa channel as the devices
- Enable logging to debug packet reception

### MAC Commands Not Processed
- Ensure packets are marked as PROPRIETARY type (MType = 7)
- Check the command format (3 bytes for 0x40, 10 bytes for 0x41)
- Review logs for "MAC command" messages

## Performance Considerations

1. **Forward Delay**: Set to allow network server processing time
   - Typical: 50-200 ms
   - Too low: Network server might miss responses
   - Too high: End-device reception window closes

2. **CAD Periodicity**: Affects relay power consumption
   - Typical: 1-5 seconds
   - More frequent: Better responsiveness, higher power
   - Less frequent: Better efficiency, slower detection

3. **Number of Devices per Relay**:
   - Typical: 10-100 devices
   - Depends on packet transmission frequency
   - Monitor CPU usage and network bandwidth

## Next Steps

- See `RELAY_IMPLEMENTATION.md` for detailed implementation notes
- Review `.github/copilot-instructions.md` for ns-3 development patterns
- Check LoRaWAN specification for relay protocol details
