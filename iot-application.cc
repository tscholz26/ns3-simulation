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
      m_bytesSent(0),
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
    
    m_bytesSent = 0;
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

    //Close remaining sockets
    for (auto &sock : m_openSockets) {
        sock.second->Close();
    }

    //Todo: eventually add bytesSent of transmissions that are under way

    m_openSockets.clear();
    m_packetStartTimes.clear();
}

void
IotApplication::SendPacket()
{
    //NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": Sending packet:"
    //        << " size=" << m_payloadSize << " bytes"
    //        << ", sender: node " << GetNode()->GetId());

    //Create new socket
    Ptr<Socket> socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());
    socket->Connect(m_destination);

    //Create packet
    Ptr<Packet> packet = Create<Packet>(m_payloadSize);
    uint64_t uid = packet->GetUid();

    //Transmission time starts now, therefore record timestamp and map it with packet UID
    Time startTime = Simulator::Now();
    m_packetStartTimes[uid] = startTime;
    m_openSockets[uid] = socket;

    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds() << ": Sent packet:"
            << " size=" << m_payloadSize << " bytes"
            << ", packet UID = " << packet->GetUid()
            << ", sender: node " << GetNode()->GetId());

    socket->Send(packet);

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

void
IotApplication::NotifyPacketReceived(Ptr<const Packet> packet, const Address &from)
{
    uint64_t packetUid = packet->GetUid();
    auto timestamp = m_packetStartTimes.find(packetUid);
    auto senderSocket = m_openSockets.find(packetUid);

    if (timestamp == m_packetStartTimes.end() || senderSocket == m_openSockets.end()) {
        // Corresponding packet/socket could not be found -> error
        NS_LOG_WARN("Couldnt map packet or socket for packet uid " << packetUid);
        return;
    }

    Time startTime = timestamp->second; //accesses the second value of the pair (uid, timestamp)
    Time endTime = Simulator::Now();

    // Store exact active transmission interval
    m_activeIntervals.push_back({startTime, endTime});

    // Update bytes sent
    m_bytesSent += packet->GetSize();

    // Close socket and cleanup maps
    senderSocket->second->Close();
    m_openSockets.erase(senderSocket);
    m_packetStartTimes.erase(timestamp);

    NS_LOG_INFO("IoT: Packet with UID " << packetUid << " reached server, "
                 << " duration: " << (endTime - startTime).GetSeconds());
}


//Calculate the time the Application was busy with a transmission within a specific time interval
double
IotApplication::ActiveTimeWithinInterval(Time intervalStart, Time intervalEnd) const
{
    double activeTime = 0.0;

    //End of the last "transmission interval" that has been iterated
    Time lastTransmissionEnd = intervalStart;

    //Iterate over every "transmission" within "m_activeIntervals" of the application
    for (const auto &transmission : m_activeIntervals)
    {
        //access START and END of the current transmission interval
        //(.first and .second access the 2 elemtents of the vector transmission(start,end))
        Time tStart = transmission.first;
        Time tEnd = transmission.second;

        //Skip transmissions that end before the measurement interval started
        if (tEnd <= intervalStart) {
            continue;
        }

        //Only consider the part of the transmission that lies within the measurement interval
        Time effectiveStart = std::max(tStart, lastTransmissionEnd);    //Avoid double-counting in case transmissions overlap
        Time effectiveEnd = std::min(tEnd, intervalEnd);

        //Add effective duration of the transmission to the total active time
        if (effectiveEnd > effectiveStart) {
            activeTime += (effectiveEnd - effectiveStart).GetSeconds();
        }

        //Recalc lastTransmissionEnd for the next iteration
        lastTransmissionEnd = std::max(lastTransmissionEnd, effectiveEnd);
    }

    return activeTime;
}