#ifndef IOT_APPLICATION_H
#define IOT_APPLICATION_H

#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

namespace ns3 {

class IotApplication: public Application {
    public:
        //Methods
        IotApplication();
        virtual ~IotApplication();

        void Setup(Address destination, uint32_t payloadSize, Time sendInterval);

        //Bytes Sent: relevant for tracking goodput
        uint64_t GetBytesSent() const { return m_bytesSent; }

        //needed for calculating goodput
        double ActiveTimeWithinInterval(Time intervalStart, Time intervalEnd) const;

    private:
        //Methods
        // Override methods of class "Application"
        virtual void StartApplication() override;
        virtual void StopApplication() override;
        void SendPacket();

        //Attributes
        Ptr<Socket> m_socket;
        Address m_destination;
        uint32_t m_payloadSize;
        Time m_sendInterval;
        uint64_t m_bytesSent; 
        bool m_running;
        EventId m_sendEvent;

        //time intervals in which the iot app was transmitting packets (important for goodput)
        std::vector<std::pair<Time, Time>> m_activeIntervals; 
};

}

#endif



