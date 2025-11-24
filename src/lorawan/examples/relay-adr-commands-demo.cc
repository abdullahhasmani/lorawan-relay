/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: LoRaWAN Relay ADR Command Generation Demo
 */

#include "ns3/core-module.h"
#include "ns3/lorawan-module.h"
#include "ns3/log.h"
#include <iomanip>

using namespace ns3;
using namespace ns3::lorawan;

NS_LOG_COMPONENT_DEFINE("RelayAdrCommandsDemo");

int
main(int argc, char* argv[])
{
    LogComponentEnable("RelayAdrCommandsDemo", LOG_LEVEL_INFO);
    LogComponentEnable("RelayAdrManager", LOG_LEVEL_INFO);

    bool verbose = false;
    CommandLine cmd;
    cmd.AddValue("verbose", "Enable verbose output", verbose);
    cmd.Parse(argc, argv);

    if (verbose)
    {
        LogComponentEnable("RelayAdrManager", LOG_LEVEL_DEBUG);
    }

    Ptr<LoRaWanRelay> relay = CreateObject<LoRaWanRelay>();
    relay->SetAdrEnabled(true);
    relay->SetAdrAverageWindow(8);
    relay->SetAdrSignalChangeThreshold(2.5);

    Ptr<RelayAdrManager> adrManager = relay->GetAdrManager();

    std::cout << "\n╔════════════════════════════════════════════════════╗\n";
    std::cout << "║   LoRaWAN Relay ADR Command Generation Demo         ║\n";
    std::cout << "║   Demonstrating LinkAdrReq command generation       ║\n";
    std::cout << "╚════════════════════════════════════════════════════╝\n\n";

    std::cout << "Configuration:\n";
    std::cout << "  - ADR Enabled: Yes\n";
    std::cout << "  - Average Window: 8 samples\n";
    std::cout << "  - Signal Change Threshold: 2.5 dB\n\n";

    std::cout << "╔════════════════════════════════════════════════════╗\n";
    std::cout << "║    ADR Command Generation Examples                 ║\n";
    std::cout << "╚════════════════════════════════════════════════════╝\n\n";

    // Example 1
    std::cout << "Example 1: Excellent Signal (-80 dBm)\n";
    std::cout << "────────────────────────────────────\n";
    uint32_t devId1 = 1;
    for (int i = 0; i < 8; i++)
    {
        adrManager->RecordRxPower(devId1, -80.0 + (i % 3) - 1.0, 868100000, 12);
    }
    uint8_t sf1 = adrManager->GetRecommendedSF(devId1);
    std::cout << "  Recommended SF: " << unsigned(sf1) << "\n";
    std::vector<uint8_t> cmd1 = adrManager->GenerateOptimalLinkAdrReq(devId1);
    if (!cmd1.empty())
    {
        std::cout << "  LinkAdrReq Command (hex): ";
        for (uint8_t b : cmd1)
        {
            std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(b) << " ";
        }
        std::cout << std::dec << "\n";
    }
    std::cout << "\n";

    // Example 2
    std::cout << "Example 2: Fair Signal (-100 dBm)\n";
    std::cout << "─────────────────────────────────\n";
    uint32_t devId2 = 2;
    for (int i = 0; i < 8; i++)
    {
        adrManager->RecordRxPower(devId2, -100.0 + (i % 3) - 1.0, 868300000, 12);
    }
    uint8_t sf2 = adrManager->GetRecommendedSF(devId2);
    std::cout << "  Recommended SF: " << unsigned(sf2) << "\n";
    std::vector<uint8_t> cmd2 = adrManager->GenerateOptimalLinkAdrReq(devId2);
    if (!cmd2.empty())
    {
        std::cout << "  LinkAdrReq Command (hex): ";
        for (uint8_t b : cmd2)
        {
            std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(b) << " ";
        }
        std::cout << std::dec << "\n";
    }
    std::cout << "\n";

    // Example 3
    std::cout << "Example 3: Poor Signal (-115 dBm)\n";
    std::cout << "────────────────────────────────\n";
    uint32_t devId3 = 3;
    for (int i = 0; i < 8; i++)
    {
        adrManager->RecordRxPower(devId3, -115.0 + (i % 3) - 1.0, 868500000, 12);
    }
    uint8_t sf3 = adrManager->GetRecommendedSF(devId3);
    std::cout << "  Recommended SF: " << unsigned(sf3) << "\n";
    std::vector<uint8_t> cmd3 = adrManager->GenerateOptimalLinkAdrReq(devId3);
    if (!cmd3.empty())
    {
        std::cout << "  LinkAdrReq Command (hex): ";
        for (uint8_t b : cmd3)
        {
            std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(b) << " ";
        }
        std::cout << std::dec << "\n";
    }
    std::cout << "\n";

    // SF-to-DataRate mapping
    std::cout << "╔════════════════════════════════════════════════════╗\n";
    std::cout << "║    SF to DataRate Mapping (EU868)                  ║\n";
    std::cout << "╚════════════════════════════════════════════════════╝\n\n";
    for (uint8_t sf = 7; sf <= 12; sf++)
    {
        uint8_t dr = RelayAdrManager::SpreadingFactorToDataRate(sf);
        uint8_t sfBack = RelayAdrManager::DataRateToSpreadingFactor(dr);
        std::cout << "  SF" << unsigned(sf) << " ↔ DataRate " << unsigned(dr)
                  << " (verify: SF" << unsigned(sfBack) << ")\n";
    }
    std::cout << "\n";

    // Summary
    std::cout << "╔════════════════════════════════════════════════════╗\n";
    std::cout << "║    ADR Command Generation Summary                  ║\n";
    std::cout << "╚════════════════════════════════════════════════════╝\n\n";

    std::cout << "Device Status:\n";
    std::cout << "┌─────────┬──────────────┬──────────┐\n";
    std::cout << "│ Device  │ Current SF   │ Rec. SF  │\n";
    std::cout << "├─────────┼──────────────┼──────────┤\n";
    std::cout << "│ 1       │ 12           │ " << std::setw(8) << unsigned(sf1) << " │\n";
    std::cout << "│ 2       │ 12           │ " << std::setw(8) << unsigned(sf2) << " │\n";
    std::cout << "│ 3       │ 12           │ " << std::setw(8) << unsigned(sf3) << " │\n";
    std::cout << "└─────────┴──────────────┴──────────┘\n\n";

    std::cout << "Network Efficiency Improvements:\n";
    std::cout << "  Device 1: SF12 → SF" << unsigned(sf1) << " = " << (1 << (12 - sf1))
              << "x faster\n";
    std::cout << "  Device 2: SF12 → SF" << unsigned(sf2) << " = " << (1 << (12 - sf2))
              << "x faster\n";
    std::cout << "  Device 3: SF12 → SF" << unsigned(sf3) << " = " << (1 << (12 - sf3))
              << "x faster\n";

    std::cout << "\n✓ ADR Command Generation Demo Complete\n\n";

    return 0;
}
