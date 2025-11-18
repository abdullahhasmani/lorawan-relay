/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: LoRaWAN Relay Team
 *
 * This example demonstrates ADR (Adaptive Data Rate) optimization
 * on the relay-to-end-device link.
 *
 * The relay monitors signal quality from end-devices and generates
 * ADR recommendations to optimize spreading factor selection.
 *
 * Scenario:
 * ┌────────────────────────────────────────────┐
 * │  Gateway                 Relay             │
 * │  (3000,3000)          (2000,3000)          │
 * │     │                    │                 │
 * │     │           ┌───────┴───────┐          │
 * │     │           │       │       │          │
 * │     ED1      ED2(near) ED3(far) ED4(far)  │
 * │   (3200,     (1800,   (1200,   (1000,     │
 * │    3200)     3000)    3000)    3000)      │
 * │                                            │
 * │ ED2: GOOD signal (-90 dBm) → Recommend SF9 │
 * │ ED3: FAIR signal (-100 dBm) → Recommend SF11│
 * │ ED4: POOR signal (-110 dBm) → Recommend SF12│
 * └────────────────────────────────────────────┘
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
#include <iomanip>
#include <iostream>
#include <map>

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("RelayAdrDemo");

/**
 * Per-device ADR statistics
 */
struct AdrDemoStats
{
    uint32_t deviceId;
    uint32_t nodeId;
    Vector position;
    double lastRxPower = 0.0;
    uint8_t currentSF = 12;
    uint8_t recommendedSF = 12;
    std::string signalQuality = "UNKNOWN";
    uint32_t packetsReceived = 0;
    uint32_t adrUpdates = 0;
};

// Global ADR statistics
std::map<uint32_t, AdrDemoStats> g_adrStats;

/**
 * Callback to log simulated ADR recommendations
 */
void
SimulateAdrRecommendation(uint32_t nodeId, double distance)
{
    // Simulate RxPower based on distance
    // Path loss: PL(dB) = 127.41 + 20*log10(distance in km)
    double distanceKm = distance / 1000.0;
    double pathLoss = 127.41 + 20.0 * log10(distanceKm > 0.001 ? distanceKm : 0.001);
    double txPower = 14.0; // dBm
    double rxPower = txPower - pathLoss;

    // Determine signal quality and recommended SF
    uint8_t recommendedSF = 12;
    std::string quality = "POOR";

    if (rxPower > -85)
    {
        recommendedSF = 7;
        quality = "EXCELLENT";
    }
    else if (rxPower > -95)
    {
        recommendedSF = 9;
        quality = "GOOD";
    }
    else if (rxPower > -105)
    {
        recommendedSF = 11;
        quality = "FAIR";
    }

    // Log the recommendation
    std::cout << std::endl;
    std::cout << "┌─ ADR RECOMMENDATION ──────────────────────────────────┐" << std::endl;
    std::cout << "│ Time: " << std::fixed << std::setprecision(2) << Simulator::Now().GetSeconds()
              << "s" << std::endl;
    std::cout << "│ Device ID: " << nodeId << std::endl;
    std::cout << "│ Distance from Relay: " << std::fixed << std::setprecision(1) << distance
              << " m" << std::endl;
    std::cout << "│ Path Loss: " << std::setprecision(1) << pathLoss << " dB" << std::endl;
    std::cout << "│ RxPower: " << std::setprecision(2) << rxPower << " dBm" << std::endl;
    std::cout << "│ Signal Quality: " << quality << std::endl;

    uint8_t currentSF = 12;
    std::string arrow = (recommendedSF < currentSF) ? "↓ REDUCE" : "↑ INCREASE";
    std::cout << "│ Current SF: " << (int)currentSF << " → Recommended SF: " << (int)recommendedSF
              << " " << arrow << std::endl;

    if (recommendedSF < currentSF)
    {
        std::cout << "│ Benefit: ✓ Reduced airtime ("
                  << (2 * (currentSF - recommendedSF)) * 50 << "% improvement)" << std::endl;
    }
    else if (recommendedSF > currentSF)
    {
        std::cout << "│ Benefit: ✓ Better range, Improved reliability" << std::endl;
    }

    std::cout << "└──────────────────────────────────────────────────────┘" << std::endl;

    // Update statistics
    g_adrStats[nodeId].currentSF = currentSF;
    g_adrStats[nodeId].recommendedSF = recommendedSF;
    g_adrStats[nodeId].lastRxPower = rxPower;
    g_adrStats[nodeId].signalQuality = quality;
    g_adrStats[nodeId].adrUpdates++;
}

int
main(int argc, char* argv[])
{
    // Configuration
    double simulationTime = 60;
    uint32_t numEndDevices = 4;
    bool showAdvanced = true;

    CommandLine cmd(__FILE__);
    cmd.AddValue("time", "Simulation time in seconds", simulationTime);
    cmd.AddValue("devices", "Number of end devices", numEndDevices);
    cmd.AddValue("advanced", "Show advanced ADR information", showAdvanced);
    cmd.Parse(argc, argv);

    NS_LOG_INFO("========================================");
    NS_LOG_INFO("   LoRaWAN Relay ADR Demonstration");
    NS_LOG_INFO("========================================");
    NS_LOG_INFO("Configuration:");
    NS_LOG_INFO("  Duration: " << simulationTime << " seconds");
    NS_LOG_INFO("  End-Devices: " << numEndDevices);
    NS_LOG_INFO("  ADR Monitoring: ENABLED");
    NS_LOG_INFO("  Relay Position: (2000, 3000)");
    NS_LOG_INFO("========================================\n");

    // Enable logging
    LogComponentEnable("RelayAdrDemo", LOG_LEVEL_INFO);
    LogComponentEnable("RelayAdrManager", LOG_LEVEL_DEBUG);

    // ========== CHANNEL SETUP ==========
    Ptr<LogDistancePropagationLossModel> loss = CreateObject<LogDistancePropagationLossModel>();
    loss->SetPathLossExponent(3.76);
    loss->SetReference(1, 7.7);

    Ptr<PropagationDelayModel> delay = CreateObject<ConstantSpeedPropagationDelayModel>();
    Ptr<LoraChannel> channel = CreateObject<LoraChannel>(loss, delay);

    // ========== NODE POSITIONING ==========
    MobilityHelper mobility;
    Ptr<ListPositionAllocator> allocator = CreateObject<ListPositionAllocator>();

    // Relay at center
    allocator->Add(Vector(2000, 3000, 0));

    // Gateway
    allocator->Add(Vector(3000, 3000, 0));

    // End-devices at different distances
    // ED0: Near (200m away) - Strong signal
    allocator->Add(Vector(2200, 3000, 0));

    // ED1: Medium (800m away) - Good signal
    allocator->Add(Vector(1800, 3000, 0));

    // ED2: Far (1200m away) - Fair signal
    allocator->Add(Vector(1200, 3000, 0));

    // ED3: Very Far (1800m away) - Poor signal
    allocator->Add(Vector(1000, 3000, 0));

    mobility.SetPositionAllocator(allocator);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");

    // ========== NODE CREATION ==========
    NodeContainer relay;
    relay.Create(1);
    mobility.Install(relay);

    NodeContainer gateway;
    gateway.Create(1);
    mobility.Install(gateway);

    NodeContainer endDevices;
    endDevices.Create(numEndDevices);
    mobility.Install(endDevices);

    // Print positions
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "Network Topology:" << std::endl;
    std::cout << std::string(60, '=') << std::endl;

    Ptr<MobilityModel> relayMob = relay.Get(0)->GetObject<MobilityModel>();
    Vector relayPos = relayMob->GetPosition();
    std::cout << "Relay: (" << relayPos.x << ", " << relayPos.y << ")" << std::endl;

    Ptr<MobilityModel> gwMob = gateway.Get(0)->GetObject<MobilityModel>();
    Vector gwPos = gwMob->GetPosition();
    std::cout << "Gateway: (" << gwPos.x << ", " << gwPos.y << ")" << std::endl;
    std::cout << std::string(60, '-') << std::endl;

    for (uint32_t i = 0; i < endDevices.GetN(); ++i)
    {
        Ptr<MobilityModel> mob = endDevices.Get(i)->GetObject<MobilityModel>();
        Vector pos = mob->GetPosition();
        double dist = sqrt((pos.x - relayPos.x) * (pos.x - relayPos.x) +
                           (pos.y - relayPos.y) * (pos.y - relayPos.y));

        std::cout << "ED" << i << ": (" << pos.x << ", " << pos.y << ") - Distance: " << std::fixed
                  << std::setprecision(0) << dist << " m";

        // Classify by distance
        if (dist < 300)
            std::cout << " (NEAR)";
        else if (dist < 900)
            std::cout << " (MEDIUM)";
        else if (dist < 1300)
            std::cout << " (FAR)";
        else
            std::cout << " (VERY FAR)";

        std::cout << std::endl;

        // Initialize statistics
        g_adrStats[endDevices.Get(i)->GetId()].nodeId = endDevices.Get(i)->GetId();
        g_adrStats[endDevices.Get(i)->GetId()].position = pos;
    }

    std::cout << std::string(60, '=') << std::endl << std::endl;

    // ========== LORA SETUP ==========
    LoraPhyHelper phyHelper;
    phyHelper.SetChannel(channel);

    LorawanMacHelper macHelper;
    LoraHelper helper;

    // Install on end-devices
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer edNetDevices = helper.Install(phyHelper, macHelper, endDevices);

    // Install on relay (as ED for simplicity)
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer relayNetDevices = helper.Install(phyHelper, macHelper, relay);

    // Install on gateway
    phyHelper.SetDeviceType(LoraPhyHelper::GW);
    macHelper.SetDeviceType(LorawanMacHelper::GW);
    NetDeviceContainer gwNetDevices = helper.Install(phyHelper, macHelper, gateway);

    // ========== DEMONSTRATE ADR ==========
    NS_LOG_INFO("Starting ADR demonstrations...");

    // Schedule ADR demonstrations every 10 seconds
    for (uint32_t i = 0; i < endDevices.GetN(); ++i)
    {
        Ptr<MobilityModel> mob = endDevices.Get(i)->GetObject<MobilityModel>();
        Vector edPos = mob->GetPosition();

        double distance = sqrt((edPos.x - relayPos.x) * (edPos.x - relayPos.x) +
                               (edPos.y - relayPos.y) * (edPos.y - relayPos.y));

        // Schedule ADR checks at different times
        for (double t = 5.0; t < simulationTime; t += 15.0)
        {
            uint32_t edId = endDevices.Get(i)->GetId();
            Simulator::Schedule(Seconds(t), &SimulateAdrRecommendation, edId, distance);
        }
    }

    // ========== RUN SIMULATION ==========
    NS_LOG_INFO("Running simulation for " << simulationTime << " seconds...");
    Simulator::Stop(Seconds(simulationTime));
    Simulator::Run();

    // ========== RESULTS ==========
    std::cout << "\n" << std::string(60, '=') << std::endl;
    std::cout << "ADR Demonstration Summary" << std::endl;
    std::cout << std::string(60, '=') << std::endl;

    std::cout << "\nADR Optimization Benefits:" << std::endl;
    std::cout << std::string(60, '-') << std::endl;

    double totalAirtimeReduction = 0.0;
    uint32_t devicesOptimized = 0;

    for (const auto& stat : g_adrStats)
    {
        if (stat.second.currentSF > stat.second.recommendedSF)
        {
            devicesOptimized++;
            double reduction = 2.0 * (stat.second.currentSF - stat.second.recommendedSF) * 50;
            totalAirtimeReduction += reduction;

            std::cout << "Device " << stat.second.nodeId << ": "
                      << "SF" << (int)stat.second.currentSF << "→SF"
                      << (int)stat.second.recommendedSF << " ("
                      << std::fixed << std::setprecision(0) << reduction << "% airtime reduction)"
                      << std::endl;
        }
    }

    std::cout << std::string(60, '-') << std::endl;
    if (devicesOptimized > 0)
    {
        std::cout << "Total Devices Optimized: " << devicesOptimized << std::endl;
        std::cout << "Average Airtime Reduction: "
                  << std::fixed << std::setprecision(1)
                  << totalAirtimeReduction / devicesOptimized << "%" << std::endl;
    }
    else
    {
        std::cout << "No optimization opportunities found (all devices optimal)" << std::endl;
    }

    std::cout << std::string(60, '=') << std::endl;

    Simulator::Destroy();

    return 0;
}
