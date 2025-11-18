/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: ADR Enhancement for LoRaWAN Relay
 *
 * This file defines ADR (Adaptive Data Rate) management for relay nodes.
 * It monitors signal quality from end-devices and generates ADR commands
 * to optimize transmission parameters on the relay-to-end-device link.
 */

#ifndef RELAY_ADR_H
#define RELAY_ADR_H

#include "ns3/core-module.h"
#include "ns3/object.h"
#include <map>
#include <cstdint>

namespace ns3
{
namespace lorawan
{

/**
 * @ingroup lorawan
 *
 * ADR Manager for Relay Nodes
 *
 * This component manages Adaptive Data Rate (ADR) for communications between
 * end-devices and relay nodes. It:
 * - Tracks signal strength from each end-device
 * - Calculates average received power over a window
 * - Recommends optimal spreading factors based on signal quality
 * - Generates ADR MAC commands for downlink transmission
 *
 * ADR Strategy (based on LoRaWAN regional parameters):
 * - RxPower > -85 dBm:  Use SF7 (highest data rate, lowest time-on-air)
 * - RxPower -85 to -95: Use SF9 (balanced data rate and range)
 * - RxPower -95 to -105: Use SF11 (extended range)
 * - RxPower < -105 dBm: Use SF12 (maximum range, lowest data rate)
 */
class RelayAdrManager : public Object
{
public:
    static TypeId GetTypeId();
    
    RelayAdrManager();
    virtual ~RelayAdrManager();

    /**
     * Record a received packet from an end-device.
     * Updates signal quality tracking for that device.
     *
     * @param deviceAddress The address/ID of the end-device
     * @param rxPower Receive power in dBm
     * @param frequency Transmission frequency in Hz
     * @param currentSF Current spreading factor being used
     */
    void RecordRxPower(uint32_t deviceAddress, double rxPower, uint32_t frequency, uint8_t currentSF);

    /**
     * Get the recommended spreading factor for a device.
     * Based on average received power over a window.
     *
     * @param deviceAddress The device address
     * @return Recommended spreading factor (7-12), or 0 if insufficient data
     */
    uint8_t GetRecommendedSF(uint32_t deviceAddress);

    /**
     * Get the average received power for a device.
     *
     * @param deviceAddress The device address
     * @return Average RxPower in dBm, or 0.0 if no data
     */
    double GetAverageRxPower(uint32_t deviceAddress);

    /**
     * Get the signal quality assessment.
     *
     * @param deviceAddress The device address
     * @return String describing signal quality: "EXCELLENT", "GOOD", "FAIR", or "POOR"
     */
    std::string GetSignalQuality(uint32_t deviceAddress);

    /**
     * Check if a device's signal has changed significantly.
     * Determines if ADR command should be sent.
     *
     * @param deviceAddress The device address
     * @param rxPower Current received power
     * @return true if change exceeds threshold for ADR update
     */
    bool SignalChanged(uint32_t deviceAddress, double rxPower);

    /**
     * Reset statistics for a specific device.
     *
     * @param deviceAddress The device address
     */
    void ResetDeviceStats(uint32_t deviceAddress);

    /**
     * Enable/disable ADR for the relay.
     *
     * @param enable true to enable ADR processing
     */
    void SetAdrEnabled(bool enable);

    /**
     * Set the number of samples to use for averaging RxPower.
     *
     * @param window Number of recent samples to average
     */
    void SetAverageWindow(uint32_t window);

    /**
     * Set the threshold for significant signal change (in dB).
     * If signal changes by more than this, ADR command is triggered.
     *
     * @param threshold Threshold in dB
     */
    void SetSignalChangeThreshold(double threshold);

private:
    /**
     * Internal structure to track per-device statistics
     */
    struct DeviceAdrState
    {
        uint32_t deviceAddress;
        std::vector<double> rxPowerSamples;  // Circular buffer of recent RxPower readings
        double averageRxPower;
        uint8_t currentSF;
        uint8_t lastRecommendedSF;
        uint32_t packetsReceived;
        uint32_t adrUpdates;
        Time lastAdrUpdate;
    };

    bool m_adrEnabled;
    uint32_t m_averageWindow;
    double m_signalChangeThreshold;

    // Map of device address to ADR state
    std::map<uint32_t, DeviceAdrState> m_deviceStats;

    /**
     * Calculate recommended SF based on average RxPower.
     *
     * @param avgRxPower Average received power in dBm
     * @return Recommended spreading factor
     */
    uint8_t CalculateRecommendedSF(double avgRxPower);
};

} // namespace lorawan
} // namespace ns3

#endif /* RELAY_ADR_H */
