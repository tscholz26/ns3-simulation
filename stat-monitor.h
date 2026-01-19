#ifndef STAT_MONITOR_H
#define STAT_MONITOR_H

#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

#include "iot-application.h"

namespace ns3 {

class StatMonitor: public Object {
    public:
        StatMonitor(ApplicationContainer iotApps, const std::vector<uint64_t*>& bulkCounters, const std::string &filename);
        
        void ScheduleMeasurements(double start, double length, uint32_t nIntervals);
    
    private:
        void InitPrevBytes();
        void Measure();
        void CalcGoodput(double &goodputIot, double &goodputBulk, double &jainFairness);
        void CalcFCT(double &averageFCT);

        ApplicationContainer m_iotApps;

        //Direct access to bulkByteCounters
        std::vector<uint64_t*> m_bulkByteCounters;

        std::string m_csvFile;

        //Store number of Bytes of previous interval to be able to compute the difference later
        //Store them PER_DEVICE to calculate individual goodputs later
        std::vector<uint64_t> m_prevIotBytes;
        std::vector<uint64_t> m_prevBulkBytes;

        uint32_t m_intervalCounter;

        double m_intervalStart;
        double m_intervalLength;
        uint32_t m_totalIntervals;

};

}

#endif