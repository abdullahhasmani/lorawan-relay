#ifndef LORAWAN_RELAY_H
#define LORAWAN_RELAY_H

#include "ns3/application.h"
#include "ns3/address.h"
#include "ns3/socket.h"
#include "ns3/core-module.h" // Use core-module instead of individual headers

namespace ns3
{
namespace lorawan
{

/**
 * @ingroup lorawan
 *
 * LoRaWAN Relay Application for intermediate packet forwarding.
 *
 * This application implements a relay node that forwards LoRaWAN uplink packets from
 * end-devices to a network server. The relay preserves critical packet information
 * (receive power and frequency) in LoraTag objects, which enables ADR (Adaptive Data Rate)
 * algorithms at the network server to optimize spreading factors based on actual channel
 * conditions observed at the relay.
 *
 * Key Features:
 * - Extracts and validates LoRaWAN frames using proper header parsing
 * - Filters Join-Request and Join-Accept frames (MAC commands only)
 * - Forwards data frames with configurable delay
 * - Preserves LoraTag information (RxPower, Frequency, SF) for ADR processing
 * - Supports MAC commands: 0x40 (RelayConfReq - update delay), 0x41 (timing parameters)
 * - Configurable CAD periodicity, symbol delay, and timing offset
 */
class LoRaWanRelay : public Application
{
public:
  static TypeId GetTypeId (void);
  LoRaWanRelay ();
  virtual ~LoRaWanRelay ();

  // Setters for configuration
  /**
   * Set the delay before forwarding uplink packets to the network server.
   * @param delay The forwarding delay
   */
  void SetForwardDelay (Time delay);
  
  /**
   * Set the network server address for uplink forwarding.
   * @param addr The network server socket address
   */
  void SetNetworkServerAddress (Address addr);

  // Setters for timing parameters (Phase 1)
  /**
   * Set the CAD (Channel Activity Detection) periodicity.
   * @param period Time between consecutive CAD scans
   */
  void SetCADPeriodicity (Time period);
  
  /**
   * Set the number of symbols for CAD-to-RX mode switching.
   * @param symbols Number of symbols delay for CAD-to-RX switching
   */
  void SetCadToRx (uint32_t symbols);
  
  /**
   * Set the time offset from start of scan to end of WOR (Wake-on-Radio) preamble.
   * @param offset Time offset value
   */
  void SetTOffset (Time offset);

private:
  virtual void StartApplication (void);
  virtual void StopApplication (void);

  /**
   * Handle uplink packets received from end-devices.
   * Extracts LoraTag information, performs frame filtering, and schedules forwarding.
   * @param socket The socket receiving the packet
   */
  void HandleRead (Ptr<Socket> socket);
  
  /**
   * Forward an uplink packet to the network server while preserving LoraTag.
   * The LoraTag containing receive power and frequency information is preserved
   * for use by ADR algorithms at the network server.
   * @param packet The packet to forward (includes LoraTag with RxPower and Frequency)
   * @param from The source address of the packet
   */
  void ForwardPacket (Ptr<Packet> packet, Address from);

  /**
   * Handle downlink packets received from the network server.
   * @param socket The socket receiving the packet
   */
  void HandleDownlink (Ptr<Socket> socket);

  Ptr<Socket> m_socket;          // Uplink socket for receiving/sending uplink packets.
  Ptr<Socket> m_downlinkSocket;  // Downlink socket for receiving downlink packets.
  Address m_networkServerAddr;   // Network server address for uplink forwarding.
  EventId m_forwardEvent;        // Event scheduled for forwarding.
  Time m_forwardDelay;           // Delay before forwarding an uplink packet.

  // Timing parameters (Phase 1)
  Time m_CADPeriodicity;         // Time between consecutive CAD scans.
  uint32_t m_CadToRx;            // Number of symbols delay for CAD-to-RX switching.
  Time m_TOffset;                // Time offset from start of scan to end of WOR preamble.
};

} // namespace lorawan
} // namespace ns3

#endif // LORAWAN_RELAY_H
