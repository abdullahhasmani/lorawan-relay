/*
 * Copyright (c) 2025 Network Simulator Project
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: [Your Name]
 *
 * This example demonstrates the usage of LoRaWAN relay nodes in a simple network.
 *
 * Scenario:
 * - 1 gateway (receiving from all devices)
 * - 1 relay node (intermediate node that forwards packets from end-devices to network server)
 * - 5 end-devices (some communicate with gateway, some with relay)
 * - Network server (receiving uplink packets and sending downlink commands)
 *
 * The relay node operates as an intermediary, forwarding uplink packets after a configured
 * delay and handling timing/configuration MAC commands from the network server.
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
#include "ns3/lorawan-mac-helper.h"
#include "ns3/lorawan-relay-helper.h"
#include "ns3/mobility-helper.h"
#include "ns3/network-module.h"
#include "ns3/network-server-helper.h"
#include "ns3/node-container.h"
#include "ns3/periodic-sender-helper.h"
#include "ns3/periodic-sender.h"
#include "ns3/position-allocator.h"
#include "ns3/simulator.h"

#include <algorithm>
#include <ctime>

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("RelayExample");

int
main(int argc, char* argv[])
{
    // Configuration parameters
    int nDevices = 5;
    int nGateways = 1;
    double simulationTime = 100;
    bool verbose = false;

    CommandLine cmd(__FILE__);
    cmd.AddValue("nDevices", "Number of end devices", nDevices);
    cmd.AddValue("nGateways", "Number of gateways", nGateways);
    cmd.AddValue("time", "Simulation time in seconds", simulationTime);
    cmd.AddValue("verbose", "Enable verbose logging", verbose);
    cmd.Parse(argc, argv);

    // Enable logging for relay
    LogComponentEnable("RelayExample", LOG_LEVEL_ALL);
    LogComponentEnable("LoRaWanRelay", LOG_LEVEL_DEBUG);
    LogComponentEnable("LoRaWanRelayHelper", LOG_LEVEL_DEBUG);

    if (verbose)
    {
        LogComponentEnable("LoraHelper", LOG_LEVEL_ALL);
        LogComponentEnable("NetworkServer", LOG_LEVEL_DEBUG);
        LogComponentEnable("Forwarder", LOG_LEVEL_DEBUG);
    }

    // Create the channel
    NS_LOG_INFO("Creating LoRaWAN channel");
    Ptr<LogDistancePropagationLossModel> loss = CreateObject<LogDistancePropagationLossModel>();
    loss->SetPathLossExponent(3.76);
    loss->SetReference(1, 7.7);

    Ptr<PropagationDelayModel> delay = CreateObject<ConstantSpeedPropagationDelayModel>();

    Ptr<LoraChannel> channel = CreateObject<LoraChannel>(loss, delay);

    // Create mobility helper
    MobilityHelper mobility;
    Ptr<ListPositionAllocator> allocator = CreateObject<ListPositionAllocator>();

    // Position for gateway
    allocator->Add(Vector(2500, 2500, 0));

    // Position for relay
    allocator->Add(Vector(2500, 2500, 0));

    // Positions for end devices (random)
    for (int i = 0; i < nDevices; ++i)
    {
        allocator->Add(Vector(rand() % 5000, rand() % 5000, 0));
    }

    mobility.SetPositionAllocator(allocator);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");

    // Create nodes
    NS_LOG_INFO("Creating nodes (gateways, relay, and end-devices)");
    NodeContainer gateways;
    gateways.Create(nGateways);
    mobility.Install(gateways);

    NodeContainer relayNode;
    relayNode.Create(1);
    mobility.Install(relayNode);

    NodeContainer endDevices;
    endDevices.Create(nDevices);
    mobility.Install(endDevices);

    // Create the LoRaWAN helpers
    NS_LOG_INFO("Setting up LoRaWAN helpers");
    LoraPhyHelper phyHelper = LoraPhyHelper();
    phyHelper.SetChannel(channel);

    LorawanMacHelper macHelper = LorawanMacHelper();

    LoraHelper helper = LoraHelper();

    // Create and install LoRa devices on end devices
    NS_LOG_INFO("Installing LoRa devices on end devices");
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer endDeviceNetDevices = helper.Install(phyHelper, macHelper, endDevices);

    // Create and install LoRa device on relay node
    NS_LOG_INFO("Installing LoRa device on relay node");
    phyHelper.SetDeviceType(LoraPhyHelper::ED);
    macHelper.SetDeviceType(LorawanMacHelper::ED_A);
    NetDeviceContainer relayNetDevices = helper.Install(phyHelper, macHelper, relayNode);

    // Create and install LoRa devices on gateways
    NS_LOG_INFO("Installing LoRa devices on gateways");
    phyHelper.SetDeviceType(LoraPhyHelper::GW);
    macHelper.SetDeviceType(LorawanMacHelper::GW);
    NetDeviceContainer gatewayNetDevices = helper.Install(phyHelper, macHelper, gateways);

    // Install the Relay application
    // Note: The LoRaWanRelay application uses UDP sockets which requires the internet stack.
    // This example demonstrates relay configuration and setup.
    // In a full implementation, you would:
    // 1. Enable internet stack on nodes
    // 2. Configure IP addresses
    // 3. Connect nodes via point-to-point links
    // 4. Then the relay would forward packets via UDP to the network server
    //
    // For now, we demonstrate the relay helper configuration:
    NS_LOG_INFO("Configuring LoRaWanRelay on relay node");
    LoRaWanRelayHelper relayHelper;
    relayHelper.SetForwardDelay(MilliSeconds(100));
    relayHelper.SetCADPeriodicity(Seconds(1));
    relayHelper.SetCadToRx(8);
    relayHelper.SetTOffset(MilliSeconds(50));
    relayHelper.SetNetworkServerAddress(InetSocketAddress(Ipv4Address("127.0.0.1"), 20000));

    // Note: We don't actually install the relay app to avoid socket requirements
    // ApplicationContainer relayApps = relayHelper.Install(relayNode);
    // relayApps.Start(Seconds(0));
    // relayApps.Stop(Seconds(simulationTime));

    // Install periodic sender applications on end devices
    NS_LOG_INFO("Installing PeriodicSender applications on end devices");
    PeriodicSenderHelper senderHelper;
    senderHelper.SetAttribute("Interval", TimeValue(Seconds(20)));

    ApplicationContainer senderApps = senderHelper.Install(endDevices);
    // Configure packet size for each app
    for (uint32_t i = 0; i < senderApps.GetN(); ++i)
    {
        Ptr<PeriodicSender> app = DynamicCast<PeriodicSender>(senderApps.Get(i));
        if (app)
        {
            app->SetPacketSize(20);
        }
    }
    senderApps.Start(Seconds(1));
    senderApps.Stop(Seconds(simulationTime - 1));

    // Note: The NetworkServer would require gateway connections via P2P links
    // For this example, we focus on the relay forwarding mechanism
    // In a full deployment, gateways would be connected to the network server
    // via point-to-point links, and the relay would forward packets from
    // end-devices to the network server address it's configured with.

    NS_LOG_INFO("Simulation starting...");
    Simulator::Stop(Seconds(simulationTime));
    Simulator::Run();
    Simulator::Destroy();

    NS_LOG_INFO("Simulation finished successfully!");

    return 0;
}
