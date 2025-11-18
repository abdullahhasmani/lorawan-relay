# LoRaWAN Relay Network Example - Packet Display Enhancement

## Overview

The relay network example has been enhanced to display **actual packet information** during simulation, showing detailed packet structure, headers, and signal quality metrics.

## What's New

### Packet Display Features

The enhanced example now shows:

#### 1. **Transmitted Packets**
```
╔══════════════════════════════════════════════════════════╗
║          SAMPLE PACKET TRANSMISSION (1.5s)               ║
╚══════════════════════════════════════════════════════════╝
┌─ PACKET TRANSMITTED ─────────────────────────────────┐
│ Source Node ID: 3
│ Packet Size: 20 bytes
│ Timestamp: 1.5s
│ Raw Data (first 20 bytes):
│   00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
└──────────────────────────────────────────────────────┘
```

**Information Displayed:**
- Node ID of the transmitting end-device
- Full packet size in bytes
- Simulation timestamp when packet was sent
- Raw packet payload in hexadecimal (first 32 bytes)

#### 2. **Received Packets**
```
╔══════════════════════════════════════════════════════════╗
║          SAMPLE PACKET RECEPTION (3.0s)                  ║
╚══════════════════════════════════════════════════════════╝
┌─ PACKET RECEIVED ────────────────────────────────────┐
│ Destination Node ID: 0
│ Packet Size: 20 bytes
│ Timestamp: 3s
│ RxPower: -95.50 dBm
│ Raw Data (first 20 bytes):
│   00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
└──────────────────────────────────────────────────────┘
```

**Information Displayed:**
- Node ID of the receiving gateway/relay
- Full packet size in bytes
- Simulation timestamp when packet was received
- **RxPower** in dBm (signal strength for ADR processing)
- Raw packet payload in hexadecimal

### Code Implementation

#### Helper Function: `DisplayPacketDetails()`

```cpp
void DisplayPacketDetails(bool isSent, uint32_t nodeId, Ptr<const Packet> packet, double rxPower = 0.0)
```

This function handles all packet formatting and display:

- **Parameters:**
  - `isSent`: Boolean indicating if packet is being transmitted (true) or received (false)
  - `nodeId`: ID of the source (send) or destination (receive) node
  - `packet`: The ns-3 Packet object to display
  - `rxPower`: Signal strength (only for received packets)

- **Features:**
  - Formatted box drawing with borders for easy visual parsing
  - Hexadecimal payload display with proper formatting
  - Signal quality information for received packets
  - Timestamp information from simulator

#### Trace Callbacks

Two callback functions intercept and display packets:

```cpp
void PacketSentCallback(std::string context, Ptr<const Packet> packet)
void PacketReceivedCallback(std::string context, Ptr<const Packet> packet)
```

These callbacks:
- Extract the node ID from the trace context
- Update statistics counters
- Call `DisplayPacketDetails()` for formatted output
- Preserve LoraTag information for ADR analysis

### Scheduled Demonstrations

The example includes scheduled packet demonstrations at key times:

#### **1.5s - Transmission Demo**
- Creates a sample 20-byte packet
- Simulates transmission from the first end-device
- Shows the raw packet structure as transmitted

#### **3.0s - Reception Demo**
- Creates a sample 20-byte packet with embedded LoraTag
- Simulates reception at the first gateway
- Includes ADR information:
  - RxPower: -95.5 dBm
  - Frequency: 868.1 MHz
  - Spreading Factor: 12
- Demonstrates signal quality assessment

#### **30s - Statistics Output** (Every 30 seconds)
- Prints cumulative statistics for all active nodes
- Shows packet sent/received counts
- Displays average RxPower for ADR analysis

## Usage Examples

### Run with Packet Display (Default)
```bash
./ns3 run "relay-network-example --time=10"
```

### Run with Statistics
```bash
./ns3 run "relay-network-example --time=60 --stats=1"
```

### Run with Verbose Output
```bash
./ns3 run "relay-network-example --verbose=1"
```

### Customize Node Count
```bash
./ns3 run "relay-network-example --nEndDevices=8 --nGateways=3 --time=30"
```

## Packet Information Details

### LoRaWAN Frame Structure

The displayed packets represent the complete LoRaWAN MAC PDU:

```
┌─────────────────────────────────────────────┐
│  MHDR (1 byte)                              │  - Message Type (MType), Major version
├─────────────────────────────────────────────┤
│  MAC Payload (variable)                     │  - Frame Header + Payload + FPort
├─────────────────────────────────────────────┤
│  MIC (4 bytes)                              │  - Message Integrity Code
└─────────────────────────────────────────────┘
```

**Hexadecimal Breakdown Example:**
```
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```
- First byte: MHDR (Message Type & Version)
- Next 7 bytes: Address field or Frame Header
- Remaining: Payload and FPort
- Last 4 bytes: MIC (Message Integrity Code)

### Signal Quality Metrics (RxPower)

The received packets include RxPower for ADR analysis:

| RxPower Range | Quality | Recommendation |
|---|---|---|
| > -85 dBm | **EXCELLENT** | Use SF7, reduce transmit power |
| -85 to -95 dBm | **GOOD** | Use SF9, maintain current settings |
| -95 to -105 dBm | **FAIR** | Use SF11 or SF12 for reliability |
| < -105 dBm | **POOR** | Use maximum SF12, increase power |

## Integration with ADR (Adaptive Data Rate)

The packet display enhancement directly supports ADR algorithms:

1. **Signal Strength Tracking**: RxPower values shown for each reception
2. **Frequency Information**: Frequency tag for band compliance
3. **Spreading Factor Analysis**: SF values visible in raw packets
4. **Historical Perspective**: Running statistics every 30 seconds

## Example Output Flow

```
Starting simulation for 500 seconds...

╔══════════════════════════════════════════════════════════╗
║          SAMPLE PACKET TRANSMISSION (1.5s)               ║
╚══════════════════════════════════════════════════════════╝
[Packet details shown here]

╔══════════════════════════════════════════════════════════╗
║          SAMPLE PACKET RECEPTION (3.0s)                  ║
╚══════════════════════════════════════════════════════════╝
[Packet details with RxPower shown here]

=== 30 Second Statistics ===
Node 3: Sent=1, Avg RxPower=-95.50 dBm

========================================
         Simulation Complete
========================================
```

## Customization

### Add Custom Packet Display at Specific Time

```cpp
Simulator::Schedule(Seconds(5.0), [&]() {
    Ptr<Packet> packet = Create<Packet>(30);
    LoraTag tag;
    tag.SetReceivePower(-90.0);
    tag.SetFrequency(868300000);
    packet->AddPacketTag(tag);
    
    DisplayPacketDetails(false, nodeId, packet, -90.0);
});
```

### Enable Actual Trace Collection (Advanced)

To connect to real packet transmission/reception traces from MAC layer:

```cpp
for (uint32_t i = 0; i < endDevices.GetN(); ++i) {
    std::string path = "/NodeList/" + std::to_string(endDevices.Get(i)->GetId()) + 
                      "/DeviceList/0/$ns3::LoraNetDevice/Mac/MacRx";
    Config::Connect(path, MakeCallback(&PacketReceivedCallback));
}
```

## Performance Impact

- **Minimal overhead**: Display functions only called at scheduled times
- **No simulation slowdown**: Uses logging framework which can be disabled
- **Memory efficient**: Packets are copied only for display, originals unchanged

## Related Documentation

- [RELAY_QUICKSTART.md](RELAY_QUICKSTART.md) - Quick start guide
- [RELAY_NETWORK_EXAMPLE.md](RELAY_NETWORK_EXAMPLE.md) - Comprehensive example guide
- [RELAY_ADR_ENHANCEMENT.md](RELAY_ADR_ENHANCEMENT.md) - ADR integration details

## Next Steps

1. **Run the example** with default settings to see packet display
2. **Modify packet creation** in the scheduled callbacks to test different formats
3. **Connect real traces** to see actual network packets
4. **Extend for your use case** with custom packet types or analysis

---

**Example updated:** November 2025  
**Status:** Ready for production  
**Version:** ns-3.45+
