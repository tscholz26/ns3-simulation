#ifndef MAC_TRACING_H
#define MAC_TRACING_H

#include "ns3/core-module.h"
#include "ns3/wifi-module.h"
#include "stat-monitor.h"

namespace ns3 {

    void QueueModifiedIot(uint32_t index, StatMonitor* monitor, uint32_t oldValue, uint32_t newValue);
    void QueueModifiedBulk(uint32_t index, StatMonitor* monitor, uint32_t oldValue, uint32_t newValue);

    void AMpduCreatedIot(uint32_t index, StatMonitor* monitor, WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW);
    void AMpduCreatedBulk(uint32_t index, StatMonitor* monitor, WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW);

}

#endif