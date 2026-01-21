#include "iot-application.h"
#include "ns3/applications-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("IotApplication");

//Constructor
IotApplication::IotApplication()
    : m_destination(),
      m_payloadSize(0),
      m_sendInterval(Seconds(1.0)),
      m_bytesSent(0),
      m_running(false)
{
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds()
                << ": IotApplication constructed"
                << ", payloadSize=" << m_payloadSize
                << ", sendInterval=" << m_sendInterval.GetSeconds() << "s");
}

//Destructor
IotApplication::~IotApplication()
{
}

void
IotApplication::Setup(Address destination, uint32_t payloadSize, Time sendInterval) {
    m_destination = destination;
    m_payloadSize = payloadSize;
    m_sendInterval = sendInterval;
}

void IotApplication::StartApplication() {
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds()
                << ": StartApplication on node " << GetNode()->GetId());

    m_running = true;
    SendPacket();
}

void IotApplication::StopApplication() {
    m_running = false;

    if (m_sendEvent.IsPending())
    {
        Simulator::Cancel(m_sendEvent);
    }

    //Close remaining sockets
    for (auto &sock : m_activeTransmissions)
    {
        if (sock.second.socket)
            sock.second.socket->Close();
    }
    m_activeTransmissions.clear();
}

void IotApplication::SendPacket() {
    if (!m_running) return;

    //Create new socket
    Ptr<Socket> socket = Socket::CreateSocket(GetNode(), TcpSocketFactory::GetTypeId());

    //TODO: EVENTUALLY COUNT CONNECTING TIME TOWARDS TRANSMISSION TIME
    //IN THIS CASE: CALCULATE info.startTime BEFORE THIS CONNECTING PROCEDURE
    socket->Connect(m_destination);

    //Create transmission info struct
    TransmissionInfo info;
    info.socket = socket;
    info.startTime = Simulator::Now();
    info.expectedBytes = m_payloadSize;
    m_activeTransmissions[DynamicCast<const TcpSocketBase>(socket)] = info;

    //Create and send packet
    Ptr<Packet> packet = Create<Packet>(m_payloadSize);
    NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds()
                << ": Node " << GetNode()->GetId()
                << " Sent packet of size " << m_payloadSize << " bytes");
    socket->Send(packet);
}


void
IotApplication::ServerRxBytesIot(uint64_t bytes)
{
    //std::cout << "Node " << GetNode()->GetId() << " got ACK for " << bytes << " bytes at time " << Simulator::Now().GetSeconds() << "s" << std::endl;

    //take the first transmission within m_activeTransmissions
    if (m_activeTransmissions.empty()) {
        NS_LOG_ERROR("  --!!ERROR!! couldnt find active transmissions even though more bytes were acked -- ");
        return;
    } else {
        auto transmission = m_activeTransmissions.begin();
        TransmissionInfo &info = transmission->second;

        info.acknowledgedBytes += bytes;

        //check if packet is now fully acked
        if (info.acknowledgedBytes >= info.expectedBytes) {
            Time endTime = Simulator::Now();
            m_activeIntervals.push_back({info.startTime, endTime});
            m_bytesSent += info.expectedBytes;

            NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds()
                        << ": Node " << GetNode()->GetId()
                        << " finished transmission, duration=" << (endTime - info.startTime).GetSeconds());

            // Close socket
            if (info.socket)
                info.socket->Close();

            m_activeTransmissions.erase(transmission);

            //After receiving packet, schedule the next one in 1.5s
            if (m_running)
            {
                NS_LOG_INFO("IoT at t=" << Simulator::Now().GetSeconds()
                            << ": Node " << GetNode()->GetId()
                            << " Scheduling next packet in " << m_sendInterval.GetSeconds() << "s");

                m_sendEvent = Simulator::Schedule(
                    m_sendInterval,
                    &IotApplication::SendPacket,
                    this
                );
            }
        }

    }
}


double IotApplication::ActiveTimeWithinInterval(Time intervalStart, Time intervalEnd) const {
    double activeTime = 0.0;
    Time lastTransmissionEnd = intervalStart;

    /*NS_LOG_INFO("ActiveTimeWithinInterval called: intervalStart=" 
                << intervalStart.GetSeconds() << ", intervalEnd=" 
                << intervalEnd.GetSeconds());*/

    for (const auto &transmission : m_activeIntervals)
    {
        Time tStart = transmission.first;
        Time tEnd = transmission.second;

        //NS_LOG_INFO("found transmission interval: start=" << tStart.GetSeconds() 
        //            << ", end=" << tEnd.GetSeconds());

        if (tEnd <= intervalStart) {
            //NS_LOG_INFO("   skipped: ends too early");
            continue;
        } 
        
        //clip start to make sure time doesnt get counted twice when 2 transmissions overlap due to congestion
        Time effectiveStart = std::max(tStart, lastTransmissionEnd);
        Time effectiveEnd = std::min(tEnd, intervalEnd);

        if (effectiveEnd > effectiveStart) {
            double duration = (effectiveEnd - effectiveStart).GetSeconds();
            activeTime += duration;
            /*NS_LOG_INFO("added transmission interval: start=" << tStart.GetSeconds() 
                    << ", end=" << tEnd.GetSeconds());
            NS_LOG_INFO("   counted duration: " << duration);*/
        } /*else {
            NS_LOG_INFO("   skipped, no overlap with search interval");
        } */   

        lastTransmissionEnd = std::max(lastTransmissionEnd, effectiveEnd);
    }

    NS_LOG_INFO("----total activeTime computed: " << activeTime << "\n") ;
    return activeTime;
}

double IotApplication::FCTWithinInterval(Time intervalStart, Time intervalEnd) const {
    double totalTransmissionTime = 0.0;
    uint32_t totalTransmissionCount = 0;

    /*NS_LOG_INFO("FCTWithinInterval called: intervalStart=" 
                << intervalStart.GetSeconds() << ", intervalEnd=" 
                << intervalEnd.GetSeconds());*/

    for (const auto &transmission : m_activeIntervals)
    {
        Time tStart = transmission.first;
        Time tEnd = transmission.second;

        //IMPORTANT: ONLY CONSIDER FLOWS THAT HAVE BEEN STARTED AND FINISHED WITHIN THE INTERVAL

        //NS_LOG_INFO("found transmission interval: start=" << tStart.GetSeconds() 
        //            << ", end=" << tEnd.GetSeconds());

        if (tStart < intervalStart) {
            //NS_LOG_INFO("   skipped: starts too early");
            continue;
        } 

        if (tEnd > intervalEnd) {
            //NS_LOG_INFO("   skipped: transmission didnt finish within interval");
            continue;
        }
        
        //if this part of the code has been reached, the transmission is "valid"
        double duration = (tEnd - tStart).GetSeconds();
        if (duration > 0.0) {
            totalTransmissionTime += duration;
            totalTransmissionCount++;
            /*NS_LOG_INFO("added transmission interval: start=" << tStart.GetSeconds() 
                    << ", end=" << tEnd.GetSeconds());
            NS_LOG_INFO("   counted duration: " << duration << "s");*/
        }
    }

    //RETURN FINAL RESULT
    if (totalTransmissionTime > 0) {
        double avgFCT = totalTransmissionTime / totalTransmissionCount;

        NS_LOG_INFO("----avg FCT computed: " << avgFCT << "\n");
        return avgFCT;
    } else {
        //If no transmissions were found, return 0
        return 0;
    }
    
}
