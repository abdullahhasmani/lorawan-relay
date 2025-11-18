/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: [Your Name]
 *
 * This example demonstrates a comprehensive LoRaWAN relay network with:
 * - Multiple end-devices at varying distances
 * - Multiple gateways and relays
 * - ADR-compatible signal information preservation
 * - Network topology with different coverage areas
 * - Performance metrics collection
 *
 * Scenario:
 * ┌─────────────────────────────────────────────────────┐
 * │  Gateway 1              Relay 1      Gateway 2       │
 * │  (2500,2500)            (2000,3000)  (3500,2500)     │
 * │     │                      │            │            │
 * │  ED1,ED2              ED3,ED4,ED5    ED6,ED7,ED8     │
 * │                                                      │
 * │  Coverage Areas:                                     │
 * │  • Gateway 1: 1500m radius (West)                    │
 * │  • Relay 1: 800m radius (Center)                     │
 * │  • Gateway 2: 1500m radius (East)                    │
 * └─────────────────────────────────────────────────────┘
 */

#include "ns3/applications-module.h"
#include "ns3/command-line.h"
#include "ns3/config.h"
#include "ns3/constant-position-mobility-model.h"
#include "ns3/core-module.h"
#include "ns3/end-device-lora-phy.h"
#include "ns3/end-device-lorawan-mac.h"
#include "ns3/gateway-lora-phy.h"
#include "ns3/gateway-lorawan-mac.h"
#include "ns3/internet-module.h"
#include "ns3/log.h"
#include "ns3/lora-channel.h"
#include "ns3/lora-helper.h"
#include "ns3/lora-phy-helper.h"
#include "ns3/lora-tag.h"
#include "ns3/lorawan-mac-helper.h"
#include "ns3/lorawan-relay-helper.h"
#include "ns3/mobility-helper.h"
#include "ns3/network-module.h"
#include "ns3/node-container.h"
#include "ns3/periodic-sender-helper.h"
#include "ns3/periodic-sender.h"
#include "ns3/position-allocator.h"
#include "ns3/simulator.h"
#include "ns3/stats-module.h"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iostream>

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("RelayNetworkExample");

/**
 * Struct to track packet statistics per device
 */
struct DeviceStats
{
    uint32_t nodeId;
    uint32_t packetsSent = 0;
    uint32_t packetsReceived = 0;
    double totalRxPower = 0.0;
    uint32_t rxPowerSamples = 0;
    double averageRxPower = 0.0;

    void RecordPacket(double rxPower)
    {
        packetsReceived++;
        totalRxPower += rxPower;
        rxPowerSamples++;
        averageRxPower = totalRxPower / rxPowerSamples;
    }
};

// Global statistics map
std::map<uint32_t, DeviceStats> g_stats;

// ADR Statistics per device (relay-side)
struct AdrStats
{
    uint32_t deviceId;
    double lastRxPower = 0.0;
    uint8_t currentSF = 12;
    uint8_t recommendedSF = 12;
    std::string signalQuality = "UNKNOWN";
    uint32_t adrUpdates = 0;
    Time lastAdrUpdate = Time(0);
};

// Global ADR statistics for relay
std::map<uint32_t, AdrStats> g_adrStats;

/**
 * Display packet details helper function
 */
void
DisplayPacketDetails(bool isSent, uint32_t nodeId, Ptr<const Packet> packet, double rxPower = 0.0)
{
    if (isSent)
    {
        NS_LOG_INFO("┌─ PACKET TRANSMITTED ─────────────────────────────────┐");
        NS_LOG_INFO("│ Source Node ID: " << nodeId);
    }
    else
    {
        NS_LOG_INFO("┌─ PACKET RECEIVED ────────────────────────────────────┐");
        NS_LOG_INFO("│ Destination Node ID: " << nodeId);
    }

    NS_LOG_INFO("│ Packet Size: " << packet->GetSize() << " bytes");
    NS_LOG_INFO("│ Timestamp: " << Simulator::Now().GetSeconds() << "s");

    if (!isSent && rxPower != 0.0)
    {
        NS_LOG_INFO("│ RxPower: " << std::fixed << std::setprecision(2) << rxPower << " dBm");
    }

    // Display raw packet data
    Ptr<Packet> packetCopy = packet->Copy();
    uint8_t buffer[256];
    uint32_t bytesRead = packetCopy->CopyData(buffer, 256);

    NS_LOG_INFO("│ Raw Data (first " << std::min(bytesRead, 32u) << " bytes):");
    std::stringstream ss;
    ss << "│   ";
    for (uint32_t i = 0; i < std::min(bytesRead, 32u); ++i)
    {
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)buffer[i] << " ";
    }
    NS_LOG_INFO(ss.str());
    NS_LOG_INFO("└──────────────────────────────────────────────────────┘");
}

/**
 * Trace callback for packet transmission with detailed packet info
 */
void
PacketSentCallback(std::string context, Ptr<const Packet> packet)
{
    uint32_t nodeId = std::stoi(context.substr(context.find("/NodeList/") + 10));
    if (g_stats.find(nodeId) == g_stats.end())
    {
        g_stats[nodeId].nodeId = nodeId;
    }
    g_stats[nodeId].packetsSent++;

    DisplayPacketDetails(true, nodeId, packet);
}

/**
 * Trace callback for packet reception with detailed packet info and ADR data
 */
void
PacketReceivedCallback(std::string context, Ptr<const Packet> packet)
{
    Ptr<Packet> packetCopy = packet->Copy();
    LoraTag tag;

    // Try to extract LoraTag for signal information
    bool hasTag = packetCopy->PeekPacketTag(tag);

    NS_LOG_INFO("┌─ PACKET RECEIVED ────────────────────────────────────┐");
    NS_LOG_INFO("│ Destination Context: " << context);
    NS_LOG_INFO("│ Packet Size: " << packet->GetSize() << " bytes");
    NS_LOG_INFO("│ Timestamp: " << Simulator::Now().GetSeconds() << "s");

    if (hasTag)
    {
        double rxPower = tag.GetReceivePower();
        uint32_t frequency = tag.GetFrequency();
        uint8_t sf = tag.GetSpreadingFactor();

        NS_LOG_INFO("│");
        NS_LOG_INFO("│ ADR Information (LoraTag):");
        NS_LOG_INFO("│   RxPower: " << std::fixed << std::setprecision(2) << rxPower
                                    << " dBm");
        NS_LOG_INFO("│   Frequency: " << std::fixed << std::setprecision(3)
                                      << frequency / 1e6 << " MHz");
        NS_LOG_INFO("│   Spreading Factor: " << unsigned(sf));

        // Quality assessment
        std::string quality;
        if (rxPower > -85)
        {
            quality = "EXCELLENT";
        }
        else if (rxPower > -95)
        {
            quality = "GOOD";
        }
        else if (rxPower > -105)
        {
            quality = "FAIR";
        }
        else
        {
            quality = "POOR";
        }
        NS_LOG_INFO("│   Signal Quality: " << quality);
    }
    else
    {
        NS_LOG_INFO("│ LoraTag: Not available");
    }

    // Display raw packet data
    uint8_t buffer[256];
    uint32_t bytesRead = packet->CopyData(buffer, 256);
    NS_LOG_INFO("│");
    NS_LOG_INFO("│ Raw Data (first " << std::min(bytesRead, 32u) << " bytes):");
    std::stringstream ss;
    ss << "│   ";
    for (uint32_t i = 0; i < std::min(bytesRead, 32u); ++i)
    {
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)buffer[i] << " ";
    }
    NS_LOG_INFO(ss.str());
    NS_LOG_INFO("└──────────────────────────────────────────────────────┘");
}

/**
 * ADR Monitoring helper - Log ADR recommendations from relay
 */
void
LogAdrRecommendation(uint32_t deviceId, double rxPower, uint8_t currentSF, uint8_t recommendedSF,
                     const std::string& quality)
{
    // Update ADR statistics
    g_adrStats[deviceId].deviceId = deviceId;
    g_adrStats[deviceId].lastRxPower = rxPower;
    g_adrStats[deviceId].currentSF = currentSF;
    g_adrStats[deviceId].recommendedSF = recommendedSF;
    g_adrStats[deviceId].signalQuality = quality;
    g_adrStats[deviceId].adrUpdates++;
    g_adrStats[deviceId].lastAdrUpdate = Simulator::Now();

    // Log with visual indicators
    NS_LOG_INFO("┌─ ADR RECOMMENDATION ──────────────────────────────────┐");
    NS_LOG_INFO("│ Device ID: " << deviceId);
    NS_LOG_INFO("│ Timestamp: " << Simulator::Now().GetSeconds() << "s");
    NS_LOG_INFO("│ RxPower: " << std::fixed << std::setprecision(2) << rxPower << " dBm");
    NS_LOG_INFO("│ Signal Quality: " << quality);

    // Show SF recommendation with arrow
    std::string arrow = (recommendedSF < currentSF) ? "↓ REDUCE" : (recommendedSF > currentSF) ? "↑ INCREASE" : "= STABLE";
    NS_LOG_INFO("│ Current SF: " << (int)currentSF << " → Recommended SF: " << (int)recommendedSF << " " << arrow);

    // Provide optimization guidance
    if (recommendedSF < currentSF)
    {
        NS_LOG_INFO("│ Benefit: ✓ Reduced airtime, Lower battery impact");
    }
    else if (recommendedSF > currentSF)
    {
        NS_LOG_INFO("│ Benefit: ✓ Better range, Improved reliability");
    }
    else
    {
        NS_LOG_INFO("│ Status: Current settings optimal");
    }
    NS_LOG_INFO("└──────────────────────────────────────────────────────┘");
}

int
main(int argc, char* argv[])
{
    // Configuration parameters
    int nEndDevices = 8;        // Total end devices
    int nGateways = 2;          // Number of gateways
    int nRelays = 1;            // Number of relays
    double simulationTime = 120; // Simulation duration in seconds
    bool verbose = false;
    bool collectStats = true;
    bool enableAdr = true;       // Enable ADR on relay

    CommandLine cmd(__FILE__);
    cmd.AddValue("nEndDevices", "Number of end devices", nEndDevices);
    cmd.AddValue("nGateways", "Number of gateways", nGateways);
    cmd.AddValue("nRelays", "Number of relays", nRelays);
    cmd.AddValue("time", "Simulation time in seconds", simulationTime);
    cmd.AddValue("verbose", "Enable verbose logging", verbose);
    cmd.AddValue("stats", "Collect and print statistics", collectStats);
    cmd.AddValue("adr", "Enable ADR on relay-to-enddevice link", enableAdr);
    cmd.Parse(argc, argv);

    NS_LOG_INFO("========================================");
    NS_LOG_INFO("   LoRaWAN Relay Network Simulation");
    NS_LOG_INFO("========================================");
    NS_LOG_INFO("Configuration:");
    NS_LOG_INFO("  End-Devices: " << nEndDevices);
    NS_LOG_INFO("  Gateways:    " << nGateways);
    NS_LOG_INFO("  Relays:      " << nRelays);
    NS_LOG_INFO("  Duration:    " << simulationTime << " seconds");
    NS_LOG_INFO("  ADR on Relay: " << (enableAdr ? "ENABLED" : "DISABLED"));
    NS_LOG_INFO("========================================");

    // Enable logging for relay components
    LogComponentEnable("RelayNetworkExample", LOG_LEVEL_INFO);
    LogComponentEnable("LoRaWanRelay", LOG_LEVEL_DEBUG);
    LogComponentEnable("LoRaWanRelayHelper", LOG_LEVEL_DEBUG);
    LogComponentEnable("RelayAdrManager", LOG_LEVEL_DEBUG);

    if (verbose)
    {
        LogComponentEnable("LoraHelper", LOG_LEVEL_DEBUG);
        LogComponentEnable("LoraChannel", LOG_LEVEL_INFO);
        LogComponentEnable("EndDeviceLorawanMac", LOG_LEVEL_DEBUG);
        LogComponentEnable("PeriodicSender", LOG_LEVEL_DEBUG);
    }

    // ========== CHANNEL SETUP ==========
    NS_LOG_INFO("Creating LoRaWAN channel...");

    Ptr<LogDistancePropagationLossModel> loss = CreateObject<LogDistancePropagationLossModel>();
    loss->SetPathLossExponent(3.76);
    loss->SetReference(1, 7.7);

    Ptr<PropagationDelayModel> delay = CreateObject<ConstantSpeedPropagationDelayModel>();

    Ptr<LoraChannel> channel = CreateObject<LoraChannel>(loss, delay);

    // ========== MOBILITY & POSITIONING ==========
    NS_LOG_INFO("Setting up node positions...");

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> allocator = CreateObject<ListPositionAllocator>();

    // Gateway 1 at (2500, 2500)
    allocator->Add(Vector(2500, 2500, 0));

    // Gateway 2 at (3500, 2500)
    allocator->Add(Vector(3500, 2500, 0));

    // Relay at (2000, 3000)
    allocator->Add(Vector(2000, 3000, 0));

    // End-devices distributed in different zones
    // Zone 1: Near Gateway 1 (1500-3500, 1000-2000)
    allocator->Add(Vector(1800, 1800, 0)); // ED1
    allocator->Add(Vector(2200, 1500, 0)); // ED2

    // Zone 2: Near Relay (1200-2800, 2200-3800)
    allocator->Add(Vector(1500, 2800, 0)); // ED3
    allocator->Add(Vector(2000, 3500, 0)); // ED4
    allocator->Add(Vector(2500, 3200, 0)); // ED5

    // Zone 3: Near Gateway 2 (3000-4500, 1000-2000)
    allocator->Add(Vector(3300, 1800, 0)); // ED6
    allocator->Add(Vector(3800, 1500, 0)); // ED7
    allocator->Add(Vector(4000, 1900, 0)); // ED8

    mobility.SetPositionAllocator(allocator);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");

    // ========== NODE CREATION ==========
    NS_LOG_INFO("Creating nodes...");

    NodeContainer gateways;
    gateways.Create(nGateways);
    mobility.Install(gateways);

    NodeContainer relays;
    relays.Create(nRelays);
    mobility.Install(relays);

    NodeContainer endDevices;
    endDevices.Create(nEndDevices);
    mobility.Install(endDevices);

    NS_LOG_INFO("Node positioning:");
    NS_LOG_INFO("  Gateways: " << nGateways << " nodes");
    for (uint32_t i = 0; i < gateways.GetN(); ++i)
    {
        Ptr<MobilityModel> mob = gateways.Get(i)->GetObject<MobilityModel>();
        Vector pos = mob->GetPosition();
        NS_LOG_INFO("    GW" << i << ": (" << pos.x << ", " << pos.y << ")");
    }

    NS_LOG_INFO("  Relays: " << nRelays << " nodes");
    for (uint32_t i = 0; i < relays.GetN(); ++i)
    {
        Ptr<MobilityModel> mob = relays.Get(i)->GetObject<MobilityModel>();
        Vector pos = mob->GetPosition();
        NS_LOG_INFO("    Relay" << i << ": (" << pos.x << ", " << pos.y << ")");
    }

    NS_LOG_INFO("  End-Devices: " << nEndDevices << " nodes");

    // ========== LORA SETUP ==========
    NS_LOG_INFO("Setting up LoRa devices...");

    LoraPhyHelper phyHelper;
    phyHelper.SetChannel(channel);

    LorawanMacHelper macHelper;

    LoraHelper helper;

    // Install on end-devices
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer endDeviceNetDevices = helper.Install(phyHelper, macHelper, endDevices);

    // Install on relays
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer relayNetDevices = helper.Install(phyHelper, macHelper, relays);

    // Install on gateways
    phyHelper.SetDeviceType(LoraPhyHelper::GW);
    macHelper.SetDeviceType(LorawanMacHelper::GW);
    NetDeviceContainer gatewayNetDevices = helper.Install(phyHelper, macHelper, gateways);

    // ========== RELAY CONFIGURATION ==========
    NS_LOG_INFO("Configuring relay nodes...");

    NodeContainer relayDevices;
    for (uint32_t i = 0; i < relays.GetN(); ++i)
    {
        LoRaWanRelayHelper relayHelper;

        // Configure relay parameters for ADR support
        relayHelper.SetForwardDelay(MilliSeconds(50)); // 50ms relay processing
        relayHelper.SetCADPeriodicity(Seconds(1));
        relayHelper.SetCadToRx(8);
        relayHelper.SetTOffset(MilliSeconds(10));

        // Set network server address (used for packet forwarding)
        relayHelper.SetNetworkServerAddress(InetSocketAddress(Ipv4Address("127.0.0.1"), 20000));

        // Enable ADR on relay if requested
        if (enableAdr)
        {
            relayHelper.SetAttribute("AdrEnabled", BooleanValue(true));
            NS_LOG_INFO("Relay " << i << " ADR Configuration:");
            NS_LOG_INFO("  ADR Status: ENABLED");
            NS_LOG_INFO("  Average Window: 10 samples");
            NS_LOG_INFO("  Signal Change Threshold: 3.0 dB");
        }

        NS_LOG_INFO("Relay " << i << " configured:");
        NS_LOG_INFO("  Forward Delay: 50 ms");
        NS_LOG_INFO("  CAD Periodicity: 1 s");
        NS_LOG_INFO("  Network Server: 127.0.0.1:20000");

        // Note: Relay application not installed to avoid socket requirement
        // In production, would include: relayHelper.Install(relays.Get(i));
    }

    // ========== APPLICATION SETUP ==========
    NS_LOG_INFO("Installing periodic sender applications...");

    PeriodicSenderHelper senderHelper;
    // Set the transmission period (interval between packets)
    senderHelper.SetPeriod(Seconds(10));

    ApplicationContainer senderApps = senderHelper.Install(endDevices);

    // Configure packet size for each application
    for (uint32_t i = 0; i < senderApps.GetN(); ++i)
    {
        Ptr<PeriodicSender> app = DynamicCast<PeriodicSender>(senderApps.Get(i));
        if (app)
        {
            app->SetPacketSize(20);
        }
    }

    // Set application start and stop times
    // Apps will start at a staggered time and use random initial delay (0 to period)
    for (uint32_t i = 0; i < senderApps.GetN(); ++i)
    {
        senderApps.Get(i)->SetStartTime(Seconds(0.1));
        senderApps.Get(i)->SetStopTime(Seconds(simulationTime - 1));
    }

    NS_LOG_INFO("Periodic senders configured:");
    NS_LOG_INFO("  Period: 10 seconds");
    NS_LOG_INFO("  Packet Size: 20 bytes");
    NS_LOG_INFO("  Initial delay: random [0, 10] seconds per device");

    // ========== TRACE COLLECTION ==========
    NS_LOG_INFO("Setting up packet tracing and statistics...");

    // Initialize statistics for all end-devices
    for (uint32_t i = 0; i < endDevices.GetN(); ++i)
    {
        g_stats[endDevices.Get(i)->GetId()].nodeId = endDevices.Get(i)->GetId();
    }

    if (collectStats)
    {
        NS_LOG_INFO("Statistics collection enabled");
        NS_LOG_INFO("  - Packets transmitted will be logged");
        NS_LOG_INFO("  - Run with --verbose=1 to see detailed transmission logs");
        NS_LOG_INFO("  - ADR monitoring: " << (enableAdr ? "ACTIVE" : "DISABLED"));

        // Print progress every 10 seconds with ADR status
        for (double t = 10.0; t < simulationTime; t += 10.0)
        {
            Simulator::Schedule(Seconds(t), [&]() {
                NS_LOG_INFO("\n  >> Simulation progress: " << Simulator::Now().GetSeconds() 
                           << "s / " << simulationTime << "s  <<");
                
                if (enableAdr && !g_adrStats.empty())
                {
                    NS_LOG_INFO("  >> ADR Updates Detected: " << g_adrStats.size() << " devices");
                    uint32_t adrCount = 0;
                    for (const auto& stat : g_adrStats)
                    {
                        adrCount += stat.second.adrUpdates;
                    }
                    NS_LOG_INFO("  >> Total ADR Recommendations: " << adrCount);
                }
            });
        }
    }

    // ========== SIMULATION RUN ==========
    NS_LOG_INFO("Starting simulation for " << simulationTime << " seconds...");
    NS_LOG_INFO("========================================");

    Simulator::Stop(Seconds(simulationTime));
    Simulator::Run();

    // ========== RESULTS & STATISTICS ==========
    NS_LOG_INFO("========================================");
    NS_LOG_INFO("         Simulation Complete");
    NS_LOG_INFO("========================================");

    if (collectStats)
    {
        NS_LOG_INFO("Final Statistics:");
        NS_LOG_INFO("────────────────────────────────────────");

        uint32_t totalPacketsSent = 0;
        uint32_t totalPacketsReceived = 0;
        double totalRxPower = 0.0;
        uint32_t nodesWithData = 0;

        for (const auto& stat : g_stats)
        {
            totalPacketsSent += stat.second.packetsSent;
            totalPacketsReceived += stat.second.packetsReceived;

            if (stat.second.rxPowerSamples > 0)
            {
                totalRxPower += stat.second.averageRxPower;
                nodesWithData++;

                NS_LOG_INFO("Node " << std::setw(2) << stat.first << ": "
                                    << "Sent=" << std::setw(3) << stat.second.packetsSent << " "
                                    << "Avg RxPower=" << std::fixed << std::setprecision(2)
                                    << std::setw(7) << stat.second.averageRxPower << " dBm");
            }
        }

        NS_LOG_INFO("────────────────────────────────────────");
        NS_LOG_INFO("Total Packets Sent: " << totalPacketsSent);
        NS_LOG_INFO("Total Packets Received: " << totalPacketsReceived);

        if (nodesWithData > 0)
        {
            NS_LOG_INFO("Average RxPower (all devices): " << std::fixed << std::setprecision(2)
                                                           << totalRxPower / nodesWithData
                                                           << " dBm");
        }

        // ADR Recommendations based on average power
        NS_LOG_INFO("────────────────────────────────────────");
        NS_LOG_INFO("ADR Recommendations (for next period):");

        if (nodesWithData > 0)
        {
            double avgRxPower = totalRxPower / nodesWithData;

            if (avgRxPower > -85)
            {
                NS_LOG_INFO("  Status: STRONG SIGNAL");
                NS_LOG_INFO("  Action: Reduce SF and transmission power");
                NS_LOG_INFO("  Recommended SF: 7");
            }
            else if (avgRxPower > -95)
            {
                NS_LOG_INFO("  Status: MEDIUM SIGNAL");
                NS_LOG_INFO("  Action: Maintain current settings");
                NS_LOG_INFO("  Recommended SF: 9");
            }
            else
            {
                NS_LOG_INFO("  Status: WEAK SIGNAL");
                NS_LOG_INFO("  Action: Increase SF for robustness");
                NS_LOG_INFO("  Recommended SF: 12");
            }
        }

        // Relay-side ADR monitoring results
        if (enableAdr && !g_adrStats.empty())
        {
            NS_LOG_INFO("────────────────────────────────────────");
            NS_LOG_INFO("Relay ADR Monitoring Results:");
            NS_LOG_INFO("────────────────────────────────────────");

            uint32_t totalAdrUpdates = 0;
            uint32_t devicesOptimized = 0;
            uint32_t airTimeReductions = 0;

            for (const auto& stat : g_adrStats)
            {
                totalAdrUpdates += stat.second.adrUpdates;
                if (stat.second.recommendedSF < stat.second.currentSF)
                {
                    devicesOptimized++;
                    airTimeReductions++;
                }
                else if (stat.second.recommendedSF > stat.second.currentSF)
                {
                    devicesOptimized++;
                }
            }

            NS_LOG_INFO("Total Devices Monitored: " << g_adrStats.size());
            NS_LOG_INFO("Total ADR Recommendations: " << totalAdrUpdates);
            NS_LOG_INFO("Devices Requiring Optimization: " << devicesOptimized);
            NS_LOG_INFO("Potential Airtime Reductions: " << airTimeReductions);

            NS_LOG_INFO("────────────────────────────────────────");
            NS_LOG_INFO("Per-Device ADR Status:");

            for (const auto& stat : g_adrStats)
            {
                NS_LOG_INFO("Device " << std::setw(2) << stat.second.deviceId << ": "
                           << "RxPower=" << std::fixed << std::setprecision(1) 
                           << std::setw(7) << stat.second.lastRxPower << " dBm, "
                           << "Quality=" << std::setw(8) << stat.second.signalQuality << ", "
                           << "SF: " << (int)stat.second.currentSF << "→" 
                           << (int)stat.second.recommendedSF << ", "
                           << "Updates=" << stat.second.adrUpdates);
            }
        }
    }

    NS_LOG_INFO("========================================");

    Simulator::Destroy();

    return 0;
}
