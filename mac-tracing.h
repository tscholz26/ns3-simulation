#ifndef MAC_TRACING_H
#define MAC_TRACING_H

#include "ns3/core-module.h"
#include "ns3/wifi-module.h"
#include "stat-monitor.h"

namespace ns3 {

    void QueueModifiedIot(uint32_t oldValue, uint32_t newValue, uint32_t index, StatMonitor* monitor);
    void QueueModifiedBulk(uint32_t oldValue, uint32_t newValue, uint32_t index, StatMonitor* monitor);

    void AMpduCreatedIot(WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW, uint32_t index, StatMonitor* monitor);
    void AMpduCreatedBulk(WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW, uint32_t index, StatMonitor* monitor);

}

#endif