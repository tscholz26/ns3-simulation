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
        bool m_running;
        EventId m_sendEvent;
};

}

#endif



