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

    uint32_t nIoT = 2;
 
    CommandLine cmd(__FILE__);
    cmd.AddValue("nIoT", "Number of IoT devices", nIoT);

    cmd.Parse(argc,argv);

}
