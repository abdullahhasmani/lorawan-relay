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

    /**
     * Generate a LinkAdrReq MAC command for a device.
     * 
     * LoRaWAN MAC Command Format (0x03 LinkAdrReq):
     * Byte 0:     0x03 (MAC Command ID)
     * Byte 1:     DataRateAndTxPower
     *             - Bits 7-4: DataRate (0-15)
     *             - Bits 3-0: TxPower (0-15)
     * Bytes 2-3:  ChannelMask (16-bit mask for EU868: 3 channels)
     * Byte 4:     Redundancy
     *             - Bits 7-4: Reserved (0)
     *             - Bits 3-1: Redundancy (0-7)
     *             - Bit 0:    ChMaskCntl (0-7)
     *
     * @param deviceAddress The target end-device address
     * @param dataRate Target data rate (0-15, where 0=SF12, 1=SF11, ..., 5=SF7)
     * @param txPower Target transmit power level (0-15)
     * @param channelMask Channel mask (for EU868: 0x0007 enables all 3 channels)
     * @param redundancy Redundancy setting for LinkAdrReq
     * @return Vector of bytes representing the complete LinkAdrReq command
     */
    std::vector<uint8_t> GenerateLinkAdrReq(uint32_t deviceAddress,
                                            uint8_t dataRate,
                                            uint8_t txPower,
                                            uint16_t channelMask,
                                            uint8_t redundancy);

    /**
     * Generate a LinkAdrReq command based on current ADR recommendation.
     * Simplifies LinkAdrReq generation by automatically calculating optimal parameters.
     *
     * @param deviceAddress The target end-device address
     * @return Vector of bytes representing the LinkAdrReq command, or empty vector if no recommendation
     */
    std::vector<uint8_t> GenerateOptimalLinkAdrReq(uint32_t deviceAddress);

    /**
     * Convert spreading factor to data rate index.
     * LoRaWAN mapping (EU868):
     * - SF12 → DataRate 0
     * - SF11 → DataRate 1
     * - SF10 → DataRate 2
     * - SF9  → DataRate 3
     * - SF8  → DataRate 4
     * - SF7  → DataRate 5
     *
     * @param spreadingFactor Spreading factor (7-12)
     * @return Data rate index (0-5)
     */
    static uint8_t SpreadingFactorToDataRate(uint8_t spreadingFactor);

    /**
     * Convert data rate index to spreading factor.
     * Inverse of SpreadingFactorToDataRate.
     *
     * @param dataRate Data rate index (0-5)
     * @return Spreading factor (7-12)
     */
    static uint8_t DataRateToSpreadingFactor(uint8_t dataRate);

    /**
     * Convert transmit power recommendation to LoRaWAN power level.
     * LoRaWAN EU868 uses 14 dBm as baseline, with 2 dB steps.
     *
     * @param txPowerDbm Desired transmit power in dBm
     * @return LoRaWAN power level (0-15)
     */
    static uint8_t TxPowerToLoRaWanLevel(double txPowerDbm);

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
