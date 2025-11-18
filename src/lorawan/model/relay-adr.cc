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

} // namespace lorawan
} // namespace ns3
