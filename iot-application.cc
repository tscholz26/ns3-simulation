#include "iot-application.h"
#include "ns3/applications-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("IotApplication");

//Constructor
IotApplication::IotApplication()
    : m_socket(nullptr),
      m_destination(),
      m_payloadSize(0),
      m_sendInterval(Seconds(1.0)),
      m_running(false)
{
}

//Destructor
IotApplication::~IotApplication()
{
    m_socket = nullptr;
}

void
IotApplication::Setup(Address destination,
                      uint32_t payloadSize,
                      Time sendInterval)
{
    m_destination = destination;
    m_payloadSize = payloadSize;
    m_sendInterval = sendInterval;
}


void
IotApplication::StartApplication()
{
    m_running = true;
    
    //Create socket
    if (!m_socket) {
        m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
        m_socket -> Connect(m_destination);       
    }

    SendPacket();
}

void
IotApplication::StopApplication()
{
    m_running = false;

    if (m_sendEvent.IsPending())
    {
        Simulator::Cancel(m_sendEvent);
    }

    if (m_socket)
    {
        m_socket->Close();
    }
}

void
IotApplication::SendPacket()
{
    //Send one packet
    Ptr<Packet> packet = Create<Packet>(m_payloadSize);
    m_socket->Send(packet);


    if (m_running) {
        //Schedule next transmission via ns3 event simulator
        m_sendEvent = Simulator::Schedule(
            m_sendInterval,                 //time to wait before function is called
            &IotApplication::SendPacket,    //function to be scheduled
            this                            //Instance if IotApplication object that is calling the function
        );      
    }
    
}