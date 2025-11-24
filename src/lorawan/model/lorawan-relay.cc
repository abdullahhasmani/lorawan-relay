#include "lorawan-relay.h"
#include "lora-frame-header.h"
#include "lora-tag.h"
#include "lorawan-mac-header.h"
#include "mac-command.h"

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/packet.h"
#include "ns3/header.h"
#include "ns3/buffer.h"
#include "ns3/inet-socket-address.h"
#include "ns3/ipv4-address.h"
#include <cstring>
#include <functional>
#include <sstream>

namespace ns3
{
namespace lorawan
{

NS_LOG_COMPONENT_DEFINE("LoRaWanRelay");
NS_OBJECT_ENSURE_REGISTERED(LoRaWanRelay);

/**
 * Check if a packet is a MAC command frame (MType == 7 or tagged appropriately).
 *
 * @param packet The packet to check.
 * @return true if the packet is a MAC command, false otherwise.
 */
static bool
IsMacCommandFrame(Ptr<Packet> packet)
{
    NS_LOG_FUNCTION("IsMacCommandFrame");

    // Peek at the first byte to identify message type
    uint8_t firstByte = 0;
    if (packet->GetSize() > 0)
    {
        Ptr<Packet> copy = packet->Copy();
        copy->CopyData(&firstByte, 1);

        // Extract message type (bits 5-7 of first byte)
        uint8_t mtype = (firstByte >> 5) & 0x07;

        // MType == 7 is PROPRIETARY, often used for relay commands
        if (mtype == LorawanMacHeader::PROPRIETARY)
        {
            NS_LOG_INFO("Detected MAC command frame (PROPRIETARY type)");
            return true;
        }
    }
    return false;
}

/**
 * Check if a packet should be forwarded by the relay.
 * Filters out Join-Request frames and processes MAC commands.
 *
 * @param packet The packet to check.
 * @return true if the packet should be forwarded, false if it should be dropped.
 */
static bool
ShouldForwardFrame(Ptr<Packet> packet)
{
    NS_LOG_FUNCTION("ShouldForwardFrame");

    if (packet->GetSize() < 1)
    {
        NS_LOG_WARN("Packet too small to determine forwarding decision");
        return false;
    }

    // Peek at the first byte to identify message type
    uint8_t firstByte = 0;
    Ptr<Packet> copy = packet->Copy();
    copy->CopyData(&firstByte, 1);

    // Extract message type (bits 5-7 of first byte)
    uint8_t mtype = (firstByte >> 5) & 0x07;

    // Filter out Join-Request frames
    if (mtype == LorawanMacHeader::JOIN_REQUEST)
    {
        NS_LOG_INFO("Filtering Join-Request frame (MType=0)");
        return false;
    }

    // Filter out Join-Accept frames
    if (mtype == LorawanMacHeader::JOIN_ACCEPT)
    {
        NS_LOG_INFO("Filtering Join-Accept frame (MType=1)");
        return false;
    }

    // Forward data frames and other message types
    NS_LOG_DEBUG("Frame will be forwarded (MType=" << (uint32_t)mtype << ")");
    return true;
}

/**
 * Verify the Message Integrity Code (MIC) of a LoRaWAN packet.
 * Currently a placeholder that always returns true.
 * In production, this would verify the 4-byte MIC at the end of the packet.
 *
 * @param packet The packet to verify.
 * @return true if MIC is valid, false otherwise.
 */
static bool
VerifyMIC(Ptr<Packet> packet)
{
    NS_LOG_FUNCTION("VerifyMIC");

    // LoRaWAN packets end with a 4-byte MIC
    if (packet->GetSize() < 4)
    {
        NS_LOG_WARN("Packet too small to contain MIC");
        return false;
    }

    // Placeholder: Always return true for now
    // In a full implementation, this would:
    // 1. Extract the packet payload (all but last 4 bytes)
    // 2. Extract the MIC from the last 4 bytes
    // 3. Calculate expected MIC using the device's session keys
    // 4. Compare calculated vs. received MIC

    NS_LOG_DEBUG("MIC verification passed (placeholder)");
    return true;
}

/**
 * Process MAC commands received by the relay.
 *
 * Handles command ID 0x40 (RelayConfReq: update forward delay)
 * and 0x41 (timing update: CAD periodicity, CadToRx, TOffset).
 *
 * @param packet The MAC command packet to process.
 * @param relay Pointer to the relay instance for configuration updates.
 * @return true if the command was processed, false if there was an error.
 */
static bool
ProcessMacCommand(Ptr<Packet> packet, Ptr<LoRaWanRelay> relay)
{
    NS_LOG_FUNCTION("ProcessMacCommand");

    if (packet->GetSize() < 1)
    {
        NS_LOG_WARN("MAC command packet too short for command ID");
        return false;
    }

    // Create a copy and skip the MAC header if present
    Ptr<Packet> cmdPacket = packet->Copy();

    // Try to remove LorawanMacHeader if present (it's the first header)
    if (cmdPacket->GetSize() >= 1)
    {
        // Peek at first byte to determine size of MAC header
        uint8_t firstByte = 0;
        cmdPacket->CopyData(&firstByte, 1);

        // For PROPRIETARY frames, we may need to skip the MAC header
        // The MAC header is typically 1 byte (just MHDR)
        // In this simple case, assume command starts after 1-byte MHDR
        if (cmdPacket->GetSize() > 0)
        {
            cmdPacket->RemoveAtStart(1);
        }
    }

    if (cmdPacket->GetSize() < 1)
    {
        NS_LOG_WARN("Packet too short after removing MAC header");
        return false;
    }

    // Read command ID
    uint8_t commandId = 0;
    cmdPacket->CopyData(&commandId, 1);

    NS_LOG_INFO("Processing MAC command with ID: 0x" << std::hex << (uint32_t)commandId
                                                      << std::dec);

    // Handle RelayConfReq (command 0x40)
    if (commandId == 0x40)
    {
        NS_LOG_INFO("RelayConfReq command (0x40) detected");
        cmdPacket->RemoveAtStart(1); // Remove command ID

        if (cmdPacket->GetSize() < 2)
        {
            NS_LOG_WARN("RelayConfReq frame too short for new delay value");
            return false;
        }

        uint16_t newDelayMs = 0;
        cmdPacket->CopyData(reinterpret_cast<uint8_t*>(&newDelayMs), 2);

        // Convert from little-endian if needed
        NS_LOG_INFO("Updating forward delay to " << newDelayMs << " ms");
        relay->SetForwardDelay(MilliSeconds(newDelayMs));
        return true;
    }
    // Handle timing update command (command 0x41)
    else if (commandId == 0x41)
    {
        NS_LOG_INFO("Timing update command (0x41) detected");
        cmdPacket->RemoveAtStart(1); // Remove command ID

        // Expected format: 4 bytes CADPeriodicity + 1 byte CadToRx + 4 bytes TOffset = 9 bytes
        if (cmdPacket->GetSize() < 9)
        {
            NS_LOG_WARN("Timing update command too short (need 9 bytes, got " 
                       << cmdPacket->GetSize() << ")");
            return false;
        }

        uint32_t cadPeriodMs = 0;
        uint8_t cadToRx = 0;
        uint32_t tOffsetMs = 0;

        cmdPacket->CopyData(reinterpret_cast<uint8_t*>(&cadPeriodMs), 4);
        cmdPacket->RemoveAtStart(4);

        cmdPacket->CopyData(&cadToRx, 1);
        cmdPacket->RemoveAtStart(1);

        cmdPacket->CopyData(reinterpret_cast<uint8_t*>(&tOffsetMs), 4);

        NS_LOG_INFO("Timing update: CADPeriodicity=" << cadPeriodMs << " ms, CadToRx="
                                                      << (uint32_t)cadToRx << " symbols, TOffset="
                                                      << tOffsetMs << " ms");

        relay->SetCADPeriodicity(MilliSeconds(cadPeriodMs));
        relay->SetCadToRx(cadToRx);
        relay->SetTOffset(MilliSeconds(tOffsetMs));
        return true;
    }
    else
    {
        NS_LOG_WARN("Unrecognized MAC command ID: 0x" << std::hex << (uint32_t)commandId
                                                       << std::dec);
        return false;
    }
}

TypeId
LoRaWanRelay::GetTypeId (void)
{
  static TypeId tid = TypeId ("ns3::LoRaWanRelay")
    .SetParent<Application> ()
    .SetGroupName ("LoRaWan")
    .AddConstructor<LoRaWanRelay> ()
    .AddAttribute ("ForwardDelay",
                   "Delay before forwarding a received packet.",
                   TimeValue (MilliSeconds (100)),
                   MakeTimeAccessor (&LoRaWanRelay::m_forwardDelay),
                   MakeTimeChecker ())
    .AddAttribute ("NetworkServerAddress",
                   "Address of the network server to forward packets to.",
                   AddressValue (),
                   MakeAddressAccessor (&LoRaWanRelay::m_networkServerAddr),
                   MakeAddressChecker ())
    // Timing parameters from Phase 1:
    .AddAttribute ("CADPeriodicity",
                   "Time between consecutive CAD scans.",
                   TimeValue (Seconds (1)),
                   MakeTimeAccessor (&LoRaWanRelay::m_CADPeriodicity),
                   MakeTimeChecker ())
    .AddAttribute ("CadToRx",
                   "Number of symbols delay for CAD-to-RX mode switching.",
                   UintegerValue (8),
                   MakeUintegerAccessor (&LoRaWanRelay::m_CadToRx),
                   MakeUintegerChecker<uint32_t> ())
    .AddAttribute ("TOffset",
                   "Time offset from start of scan to end of WOR preamble.",
                   TimeValue (Seconds (0)),
                   MakeTimeAccessor (&LoRaWanRelay::m_TOffset),
                   MakeTimeChecker ())
    .AddAttribute ("AdrEnabled",
                   "Enable ADR monitoring on relay-to-enddevice link.",
                   BooleanValue (true),
                   MakeBooleanAccessor (&LoRaWanRelay::m_adrEnabled),
                   MakeBooleanChecker ());
  return tid;
}

LoRaWanRelay::LoRaWanRelay ()
  : m_socket (0),
    m_downlinkSocket (0),
    m_forwardDelay (MilliSeconds (100)),
    m_CADPeriodicity (Seconds (1)),
    m_CadToRx (8),
    m_TOffset (Seconds (0)),
    m_adrEnabled (true)
{
  NS_LOG_FUNCTION (this);
  m_adrManager = CreateObject<RelayAdrManager> ();
}

LoRaWanRelay::~LoRaWanRelay ()
{
  NS_LOG_FUNCTION (this);
}

void
LoRaWanRelay::SetForwardDelay (Time delay)
{
  m_forwardDelay = delay;
}

void
LoRaWanRelay::SetNetworkServerAddress (Address addr)
{
  m_networkServerAddr = addr;
}

void
LoRaWanRelay::SetCADPeriodicity (Time period)
{
  m_CADPeriodicity = period;
}

void
LoRaWanRelay::SetCadToRx (uint32_t symbols)
{
  m_CadToRx = symbols;
}

void
LoRaWanRelay::SetTOffset (Time offset)
{
  m_TOffset = offset;
}

void
LoRaWanRelay::SetAdrEnabled (bool enable)
{
  NS_LOG_FUNCTION (this << enable);
  m_adrEnabled = enable;
  if (m_adrManager)
  {
    m_adrManager->SetAdrEnabled (enable);
  }
}

Ptr<RelayAdrManager>
LoRaWanRelay::GetAdrManager (void)
{
  NS_LOG_FUNCTION (this);
  return m_adrManager;
}

void
LoRaWanRelay::SetAdrAverageWindow (uint32_t window)
{
  NS_LOG_FUNCTION (this << window);
  if (m_adrManager)
  {
    m_adrManager->SetAverageWindow (window);
  }
}

void
LoRaWanRelay::SetAdrSignalChangeThreshold (double threshold)
{
  NS_LOG_FUNCTION (this << threshold);
  if (m_adrManager)
  {
    m_adrManager->SetSignalChangeThreshold (threshold);
  }
}

uint8_t
LoRaWanRelay::GenerateAdrCommand (uint32_t deviceAddress)
{
  NS_LOG_FUNCTION (this << deviceAddress);
  if (!m_adrManager)
  {
    return 0;
  }
  return m_adrManager->GetRecommendedSF (deviceAddress);
}

void
LoRaWanRelay::StartApplication (void)
{
  NS_LOG_FUNCTION (this);
  if (!m_socket)
    {
      m_socket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
      m_socket->Bind (InetSocketAddress (Ipv4Address::GetAny (), 10000));
      m_socket->SetRecvCallback (MakeCallback (&LoRaWanRelay::HandleRead, this));
    }
  // Create a separate socket for downlink reception.
  if (!m_downlinkSocket)
    {
      m_downlinkSocket = Socket::CreateSocket (GetNode (), TypeId::LookupByName ("ns3::UdpSocketFactory"));
      m_downlinkSocket->Bind (InetSocketAddress (Ipv4Address::GetAny (), 30000));
      m_downlinkSocket->SetRecvCallback (MakeCallback (&LoRaWanRelay::HandleDownlink, this));
    }
}

void
LoRaWanRelay::StopApplication (void)
{
  NS_LOG_FUNCTION (this);
  if (m_socket)
    {
      m_socket->Close ();
      m_socket = 0;
    }
  if (m_downlinkSocket)
    {
      m_downlinkSocket->Close ();
      m_downlinkSocket = 0;
    }
  Simulator::Cancel (m_forwardEvent);
}

void
LoRaWanRelay::HandleRead(Ptr<Socket> socket)
{
    NS_LOG_FUNCTION(this << socket);
    Ptr<Packet> packet;
    Address from;

    while ((packet = socket->RecvFrom(from)))
    {
        NS_LOG_INFO("Relay received a packet of size " << packet->GetSize() << " bytes from "
                                                        << from);

        // Extract and preserve LoraTag information (receive power and frequency)
        // This information is crucial for ADR (Adaptive Data Rate) algorithms at the network server
        LoraTag tag;
        bool hasLoraTag = packet->PeekPacketTag(tag);
        if (hasLoraTag)
        {
            NS_LOG_DEBUG("LoraTag found - RxPower=" << tag.GetReceivePower() << " dBm, "
                                                     << "Frequency=" << tag.GetFrequency() << " Hz, "
                                                     << "SF=" << unsigned(tag.GetSpreadingFactor()));

            // NEW: Record RxPower for ADR on relay-to-enddevice link
            if (m_adrEnabled && m_adrManager)
            {
                // Use a simple device identifier based on sender address
                // In production, this would extract the actual DevAddr from the LoRaWAN frame
                // For now, we use the hash of the InetSocketAddress string representation
                std::stringstream ss;
                ss << from;
                std::hash<std::string> hasher;
                uint32_t deviceAddr = static_cast<uint32_t>(hasher(ss.str()) & 0xFFFFFFFF);
                
                m_adrManager->RecordRxPower(deviceAddr, 
                                           tag.GetReceivePower(), 
                                           tag.GetFrequency(),
                                           tag.GetSpreadingFactor());
                
                NS_LOG_DEBUG("ADR Manager recorded RxPower for device " << deviceAddr 
                            << ": " << tag.GetReceivePower() << " dBm");
                
                // Check if signal changed significantly - might warrant ADR update
                if (m_adrManager->SignalChanged(deviceAddr, tag.GetReceivePower()))
                {
                    uint8_t recommendedSF = m_adrManager->GetRecommendedSF(deviceAddr);
                    std::string quality = m_adrManager->GetSignalQuality(deviceAddr);
                    NS_LOG_INFO("ADR Update needed for device " << deviceAddr 
                               << " - Quality: " << quality 
                               << ", Recommended SF: " << unsigned(recommendedSF));
                }
            }
        }

        // Check if it's a MAC command frame
        if (IsMacCommandFrame(packet))
        {
            NS_LOG_INFO("MAC command frame detected, processing...");
            if (!ProcessMacCommand(packet, this))
            {
                NS_LOG_WARN("Failed to process MAC command; dropping packet");
                continue;
            }
            else
            {
                NS_LOG_INFO("MAC command processed successfully; not forwarding");
                continue;
            }
        }

        // Verify MIC of the packet
        if (!VerifyMIC(packet))
        {
            NS_LOG_WARN("MIC verification failed. Dropping packet.");
            continue;
        }

        // Check if the packet should be forwarded
        if (!ShouldForwardFrame(packet))
        {
            NS_LOG_INFO("Frame filtered by policy. Not forwarding.");
            continue;
        }

        // Schedule forwarding of the uplink packet after the configured delay
        // The packet copy will preserve the LoraTag with receive power and frequency
        NS_LOG_INFO("Scheduling uplink packet for forwarding (delay=" << m_forwardDelay << ")");
        Ptr<Packet> pktCopy = packet->Copy();
        
        // Verify that the copy preserves the LoraTag
        LoraTag tagCopy;
        if (pktCopy->PeekPacketTag(tagCopy))
        {
            NS_LOG_DEBUG("Packet copy preserves LoraTag - RxPower=" << tagCopy.GetReceivePower()
                                                                    << " dBm for ADR processing");
        }
        
        m_forwardEvent = Simulator::Schedule(m_forwardDelay, &LoRaWanRelay::ForwardPacket, this, pktCopy, from);
    }
}

void
LoRaWanRelay::HandleDownlink (Ptr<Socket> socket)
{
  NS_LOG_FUNCTION (this << socket);
  Ptr<Packet> packet;
  Address from;
  while ((packet = socket->RecvFrom (from)))
    {
      NS_LOG_INFO ("Relay received a downlink packet of size " << packet->GetSize () << " bytes");
      // For simplicity, forward the downlink packet to a broadcast address on port 10001.
      InetSocketAddress broadcastAddr = InetSocketAddress (Ipv4Address ("255.255.255.255"), 10001);
      NS_LOG_INFO ("Forwarding downlink packet to end-devices on port 10001.");
      m_socket->SendTo (packet, 0, broadcastAddr);
    }
}

void
LoRaWanRelay::ForwardPacket(Ptr<Packet> packet, Address from)
{
    NS_LOG_FUNCTION(this << packet);
    if (m_socket && m_networkServerAddr != Address())
    {
        NS_LOG_INFO("Forwarding uplink packet to network server at " << m_networkServerAddr);
        m_socket->SendTo(packet, 0, m_networkServerAddr);
    }
    else
    {
        NS_LOG_WARN("Cannot forward packet: socket or network server address not configured");
    }
}

bool
LoRaWanRelay::SendAdrCommandToDevice(uint32_t deviceAddress, Address destinationAddr)
{
    NS_LOG_FUNCTION(this << deviceAddress << destinationAddr);
    
    if (!m_adrManager || !m_adrEnabled)
    {
        NS_LOG_WARN("ADR not enabled on relay");
        return false;
    }
    
    if (!m_downlinkSocket)
    {
        NS_LOG_WARN("Downlink socket not available for sending ADR command");
        return false;
    }
    
    // Generate the ADR command using RelayAdrManager
    std::vector<uint8_t> adrCommand = m_adrManager->GenerateOptimalLinkAdrReq(deviceAddress);
    
    if (adrCommand.empty())
    {
        NS_LOG_WARN("Failed to generate ADR command for device " << deviceAddress);
        return false;
    }
    
    // Create a packet from the ADR command bytes
    Ptr<Packet> adrPacket = Create<Packet>(adrCommand.data(), adrCommand.size());
    
    // Add metadata: ADR command type and device ID for tracking
    uint8_t adrCommandType = 0x03;  // LinkAdrReq
    uint32_t devAddr = deviceAddress;
    
    NS_LOG_INFO("Sending ADR command to device " << deviceAddress 
               << " at address " << destinationAddr 
               << ", packet size=" << adrPacket->GetSize() << " bytes");
    
    // Send the ADR command via downlink socket
    // In production, this would be properly encapsulated in LoRaWAN MAC frames
    try
    {
        m_downlinkSocket->SendTo(adrPacket, 0, destinationAddr);
        
        NS_LOG_INFO("ADR command sent successfully to device " << deviceAddress);
        
        // Log the command details
        uint8_t dataRate = adrCommand.size() > 1 ? (adrCommand[1] >> 4) & 0x0F : 0;
        uint8_t txPower = adrCommand.size() > 1 ? adrCommand[1] & 0x0F : 0;
        uint16_t channelMask = 0;
        if (adrCommand.size() > 3)
        {
            channelMask = adrCommand[2] | (adrCommand[3] << 8);
        }
        
        uint8_t recommendedSF = RelayAdrManager::DataRateToSpreadingFactor(dataRate);
        NS_LOG_INFO("ADR Details - DataRate=" << unsigned(dataRate) 
                   << " (SF" << unsigned(recommendedSF) << "), "
                   << "TxPower=" << unsigned(txPower) 
                   << ", ChannelMask=0x" << std::hex << channelMask << std::dec);
        
        return true;
    }
    catch (const std::exception& e)
    {
        NS_LOG_ERROR("Exception while sending ADR command: " << e.what());
        return false;
    }
}

} // namespace lorawan
} // namespace ns3
