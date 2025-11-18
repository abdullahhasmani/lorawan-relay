/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: [Your Name]
 *
 * This file is part of ns-3's LoRaWAN relay implementation.
 */

#include "lorawan-relay-helper.h"

#include "ns3/log.h"
#include "ns3/lorawan-relay.h"
#include "ns3/node.h"

namespace ns3
{
namespace lorawan
{

NS_LOG_COMPONENT_DEFINE("LoRaWanRelayHelper");

LoRaWanRelayHelper::LoRaWanRelayHelper()
{
    NS_LOG_FUNCTION(this);
    m_factory.SetTypeId("ns3::LoRaWanRelay");
}

LoRaWanRelayHelper::~LoRaWanRelayHelper()
{
    NS_LOG_FUNCTION(this);
}

void
LoRaWanRelayHelper::SetAttribute(std::string name, const AttributeValue& value)
{
    NS_LOG_FUNCTION(this << name);
    m_factory.Set(name, value);
}

void
LoRaWanRelayHelper::SetNetworkServerAddress(Address address)
{
    NS_LOG_FUNCTION(this << address);
    m_networkServerAddr = address;
}

void
LoRaWanRelayHelper::SetForwardDelay(Time delay)
{
    NS_LOG_FUNCTION(this << delay);
    m_factory.Set("ForwardDelay", TimeValue(delay));
}

void
LoRaWanRelayHelper::SetCADPeriodicity(Time period)
{
    NS_LOG_FUNCTION(this << period);
    m_factory.Set("CADPeriodicity", TimeValue(period));
}

void
LoRaWanRelayHelper::SetCadToRx(uint32_t symbols)
{
    NS_LOG_FUNCTION(this << symbols);
    m_factory.Set("CadToRx", UintegerValue(symbols));
}

void
LoRaWanRelayHelper::SetTOffset(Time offset)
{
    NS_LOG_FUNCTION(this << offset);
    m_factory.Set("TOffset", TimeValue(offset));
}

ApplicationContainer
LoRaWanRelayHelper::Install(Ptr<Node> node) const
{
    NS_LOG_FUNCTION(this << node);
    return ApplicationContainer(InstallPriv(node));
}

ApplicationContainer
LoRaWanRelayHelper::Install(NodeContainer c) const
{
    NS_LOG_FUNCTION(this << c.GetN());
    ApplicationContainer apps;
    for (auto i = c.Begin(); i != c.End(); ++i)
    {
        apps.Add(InstallPriv(*i));
    }
    return apps;
}

Ptr<Application>
LoRaWanRelayHelper::InstallPriv(Ptr<Node> node) const
{
    NS_LOG_FUNCTION(this << node);

    // Create the relay application
    Ptr<LoRaWanRelay> app = m_factory.Create<LoRaWanRelay>();

    // Set the network server address
    if (m_networkServerAddr != Address())
    {
        app->SetNetworkServerAddress(m_networkServerAddr);
    }

    // Add the application to the node
    node->AddApplication(app);

    NS_LOG_INFO("LoRaWanRelay application installed on node " << node->GetId());

    return app;
}

} // namespace lorawan

} // namespace ns3
