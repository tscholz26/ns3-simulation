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
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ":"
            << "IotApplication constructed"
            << ", payloadSize=" << m_payloadSize
            << ", sendInterval=" << m_sendInterval.GetSeconds() << "s");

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
    //Log message
    NS_LOG_INFO(this << destination << payloadSize << sendInterval);

    m_destination = destination;
    m_payloadSize = payloadSize;
    m_sendInterval = sendInterval;
}


void
IotApplication::StartApplication()
{
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": StartApplication on node " << GetNode()->GetId());

    m_running = true;
    
    //Create socket
    if (!m_socket) {
        NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": Creating TCP socket on node " << GetNode()->GetId());
        m_socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
        NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": Connecting to destination " << m_destination);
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
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": Sending packet:"
            << " size=" << m_payloadSize << " bytes"
            << ", sender: node " << GetNode()->GetId());

    //Send one packet
    Ptr<Packet> packet = Create<Packet>(m_payloadSize);
    m_socket->Send(packet);


    if (m_running) {
        //Schedule next transmission via ns3 event simulator
        NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ":"
            << " Node " << GetNode()->GetId()
            << " Scheduling next packet in " << m_sendInterval.GetSeconds() << "s");

        m_sendEvent = Simulator::Schedule(
            m_sendInterval,                 //time to wait before function is called
            &IotApplication::SendPacket,    //function to be scheduled
            this                            //Instance if IotApplication object that is calling the function
        );      
    }
    
}