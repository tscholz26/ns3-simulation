#include "ns3/core-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/network-module.h"
#include "ns3/applications-module.h"
#include "ns3/wifi-module.h"
#include "ns3/mobility-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-module.h"
#include "ns3/ssid.h"
#include "ns3/yans-wifi-helper.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("IoTSimulation");

int
main(int argc, char* argv[])
{
    //for testing purposes only
    LogComponentEnable("BulkSendApplication", LOG_LEVEL_INFO);
    LogComponentEnable("PacketSink", LOG_LEVEL_INFO);
    LogComponentEnable("IoTSimulation", LOG_LEVEL_INFO);

    uint32_t nIoT = 2;
 
    CommandLine cmd(__FILE__);
    cmd.AddValue("nIoT", "Number of IoT devices", nIoT);
    //Todo: add cmd line arg for cubic/bbr selection

    cmd.Parse(argc,argv);


    //Create router nodes: Index 0=WiFi, 1=ISP
    NodeContainer routers;
    routers.Create(2);

    PointToPointHelper routerHelper;
    routerHelper.SetDeviceAttribute("DataRate", StringValue("10Gbps"));
    routerHelper.SetChannelAttribute("Delay", StringValue("3ms"));

    //Install router devices
    NetDeviceContainer routerDevices;
    routerDevices = routerHelper.Install(routers);


    //Create 2 Bulk and {nIoT} IoT-Devices
    NodeContainer clients;
    clients.Create(nIoT + 2);


    //Create servers accordingly
    NodeContainer servers;
    servers.Create(nIoT + 2);



    //Create WiFi Connection Channel
    YansWifiChannelHelper channel = YansWifiChannelHelper::Default();
    YansWifiPhyHelper phy;
    phy.SetChannel(channel.Create());

    phy.Set("Antennas", UintegerValue(2));
    phy.Set("ChannelSettings", StringValue("{0, 0, BAND_5GHZ, 0}"));


    //Wifi Mac Helper for MAC parameters
    WifiMacHelper mac;
    Ssid ssid = Ssid("ns-3-ssid");


    //Wifi helper
    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211ax);


    //Install WiFi Devices with MAC and PHY layers we just created
    NodeContainer wifiRouterNode = routers.Get(0);
    
    NetDeviceContainer staDevices;
    mac.SetType("ns3::StaWifiMac", "Ssid", SsidValue(ssid), "ActiveProbing", BooleanValue(false));
    staDevices = wifi.Install(phy, mac, clients);

    NetDeviceContainer apDevices;
    mac.SetType("ns3::ApWifiMac", "Ssid", SsidValue(ssid));
    apDevices = wifi.Install(phy, mac, wifiRouterNode);



    //Add ISP router + servers to CSMA Network
    NodeContainer csmaNodes;
    csmaNodes.Add(routers.Get(1));
    csmaNodes.Add(servers);


    //Install CSMA devices on selected nodes
    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("20Gbps"));
    //Todo?: hier noch delay einfuegen, um es realistisch zu machen?

    NetDeviceContainer csmaDevices;
    csmaDevices = csma.Install(csmaNodes);


    //Set (constant) mobility model
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(clients);
    mobility.Install(wifiRouterNode);


    //Install Protocol Stack on all devices
    //Node: WiFi Router = wifiRouterNode, ISP Router is included in csmaNodes
    InternetStackHelper stack;
    stack.Install(clients);
    stack.Install(wifiRouterNode);
    stack.Install(csmaNodes);


    //Configure address space
    //Note: routers have 2 devices each, one for p2p link and one in their corresponding network
    Ipv4AddressHelper address;

    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer routerInterfaces;
    routerInterfaces = address.Assign(routerDevices);

    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer csmaInterfaces;
    csmaInterfaces = address.Assign(csmaDevices);

    address.SetBase("10.1.3.0", "255.255.255.0");
    address.Assign(staDevices);
    address.Assign(apDevices);


    //Enable internetwork routing by configuring routing tables
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();


    //Install TCP Sink Application on all servers
    uint16_t basePort = 9000;
    ApplicationContainer serverApps;

    for (uint32_t i = 0; i < (nIoT + 2); ++i) {
        //Note: csmaInterfaces[0] = ISP Router
        Address sinkAddress(InetSocketAddress(csmaInterfaces.GetAddress(i+1), basePort + i));

        PacketSinkHelper sinkHelper("ns3::TcpSocketFactory", sinkAddress);

        ApplicationContainer app = sinkHelper.Install(servers.Get(i));
        app.Start(Seconds(0.0));
        app.Stop(Seconds(110.0));

        serverApps.Add(app);
    }


    //Install Bulk Application on nBulk nodes (default: 2)
    uint32_t nBulk = 2;
    ApplicationContainer bulkApps;
    //ToDo: bulk apps nutzen IMMER cubic

    for (uint32_t i = 0; i < nBulk; ++i) {
        Address serverAddress(InetSocketAddress(csmaInterfaces.GetAddress(i + 1), basePort + i));

        BulkSendHelper bulkHelper("ns3::TcpSocketFactory", serverAddress);
        bulkHelper.SetAttribute("MaxBytes", UintegerValue(0));  //0 = unlimited

        ApplicationContainer app = bulkHelper.Install(clients.Get(i)); //Bulk nodes = clients[0..nBulk-1]
        app.Start(Seconds(0.0));
        app.Stop(Seconds(110.0));

        bulkApps.Add(app);
    }    




    std::cout << "\n\n----------Successfully compiled iot-simulation-main.cc!----------\n";

    Simulator::Stop(Seconds(110));
    Simulator::Run();
    Simulator::Destroy();

    std::cout << "\n\n----------Finished simulating iot-simulation-main.cc!----------\n";

    return 0;
}
