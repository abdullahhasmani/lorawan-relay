/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: [Your Name]
 *
 * This file is part of ns-3's LoRaWAN relay implementation.
 */

#ifndef LORAWAN_RELAY_HELPER_H
#define LORAWAN_RELAY_HELPER_H

#include "ns3/address.h"
#include "ns3/application-container.h"
#include "ns3/attribute.h"
#include "ns3/lorawan-relay.h"
#include "ns3/node-container.h"
#include "ns3/object-factory.h"

#include <stdint.h>
#include <string>

namespace ns3
{
namespace lorawan
{

/**
 * @ingroup lorawan
 *
 * This class is used to install LoRaWAN relay applications on a set of nodes.
 * The relay forwards uplink packets from end-devices to the network server
 * and downlink packets from the network server to end-devices.
 *
 * Example usage:
 * \code
 * LoRaWanRelayHelper relayHelper;
 * relayHelper.SetAttribute("ForwardDelay", TimeValue(MilliSeconds(100)));
 * relayHelper.SetNetworkServerAddress(nsAddress);
 * ApplicationContainer relayApps = relayHelper.Install(relayNode);
 * \endcode
 */
class LoRaWanRelayHelper
{
  public:
    /**
     * Default constructor.
     */
    LoRaWanRelayHelper();

    /**
     * Destructor.
     */
    ~LoRaWanRelayHelper();

    /**
     * Set an attribute of the underlying LoRaWanRelay application.
     *
     * @param name The name of the attribute to set.
     * @param value The value of the attribute to set.
     */
    void SetAttribute(std::string name, const AttributeValue& value);

    /**
     * Set the network server address to which relayed uplink packets will be forwarded.
     *
     * @param address The address of the network server.
     */
    void SetNetworkServerAddress(Address address);

    /**
     * Set the forwarding delay for uplink packets.
     *
     * @param delay The time to delay before forwarding a packet.
     */
    void SetForwardDelay(Time delay);

    /**
     * Set the CAD (Channel Activity Detection) periodicity.
     *
     * @param period The time between consecutive CAD scans.
     */
    void SetCADPeriodicity(Time period);

    /**
     * Set the number of symbols for CAD-to-RX mode switching.
     *
     * @param symbols The number of symbols.
     */
    void SetCadToRx(uint32_t symbols);

    /**
     * Set the time offset from start of scan to end of WOR preamble.
     *
     * @param offset The time offset.
     */
    void SetTOffset(Time offset);

    /**
     * Install a LoRaWanRelay application on each node in the container.
     *
     * @param c NodeContainer of the set of nodes on which a LoRaWanRelay will be installed.
     * @return Container of Ptr to the applications installed.
     */
    ApplicationContainer Install(NodeContainer c) const;

    /**
     * Install a LoRaWanRelay application on a single node.
     *
     * @param node The node on which a LoRaWanRelay will be installed.
     * @return Container of the Ptr to the application installed.
     */
    ApplicationContainer Install(Ptr<Node> node) const;

  private:
    /**
     * Install a LoRaWanRelay application on a single node (private helper).
     *
     * @param node The node on which a LoRaWanRelay will be installed.
     * @return A pointer to the application installed.
     */
    Ptr<Application> InstallPriv(Ptr<Node> node) const;

    ObjectFactory m_factory;     //!< The object factory for creating LoRaWanRelay instances.
    Address m_networkServerAddr; //!< Address of the network server.
};

} // namespace lorawan

} // namespace ns3

#endif /* LORAWAN_RELAY_HELPER_H */
