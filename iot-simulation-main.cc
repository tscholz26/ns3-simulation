/*Copy paste start command for quick access
  ./ns3 run "scratch/ns3-simulation/iot-simulation-main.cc --nIoT=6 --tcpTypeIoT=bbr"
*/

#include "iot-application.h"
#include "stat-monitor.h"
#include "mac-tracing.h"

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


//-----------------------------
// Helper Functions for Tracing
//-----------------------------

void PacketRxBulk(uint64_t* counter, Ptr<const Packet> packet, const Address&) {
    uint64_t packetSize = packet->GetSize();
    *counter += packetSize;
}

void PacketRxIot(Ptr<IotApplication> iotApp, Ptr<const Packet> packet, const Address& address) {
    uint64_t packetSize = packet->GetSize();
    iotApp->ServerRxBytesIot(packetSize);
}


int
main(int argc, char* argv[])
{
    std::cout << "\n\n----------Building topology of iot-simulation-main.cc...----------\n";

    //for testing purposes only
    //LogComponentEnable("BulkSendApplication", LOG_LEVEL_INFO);
    //LogComponentEnable("PacketSink", LOG_LEVEL_INFO);
    //LogComponentEnable("TcpSocketBase", LOG_LEVEL_INFO);
    //LogComponentEnable("TcpCubic", LOG_LEVEL_INFO);
    //LogComponentEnable("TcpBbr", LOG_LEVEL_INFO);
    LogComponentEnable("IoTSimulation", LOG_LEVEL_INFO);
    LogComponentEnable("IotApplication", LOG_LEVEL_INFO);
    LogComponentEnable("StatMonitor", LOG_LEVEL_INFO);

    uint32_t nIoT = 4;
    uint32_t nBulk = 2;
    std::string tcpTypeIoT = "cubic";

    double simulationDuration = 110.0;

    CommandLine cmd(__FILE__);
    cmd.AddValue("nIoT", "Number of IoT devices", nIoT);
    cmd.AddValue("tcpTypeIoT", "cubic or bbr", tcpTypeIoT);  //if this matches "bbr" we use bbr, otherwise we use cubic
    cmd.Parse(argc,argv);

    RngSeedManager::SetSeed(260);
    RngSeedManager::SetRun(504);

    //for testing use 100 * 1024 instead of 100 * 1024 * 1024 because simulation will be faster
    Config::SetDefault("ns3::TcpSocket::SndBufSize", UintegerValue(100 * 1024 * 1024));

    //Create router nodes: Index 0=WiFi, 1=ISP
    NodeContainer routers;
    routers.Create(2);

    PointToPointHelper routerHelper;
    //for testing use 10Mbps instead of 10Gbps, because simulation will be faster
    routerHelper.SetDeviceAttribute("DataRate", StringValue("10Gbps"));
    routerHelper.SetChannelAttribute("Delay", StringValue("3ms"));

    //Install router devices
    NetDeviceContainer routerDevices;
    routerDevices = routerHelper.Install(routers);


    //Create {nBulk} Bulk and {nIoT} IoT-Devices
    NodeContainer clients;
    clients.Create(nIoT + nBulk);


    //Create servers accordingly
    NodeContainer servers;
    servers.Create(nIoT + nBulk);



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
    uint32_t basePort = 9000;
    ApplicationContainer serverApps;

    for (uint32_t i = 0; i < (nIoT + nBulk); ++i) {
        //Note: csmaInterfaces[0] = ISP Router
        Address sinkAddress(InetSocketAddress(csmaInterfaces.GetAddress(i+1), basePort + i));

        PacketSinkHelper sinkHelper("ns3::TcpSocketFactory", sinkAddress);

        ApplicationContainer app = sinkHelper.Install(servers.Get(i));
        app.Start(Seconds(0.0));
        app.Stop(Seconds(simulationDuration));

        serverApps.Add(app);
    }


    //Use CUBIC for the bulk sockets
    Config::SetDefault("ns3::TcpL4Protocol::SocketType", StringValue("ns3::TcpCubic"));

    //Install Bulk Application on nBulk nodes (default: 2)
    ApplicationContainer bulkApps;
    

    for (uint32_t i = 0; i < nBulk; ++i) {
        Address serverAddress(InetSocketAddress(csmaInterfaces.GetAddress(i + 1), basePort + i)); //i+1 because Router has index 0

        //Install Applications
        BulkSendHelper bulkHelper("ns3::TcpSocketFactory", serverAddress);
        bulkHelper.SetAttribute("MaxBytes", UintegerValue(0));  //0 = unlimited

        ApplicationContainer app = bulkHelper.Install(clients.Get(i)); //Bulk nodes = clients[0..nBulk-1]
        app.Start(Seconds(0.0));
        app.Stop(Seconds(simulationDuration));

        bulkApps.Add(app);
    }


    //Create Random Variable for IoT Applications Start time
    Ptr<UniformRandomVariable> startTimeRNG = CreateObject<UniformRandomVariable>();
    startTimeRNG->SetAttribute("Min", DoubleValue(0.0));
    startTimeRNG->SetAttribute("Max", DoubleValue(10.0));

    //Install Applications on IoT Clients
    ApplicationContainer iotApps;

    for (uint32_t i = nBulk ; i < nIoT + nBulk; ++i) {
        Address destAddress(InetSocketAddress(csmaInterfaces.GetAddress(i + 1), basePort + i)); //i+1 because ISP router has index 0

        //Create new app
        Ptr<IotApplication> app = CreateObject<IotApplication>();
        app->Setup(destAddress, 65*1024, Seconds(1.5));

        //Associate IoT node with it
        clients.Get(i)->AddApplication(app);

        //Get Start time from random variable
        double startTime = startTimeRNG->GetValue();

        //Logging start time
        NS_LOG_INFO("IoT: Device " << (i - nBulk + 1)
                << " @Node " << clients.Get(i)->GetId()
                << " Start time set to t=" << startTime << "s");

        //Set Start and Stop time
        app->SetStartTime(Seconds(startTime));
        app->SetStopTime(Seconds(110.0));

        iotApps.Add(app);
    }

    //Configure Protocol for IoT Nodes
    //Important: we need to explicitly change the nodes SocketType
    for (uint32_t i = nBulk; i < nBulk + nIoT; ++i) {
        std::ostringstream path;
        path << "/NodeList/" << clients.Get(i)->GetId()
            << "/$ns3::TcpL4Protocol/SocketType";

        if (tcpTypeIoT == "bbr") {
            Config::Set(path.str(), TypeIdValue(TcpBbr::GetTypeId()));
            Config::SetDefault("ns3::TcpBbr::RttWindowLength",TimeValue(Seconds(2)));
            Config::SetDefault("ns3::TcpBbr::BwWindowLength",UintegerValue(60));
        } else {
            Config::Set(path.str(), TypeIdValue(TcpCubic::GetTypeId()));
        }
    }

    
    //--------------------------------------------
    // Create and Connect Rx Traces on all servers
    //--------------------------------------------

    //init bulk byte counters
    std::vector<uint64_t*> bulkCounters;

    for (uint32_t i = 0; i < (nIoT + nBulk); ++i) {
        //extract packet sink
        Ptr<Application> serverApp = serverApps.Get(i);
        Ptr<PacketSink> sink = DynamicCast<PacketSink>(serverApp);
        
        if (i < nBulk) {
            //BULK DEVICE SERVERS:
            uint64_t* bulkCounter = new uint64_t(0);    //Create counter for this bulk sink and add it to the array of counters
            bulkCounters.push_back(bulkCounter);

            sink->TraceConnectWithoutContext(
                "Rx",
                MakeBoundCallback(&PacketRxBulk, bulkCounter)
            );
        } else {
            //IOT APP SERVERS:
            Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(iotApps.Get(i - nBulk));

            sink->TraceConnectWithoutContext(
                "Rx",
                MakeBoundCallback(&PacketRxIot, iotApp)
            );
            
        }
    }



    //-----------------------------
    // Create and Start StatMonitor
    //-----------------------------

    //Filename: measurements_{nIoT}_iot_tcp_{bbr|cubic}
    std::string filename = "measurements_" + std::to_string(nIoT) + "_iot_tcp_" + tcpTypeIoT + ".csv";

    //Instantiate StatMonitor
    StatMonitor monitor(iotApps, bulkCounters, filename);

    //----------------------------------
    // Connect MAC traces to StatMonitor
    //----------------------------------

    for (uint32_t i = 0; i < staDevices.GetN(); ++i) {
        Ptr<WifiNetDevice> device = DynamicCast<WifiNetDevice>(staDevices.Get(i));
        Ptr<WifiPhy> physicalLayer = device->GetPhy();
        Ptr<WifiMac> macLayer = device->GetMac();
        PointerValue ptr;
        macLayer->GetAttribute("BE_Txop", ptr);                             //= the object that manages best effort transmissions
        Ptr<QosTxop> transmissionController = ptr.Get<QosTxop>();            //accesses the queue and logic of the BE_Txop event
        Ptr<WifiMacQueue> queue = transmissionController->GetWifiMacQueue(); //this finally accesses the queue of the devices mac layer

        if (i < nBulk) {
            queue->TraceConnectWithoutContext(
                "PacketsInQueue",
                MakeBoundCallback(&QueueModifiedBulk, i, &monitor)
            );

            physicalLayer->TraceConnectWithoutContext(
                "PhyTxPsduBegin",
                MakeBoundCallback(&AMpduCreatedBulk, i, &monitor)
            );
        } else {
            queue->TraceConnectWithoutContext(
                "PacketsInQueue",
                MakeBoundCallback(&QueueModifiedIot, i-nBulk, &monitor)
            );

            physicalLayer->TraceConnectWithoutContext(
                "PhyTxPsduBegin",
                MakeBoundCallback(&AMpduCreatedIot, i-nBulk, &monitor)
            );
        }

    }



    //!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    //Schedule StatMonitor measurements AFTER traces are being connected

    //1st arg: duration of transient phase [s] (default: 10.0)
    //2nd arg: interval length [s] (default: 10.0)
    //3rd arg: number of relevant intervals: (default: 10)
    monitor.ScheduleMeasurements(10.0, 10.0, 10);

    //------------------------------
    // Finally Start the Simulation
    //------------------------------

    std::cout << "\n\n----------Successfully created topology, starting simulation----------\n";

    Simulator::Stop(Seconds(simulationDuration));
    Simulator::Run();
    Simulator::Destroy();

    std::cout << "\n\n----------Finished simulating iot-simulation-main.cc!----------\n";

    return 0;
}
