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

		struct MacLayerInfo {
			uint32_t queueLengthsSum = 0;   //Sum of the "fuellstande" of the queue at different sampling times
            uint32_t nQueueSamples = 0;
            uint32_t mdpuCountsSum = 0;     //Sum of the amount of mdpus per aggregated-mpdu in different sampled ampdus
            uint32_t nMpduSamples = 0;
		};

        std::vector<MacLayerInfo> m_macLayersIot;
        std::vector<MacLayerInfo> m_macLayersBulk;
  
    private:
        void InitAfterTransientPhase();
        void ResetMacStats();
        void Measure();
        void CalcGoodput(double &goodputIot, double &goodputBulk, double &jainFairness);
        void CalcMacStats(double &avgQueueIot, double &avgQueueBulk, double &avgAmpduSizeIot, double &avgAmpduSizeBulk);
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