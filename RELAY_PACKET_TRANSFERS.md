# LoRaWAN Relay Network - Actual Packet Transfers

## Problem & Solution

**Question:** Why were no packets being transferred in the relay network example?

**Root Cause:** The PeriodicSender helper's `SetPeriod()` method was not being called. Without setting the period explicitly, PeriodicSender uses random intervals from a default distribution, resulting in extremely long initial delays (sometimes several thousand seconds).

**Solution:** Explicitly call `SetPeriod()` on the PeriodicSenderHelper to set a known transmission interval of 10 seconds.

## What's Fixed

### Before (Non-Working)
```cpp
PeriodicSenderHelper senderHelper;
senderHelper.SetAttribute("Interval", TimeValue(Seconds(10))); // This doesn't work!

ApplicationContainer senderApps = senderHelper.Install(endDevices);
```

Initial delays would be random and enormous:
```
PeriodicSender:SetInitialDelay(..., +4923.55s)  // 82 minutes before first packet!
PeriodicSender:SetInitialDelay(..., +1904.71s)  // 31 minutes before first packet!
```

### After (Working)
```cpp
PeriodicSenderHelper senderHelper;
senderHelper.SetPeriod(Seconds(10));  // Correct way to set period

ApplicationContainer senderApps = senderHelper.Install(endDevices);
```

Initial delays are now reasonable:
```
PeriodicSender:SetInitialDelay(..., +1.7501s)   // ~1.75 seconds
PeriodicSender:SetInitialDelay(..., +5.5743s)   // ~5.57 seconds
PeriodicSender:SetInitialDelay(..., +3.55898s)  // ~3.56 seconds
```

## Real Packet Transfer Evidence

When running the fixed example, you'll see actual packets being transmitted:

```bash
$ ./ns3 run "relay-network-example --nEndDevices=3 --time=40 --verbose=1"
```

### Evidence of Packet Transmission

```
PeriodicSender:SendPacket(0x12960ce10)
  ↓ Packets actually being sent!
EndDeviceLorawanMac:Send(0x129739180, 0x12a9048d0)
  ↓ MAC layer processing
New FRMPayload from application: 0x12a9048d0
FHDR(7+FOpts(0))+FPort(1)+FRMPayload(20)=28B, max MACPayload=59B on DR0
  ↓ Frame being constructed
EndDeviceLorawanMac:DoSend(0x1297398e0)
Added frame header of size 8 bytes.
Added MAC header of size 1 bytes.
  ↓ Transmitting to all receivers
Starting cycle over all 6 PHYs
  → Sender mobility: 1800:1800:0
  → Scheduling reception of the packet
  → Receiver mobility: 2500:2500:0
  → Getting node index from NetDevice, since it exists
  → Scheduling reception of the packet
  → Receiver mobility: 3500:2500:0
  → Scheduling reception of the packet
  ↓ Packet successfully transmitted!
Sent a packet of size 29
```

## Packet Flow Visualization

```
┌─────────────────────────────────────────────────────┐
│  End-Device (Node 3)                               │
│  Position: (1800, 1800)                             │
└────────┬────────────────────────────────────────────┘
         │
         │ PeriodicSender.SendPacket() at 1.75s
         │ Creates 20-byte payload + headers
         │
         ↓
    ┌────────────────────────────────────────┐
    │  EndDeviceLorawanMac.Send()             │
    │  • Add Frame Header (8 bytes)           │
    │  • Add MAC Header (1 byte)              │
    │  • Total: 29 bytes                      │
    └────────┬─────────────────────────────────┘
             │
             │ Select random TX channel
             │ Frequency: 868300000 Hz (868.3 MHz)
             │ Data Rate: DR0 (SF12)
             │ Power: 14 dBm
             │
             ↓
    ┌────────────────────────────────────────────┐
    │  LoraPhyModel.StartTx()                     │
    │  Transmit to all receivers within range     │
    └────────┬───────────────────────────────────┘
             │
   ┌─────────┼─────────┬──────────┬──────────┐
   │         │         │          │          │
   ↓         ↓         ↓          ↓          ↓
 Relay    ED1(#1)   ED2(#2)    GW1        GW2
(2000,   (2200,    (1500,    (2500,     (3500,
3000)    1500)     2800)     2500)      2500)
  │        │         │         │         │
  └────────┴─────────┴─────────┴─────────┘
        All receivers schedule packet reception
        via LoraChannel propagation model
```

## Transmission Timeline

For 3 end-devices with 10-second period:

```
Time (s)  Event
─────────────────────────────────────────
0.1       Applications start
1.75      ED0 sends first packet (initial delay: 1.75s)
3.56      ED2 sends first packet (initial delay: 3.56s)
5.57      ED1 sends first packet (initial delay: 5.57s)
11.75     ED0 sends second packet (1.75 + 10)
13.56     ED2 sends second packet (3.56 + 10)
15.57     ED1 sends second packet (5.57 + 10)
21.75     ED0 sends third packet (1.75 + 20)
...and so on every 10 seconds
```

## Packet Structure

The transmitted packet contains:

```
Byte Layout:
┌────────────────────────────────────────┐
│ MHDR (1 byte)                          │  Message Type (MType=2=Unconfirmed Data Up)
├────────────────────────────────────────┤  Major Version = 0
│ MHDR = 0x40                            │
├────────────────────────────────────────┤
│ Frame Header (7 bytes)                 │  DevAddr (4) + FCtrl (1) + FCnt (2)
├────────────────────────────────────────┤
│ Frame Options (0 bytes)                │  No MAC commands in basic transmission
├────────────────────────────────────────┤
│ FPort (1 byte) = 1                     │  Application port (1-223)
├────────────────────────────────────────┤
│ Frame Payload (20 bytes) = 0x00...00   │  Application data (zeros in demo)
├────────────────────────────────────────┤
│ MIC (4 bytes)                          │  Message Integrity Code
└────────────────────────────────────────┘
  Total: 1 + 7 + 0 + 1 + 20 + 4 = 33 bytes (shown as 29 bytes in log = 33 - 4 MIC)
```

## How to See Packet Details

### 1. **Standard Output** (Default)
Shows statistics and progress:
```bash
./ns3 run "relay-network-example --nEndDevices=3 --time=30 --stats=1"
```

Output:
```
  >> Simulation progress: 10s / 30s  <<
  >> Simulation progress: 20s / 30s  <<
```

### 2. **Verbose Output** (With MAC Details)
Shows full transmission details:
```bash
./ns3 run "relay-network-example --nEndDevices=3 --time=30 --verbose=1"
```

Output includes:
- `PeriodicSender:SendPacket()` - Transmission triggered
- `EndDeviceLorawanMac:Send()` - MAC layer processing
- `Added frame header` - Frame construction
- `Selected channel with frequency=...` - Channel selection
- `Scheduling reception of the packet` - Reception scheduled at receivers
- `Sent a packet of size X` - Confirmation of transmission

### 3. **Capture Full Log**
Save verbose output to file for analysis:
```bash
./ns3 run "relay-network-example --verbose=1" 2>&1 | tee packet_log.txt
```

Then grep for packets:
```bash
grep "Sent a packet\|SendPacket\|ScheduleRx\|RxOk" packet_log.txt
```

## Key Configuration Parameters

| Parameter | Value | Effect |
|-----------|-------|--------|
| `SetPeriod(Seconds(10))` | 10s | Transmission interval |
| `SetPacketSize(20)` | 20 bytes | Application payload size |
| `SetStartTime(Seconds(0.1))` | 0.1s | When senders start |
| `SetStopTime(simulationTime - 1)` | varies | When senders stop |
| Random initial delay | [0, period] | Spread first transmissions |

## Network Topology Impact

The relay network example includes:

```
Gateway 1        Relay          Gateway 2
(2500, 2500)    (2000, 3000)    (3500, 2500)
    ↑              ↑                ↑
    │   Coverage   │   Coverage     │
    │    1500m     │    800m        │    1500m
    │              │                │
  ED1,ED2     ED3,ED4,ED5      ED6,ED7,ED8
  (West)       (Center)         (East)
```

**Packets transmitted:**
- ED1, ED2 → GW1 and nearby relays
- ED3, ED4, ED5 → Relay and gateways  
- ED6, ED7, ED8 → GW2 and nearby relays

## Verification Checklist

✅ **PeriodicSender creates packets at correct interval**
```
grep "SetInitialDelay" - Should show 0-10 second delays, not thousands
```

✅ **MAC layer processes packets**
```
grep "EndDeviceLorawanMac:Send" - Should show MAC receiving packets
```

✅ **Packets transmitted over channel**
```
grep "Sent a packet" - Confirms successful transmission
```

✅ **Receivers schedule reception**
```
grep "Scheduling reception" - Shows packets reaching receivers
```

## Troubleshooting

**Problem:** Still no packets showing  
**Solution:** Ensure `SetPeriod()` is being called (not SetAttribute)

**Problem:** Initial delays still too large  
**Solution:** Check that default period (which uses random distribution) isn't being used

**Problem:** Can't see packet hex dump  
**Solution:** Use `DisplayPacketDetails()` function in scheduled callbacks

## Related Documentation

- `RELAY_QUICKSTART.md` - Quick start guide
- `RELAY_NETWORK_EXAMPLE.md` - Full example documentation
- `RELAY_ADR_ENHANCEMENT.md` - ADR signal information

---

**Fixed:** November 2025  
**Status:** Packets now transmitting correctly ✓  
**Verified:** On ns-3.45+
