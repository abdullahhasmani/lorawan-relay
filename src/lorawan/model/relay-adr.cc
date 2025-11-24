/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: ADR Enhancement for LoRaWAN Relay
 */

#include "relay-adr.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include <algorithm>
#include <numeric>
#include <iomanip>

namespace ns3
{
namespace lorawan
{

NS_LOG_COMPONENT_DEFINE("RelayAdrManager");
NS_OBJECT_ENSURE_REGISTERED(RelayAdrManager);

TypeId
RelayAdrManager::GetTypeId()
{
    static TypeId tid = TypeId("ns3::RelayAdrManager")
                            .SetParent<Object>()
                            .SetGroupName("LoRaWan")
                            .AddConstructor<RelayAdrManager>()
                            .AddAttribute("AdrEnabled",
                                        "Enable ADR processing on relay",
                                        BooleanValue(true),
                                        MakeBooleanAccessor(&RelayAdrManager::m_adrEnabled),
                                        MakeBooleanChecker())
                            .AddAttribute("AverageWindow",
                                        "Number of samples to use for RxPower averaging",
                                        UintegerValue(10),
                                        MakeUintegerAccessor(&RelayAdrManager::m_averageWindow),
                                        MakeUintegerChecker<uint32_t>())
                            .AddAttribute("SignalChangeThreshold",
                                        "Threshold (dB) for significant signal change detection",
                                        DoubleValue(3.0),
                                        MakeDoubleAccessor(&RelayAdrManager::m_signalChangeThreshold),
                                        MakeDoubleChecker<double>());
    return tid;
}

RelayAdrManager::RelayAdrManager()
    : m_adrEnabled(true),
      m_averageWindow(10),
      m_signalChangeThreshold(3.0)
{
    NS_LOG_FUNCTION(this);
}

RelayAdrManager::~RelayAdrManager()
{
    NS_LOG_FUNCTION(this);
}

void
RelayAdrManager::RecordRxPower(uint32_t deviceAddress, double rxPower, uint32_t frequency,
                                uint8_t currentSF)
{
    NS_LOG_FUNCTION(this << deviceAddress << rxPower << frequency << unsigned(currentSF));

    if (!m_adrEnabled)
    {
        return;
    }

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        // First time seeing this device
        DeviceAdrState state;
        state.deviceAddress = deviceAddress;
        state.averageRxPower = rxPower;
        state.currentSF = currentSF;
        state.lastRecommendedSF = currentSF;
        state.packetsReceived = 1;
        state.adrUpdates = 0;
        state.lastAdrUpdate = Simulator::Now();

        state.rxPowerSamples.push_back(rxPower);

        m_deviceStats[deviceAddress] = state;

        NS_LOG_INFO("New device " << deviceAddress << " registered - Initial RxPower="
                                  << std::fixed << std::setprecision(2) << rxPower << " dBm");
    }
    else
    {
        // Update existing device
        DeviceAdrState& state = it->second;
        state.packetsReceived++;

        // Add new sample and maintain circular buffer
        state.rxPowerSamples.push_back(rxPower);
        if (state.rxPowerSamples.size() > m_averageWindow)
        {
            state.rxPowerSamples.erase(state.rxPowerSamples.begin());
        }

        // Calculate average
        double sum = std::accumulate(state.rxPowerSamples.begin(), state.rxPowerSamples.end(), 0.0);
        state.averageRxPower = sum / state.rxPowerSamples.size();
        state.currentSF = currentSF;

        NS_LOG_DEBUG("Device " << deviceAddress << " - RxPower=" << std::fixed
                               << std::setprecision(2) << rxPower << " dBm, Average="
                               << state.averageRxPower << " dBm, Samples="
                               << state.rxPowerSamples.size());
    }
}

uint8_t
RelayAdrManager::GetRecommendedSF(uint32_t deviceAddress)
{
    NS_LOG_FUNCTION(this << deviceAddress);

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        NS_LOG_WARN("No ADR data for device " << deviceAddress);
        return 0;  // No data
    }

    const DeviceAdrState& state = it->second;
    if (state.rxPowerSamples.empty())
    {
        return 0;
    }

    uint8_t recommendedSF = CalculateRecommendedSF(state.averageRxPower);
    return recommendedSF;
}

double
RelayAdrManager::GetAverageRxPower(uint32_t deviceAddress)
{
    NS_LOG_FUNCTION(this << deviceAddress);

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        return 0.0;
    }

    return it->second.averageRxPower;
}

std::string
RelayAdrManager::GetSignalQuality(uint32_t deviceAddress)
{
    NS_LOG_FUNCTION(this << deviceAddress);

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        return "UNKNOWN";
    }

    double avgPower = it->second.averageRxPower;

    if (avgPower > -85)
    {
        return "EXCELLENT";
    }
    else if (avgPower > -95)
    {
        return "GOOD";
    }
    else if (avgPower > -105)
    {
        return "FAIR";
    }
    else
    {
        return "POOR";
    }
}

bool
RelayAdrManager::SignalChanged(uint32_t deviceAddress, double rxPower)
{
    NS_LOG_FUNCTION(this << deviceAddress << rxPower);

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        // New device - report change
        return true;
    }

    double change = std::abs(rxPower - it->second.averageRxPower);
    if (change > m_signalChangeThreshold)
    {
        NS_LOG_INFO("Signal change detected for device " << deviceAddress << ": "
                                                         << std::fixed
                                                         << std::setprecision(2) << change
                                                         << " dB (threshold=" << m_signalChangeThreshold
                                                         << " dB)");
        return true;
    }

    return false;
}

void
RelayAdrManager::ResetDeviceStats(uint32_t deviceAddress)
{
    NS_LOG_FUNCTION(this << deviceAddress);

    auto it = m_deviceStats.find(deviceAddress);
    if (it != m_deviceStats.end())
    {
        m_deviceStats.erase(it);
        NS_LOG_INFO("Reset ADR stats for device " << deviceAddress);
    }
}

void
RelayAdrManager::SetAdrEnabled(bool enable)
{
    NS_LOG_FUNCTION(this << enable);
    m_adrEnabled = enable;
}

void
RelayAdrManager::SetAverageWindow(uint32_t window)
{
    NS_LOG_FUNCTION(this << window);
    m_averageWindow = std::max(1u, window);
}

void
RelayAdrManager::SetSignalChangeThreshold(double threshold)
{
    NS_LOG_FUNCTION(this << threshold);
    m_signalChangeThreshold = std::max(0.1, threshold);
}

uint8_t
RelayAdrManager::CalculateRecommendedSF(double avgRxPower)
{
    NS_LOG_FUNCTION(this << avgRxPower);

    // ADR Algorithm: Link Budget based SF selection
    // Based on EU868 LoRaWAN parameters

    if (avgRxPower > -85)
    {
        // Excellent signal - minimize airtime
        NS_LOG_DEBUG("ADR recommendation: SF7 (excellent signal, avgRxPower=" << std::fixed
                                                                              << std::setprecision(2)
                                                                              << avgRxPower << " dBm)");
        return 7;
    }
    else if (avgRxPower > -95)
    {
        // Good signal - balanced approach
        NS_LOG_DEBUG("ADR recommendation: SF9 (good signal, avgRxPower=" << std::fixed
                                                                        << std::setprecision(2)
                                                                        << avgRxPower << " dBm)");
        return 9;
    }
    else if (avgRxPower > -105)
    {
        // Fair signal - extend range
        NS_LOG_DEBUG("ADR recommendation: SF11 (fair signal, avgRxPower=" << std::fixed
                                                                         << std::setprecision(2)
                                                                         << avgRxPower << " dBm)");
        return 11;
    }
    else
    {
        // Poor signal - maximum range
        NS_LOG_DEBUG("ADR recommendation: SF12 (poor signal, avgRxPower=" << std::fixed
                                                                         << std::setprecision(2)
                                                                         << avgRxPower << " dBm)");
        return 12;
    }
}

std::vector<uint8_t>
RelayAdrManager::GenerateLinkAdrReq(uint32_t deviceAddress,
                                    uint8_t dataRate,
                                    uint8_t txPower,
                                    uint16_t channelMask,
                                    uint8_t redundancy)
{
    NS_LOG_FUNCTION(this << deviceAddress << unsigned(dataRate) << unsigned(txPower) 
                         << std::hex << channelMask << std::dec << unsigned(redundancy));

    std::vector<uint8_t> command;

    // LinkAdrReq MAC Command ID
    command.push_back(0x03);

    // DataRateAndTxPower byte
    // Bits 7-4: DataRate (0-15)
    // Bits 3-0: TxPower (0-15)
    dataRate = std::min(dataRate, uint8_t(15));
    txPower = std::min(txPower, uint8_t(15));
    uint8_t drAndPower = (dataRate << 4) | (txPower & 0x0F);
    command.push_back(drAndPower);

    // Channel Mask (2 bytes, little-endian)
    command.push_back(channelMask & 0xFF);
    command.push_back((channelMask >> 8) & 0xFF);

    // Redundancy byte
    // Bits 7-4: Reserved (0)
    // Bits 3-1: Redundancy (0-7)
    // Bit 0:    ChMaskCntl (0-7)
    redundancy = redundancy & 0x7F;  // Ensure MSB is 0 (reserved)
    command.push_back(redundancy);

    NS_LOG_INFO("Generated LinkAdrReq for device " << deviceAddress << ": "
                                                    << "DataRate=" << unsigned(dataRate) 
                                                    << ", TxPower=" << unsigned(txPower)
                                                    << ", ChannelMask=0x" << std::hex << channelMask
                                                    << std::dec << ", Redundancy=" << unsigned(redundancy));

    return command;
}

std::vector<uint8_t>
RelayAdrManager::GenerateOptimalLinkAdrReq(uint32_t deviceAddress)
{
    NS_LOG_FUNCTION(this << deviceAddress);

    auto it = m_deviceStats.find(deviceAddress);
    if (it == m_deviceStats.end())
    {
        NS_LOG_WARN("No ADR data for device " << deviceAddress);
        return std::vector<uint8_t>();  // Empty vector
    }

    const DeviceAdrState& state = it->second;

    // Get recommended spreading factor
    uint8_t recommendedSF = CalculateRecommendedSF(state.averageRxPower);
    uint8_t dataRate = SpreadingFactorToDataRate(recommendedSF);

    // TX Power: EU868 default is 14 dBm, which maps to level 0
    uint8_t txPower = 0;

    // Channel Mask: EU868 has 3 channels (0, 1, 2), all enabled = 0x0007
    uint16_t channelMask = 0x0007;

    // Redundancy: Default = 0 (no redundancy)
    uint8_t redundancy = 0x00;

    NS_LOG_DEBUG("Optimal ADR recommendation for device " << deviceAddress 
                << ": SF=" << unsigned(recommendedSF) 
                << ", DataRate=" << unsigned(dataRate)
                << ", AvgRxPower=" << std::fixed << std::setprecision(2) << state.averageRxPower << " dBm");

    return GenerateLinkAdrReq(deviceAddress, dataRate, txPower, channelMask, redundancy);
}

uint8_t
RelayAdrManager::SpreadingFactorToDataRate(uint8_t spreadingFactor)
{
    // LoRaWAN EU868 mapping
    // SF12 → 0, SF11 → 1, SF10 → 2, SF9 → 3, SF8 → 4, SF7 → 5
    switch (spreadingFactor)
    {
    case 12:
        return 0;
    case 11:
        return 1;
    case 10:
        return 2;
    case 9:
        return 3;
    case 8:
        return 4;
    case 7:
        return 5;
    default:
        NS_LOG_WARN("Invalid spreading factor: " << unsigned(spreadingFactor) << ", returning SF12 (DR0)");
        return 0;
    }
}

uint8_t
RelayAdrManager::DataRateToSpreadingFactor(uint8_t dataRate)
{
    // Inverse mapping of SpreadingFactorToDataRate
    switch (dataRate)
    {
    case 0:
        return 12;
    case 1:
        return 11;
    case 2:
        return 10;
    case 3:
        return 9;
    case 4:
        return 8;
    case 5:
        return 7;
    default:
        NS_LOG_WARN("Invalid data rate: " << unsigned(dataRate) << ", returning SF12");
        return 12;
    }
}

uint8_t
RelayAdrManager::TxPowerToLoRaWanLevel(double txPowerDbm)
{
    // LoRaWAN EU868 TX Power levels (14 dBm baseline with 2 dB steps)
    // Level 0: 14 dBm, Level 1: 12 dBm, Level 2: 10 dBm, ... Level 15: -16 dBm
    // Formula: Power (dBm) = 14 - 2*Level

    // Clamp to valid range
    if (txPowerDbm >= 14)
    {
        return 0;
    }
    else if (txPowerDbm <= -16)
    {
        return 15;
    }
    else
    {
        // Calculate level: 14 - 2*Level = txPowerDbm => Level = (14 - txPowerDbm) / 2
        uint8_t level = static_cast<uint8_t>((14.0 - txPowerDbm) / 2.0);
        return std::min(level, uint8_t(15));
    }
}

} // namespace lorawan
} // namespace ns3
