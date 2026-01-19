#ifndef IOT_APPLICATION_H
#define IOT_APPLICATION_H

#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

namespace ns3 {

//store transmissionInfo for computing transmissions durations and keeping traack of pointers
struct TransmissionInfo {
    Ptr<Socket> socket;          // Socket used for this transmission
    Time startTime;              // When transmission started
    uint32_t expectedBytes;      // Payload size
    uint32_t acknowledgedBytes = 0; // Bytes already
};

class IotApplication : public Application {
public:
    //Methods
    IotApplication();
    virtual ~IotApplication();

    void Setup(Address destination, uint32_t payloadSize, Time sendInterval);

    //Bytes Sent: relevant for tracking goodput
    uint64_t GetBytesSent() const { return m_bytesSent; }

    //Needed for calculating statistics
    double ActiveTimeWithinInterval(Time intervalStart, Time intervalEnd) const;
    double FCTWithinInterval(Time intervalStart, Time intervalEnd) const;    

private:
    //Methods
    virtual void StartApplication() override;
    virtual void StopApplication() override;
    void SendPacket();

    //Trace callback for Tx events
    void TransmissionTxTrace(Ptr<const Packet> packet, const TcpHeader &header, Ptr<const TcpSocketBase> socketBase);

    //Attributes
    Address m_destination;
    uint32_t m_payloadSize;
    Time m_sendInterval;
    uint64_t m_bytesSent; 
    bool m_running;
    EventId m_sendEvent;

    //time intervals in which the iot app was busy transmitting packets
    std::vector<std::pair<Time, Time>> m_activeIntervals;

    //keep track of activeTransmissions and their corresponding sockets
    std::map<Ptr<const TcpSocketBase>, TransmissionInfo> m_activeTransmissions;
};

}

#endif
