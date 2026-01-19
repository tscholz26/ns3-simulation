#include "mac-tracing.h"

namespace ns3 {
    //----------------------------------
    //Callback functions for mac tracing
    //----------------------------------

    //This method is called, when the "Fuellstand" of the mac layer queue changes
    //length before change = oldValue, length after change = newValue
    //all "new Values" are being summed up and divided by the count of samples later to get the average "Fuellstand"
    void
    QueueModifiedIot(uint32_t oldValue, uint32_t newValue, uint32_t index, StatMonitor* monitor) {
        StatMonitor::MacLayerInfo& stats = monitor->m_macLayersIot[index];     //Get address of the struct within the stat monitor
        stats.queueLengthsSum += newValue;
        stats.nQueueSamples++;
    }

    //just like above, but for bulk
    void
    QueueModifiedBulk(uint32_t oldValue, uint32_t newValue, uint32_t index, StatMonitor* monitor) {
        StatMonitor::MacLayerInfo& stats = monitor->m_macLayersBulk[index];     //Get address of the struct within the stat monitor
        stats.queueLengthsSum += newValue;
        stats.nQueueSamples++;
    }




    //This method is called, when a aggregated PSDU is "finished"
    //the amount of mpdus in the aggregated psdu = nMpdus
    //all the samples of aggregated PSDUs are being counted and nMpdus are being added up to calculate average later on
    //PSDU = physical layer service data unit = unit the physical layer gets
    //the content of the PSDU is the aggregated MPDUs, which is called A-MPDU
    void
    AMpduCreatedIot(WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW, uint32_t index, StatMonitor* monitor) {
        //Iterate over psduMap to count nMpdus
        for (const auto& [staId, psdu] : psduMap) {
            uint32_t nMpdus = psdu->GetNMpdus();

            StatMonitor::MacLayerInfo& stats = monitor->m_macLayersIot[index];
            stats.mdpuCountsSum += nMpdus;
            stats.nMpduSamples++;
        }
    }

    //just like above, but for bulk
    void
    AMpduCreatedBulk(WifiConstPsduMap psduMap, const WifiTxVector &txVector, double txPowerW, uint32_t index, StatMonitor* monitor) {
        //Iterate over psduMap to count nMpdus
        for (const auto& [staId, psdu] : psduMap) {
            uint32_t nMpdus = psdu->GetNMpdus();

            StatMonitor::MacLayerInfo& stats = monitor->m_macLayersBulk[index];
            stats.mdpuCountsSum += nMpdus;
            stats.nMpduSamples++;
        }
    }
}