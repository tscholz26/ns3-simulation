#include "stat-monitor.h"
#include "ns3/applications-module.h"
#include <fstream>

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("StatMonitor");

StatMonitor::StatMonitor(ApplicationContainer iotApps, const std::vector<uint64_t*>& bulkCounters, const std::string &filename)
    :m_iotApps(iotApps),
     m_bulkByteCounters(bulkCounters),
     m_csvFile(filename),
     m_prevIotBytes(0),
     m_prevBulkBytes(0),
     m_intervalCounter(0)
{
    //Add header for csv file
    std::ofstream out(m_csvFile);
    out << "tStart, Goodput IoT, Goodput Bulk, Flow Completion Time\n";
    out.close();
}


//Call Schedule function once to schedule all upcoming measurements
void
StatMonitor::ScheduleMeasurements(double start, double length, uint32_t nIntervals) {
    m_intervalStart = start;
    m_intervalLength = length;
    m_totalIntervals = nIntervals;

    //Init prevIotBytes and prevBulkBytes when the first stat interval starts
    Simulator::Schedule(
        Seconds(start),
        &StatMonitor::InitPrevBytes,
        this);

    for (uint32_t i = 1; i <= nIntervals; ++i) {
        Simulator::Schedule(
            Seconds(start + i*length),
            &StatMonitor::Measure,
            this);
    }
}

void
StatMonitor::InitPrevBytes() {
    //IMPORTANT: IN THE FIRST ITERATION, INITIALIZE prevIotBytes and prevBulkBytes

    //Calculate prevIotBytes
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        Ptr<Application> app = m_iotApps.Get(i);
        Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(app);
        m_prevIotBytes += iotApp->GetBytesSent();
    }
            
    //Calculate prevBulkBytes
    for (uint32_t i = 0; i < m_bulkByteCounters.size(); ++i) {
        m_prevBulkBytes += *(m_bulkByteCounters[i]);
    }
}

void
StatMonitor::Measure() {
    double start = m_intervalStart + m_intervalCounter * m_intervalLength;
    double end = start + m_intervalLength;

    NS_LOG_INFO("\n\n---------------------------------------------------------------------------");
    NS_LOG_INFO("----------------Calculating statistics for interval [" << start << "," << end << "]----------------");
    NS_LOG_INFO("---------------------------------------------------------------------------\n");

    //Task 1: Compute Goodput
    double goodputIot = 0;
    double goodputBulk = 0;
    CalcGoodput(goodputIot, goodputBulk);

    //Task 4: Compute Flow Completion Time of IoT Devices
    double averageFCT = 0;
    CalcFCT(averageFCT);

    //Save computed stats to csv file
    std::ofstream out(m_csvFile, std::ios_base::app);

    out << start                    //Start time of interval
        << ", " << goodputIot       //IoT Goodput
        << ", " << goodputBulk      //Bulk Goodput
        << ", " << averageFCT       //IoT FCT
        << "\n";

    out.close();

    m_intervalCounter++;

    NS_LOG_INFO("---------------------------------------------------------------------------");
    NS_LOG_INFO("----------------Finished statistics for interval [" << start << "," << end << "]-------------------");
    NS_LOG_INFO("---------------------------------------------------------------------------\n\n");
}



//-----------------------------------------
//Methods for computing specific statistics
//-----------------------------------------
void
StatMonitor::CalcFCT(double &averageFCT) {
    uint64_t nTotalFlows = 0;
    double sumFCTs = 0.0;

    //Calculate interval boundaries
    double iStart = m_intervalStart + m_intervalLength * m_intervalCounter;
    double iEnd = iStart + m_intervalLength;

    //Iterate over IoT devices from IoT ApplicationContainer
    //Calculate avg FCT per flow from method IotApplication::FCTWithinInterval
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        Ptr<Application> app = m_iotApps.Get(i);
        Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(app);
        
        double iFCT = iotApp->FCTWithinInterval(Seconds(iStart), Seconds(iEnd));

        //add FCT of this device to total sum
        sumFCTs += iFCT;

        //only increase number of devices if iFCT > 0, otherwise averaging wont work
        if (iFCT > 0.0) {
            nTotalFlows++;
        }    
     }

     //Store final result
     averageFCT = sumFCTs / nTotalFlows;

    NS_LOG_INFO("\n--------------------------------"
             << "\nFCT calculation finished: "
             << "\n   sumFCTs = : " << sumFCTs
             << "\n   nTotalFlows = " << nTotalFlows
             << "\n->RESULT: averageFCT = " << averageFCT
             << "\n--------------------------------\n");
}    

void
StatMonitor::CalcGoodput(double &goodputIot, double &goodputBulk) {
    //Aggregate the sum all bytes sent, iterating over all the devices
    uint64_t totalIotBytes = 0;
    uint64_t totalBulkBytes = 0;

    //Calculate IoT active time within interval boundaries
    double iotActiveTime = 0;
    double iStart = m_intervalStart + m_intervalLength * m_intervalCounter;
    double iEnd = iStart + m_intervalLength;

    //Iterate over IoT devices from IoT ApplicationContainer
    //Get bytes sent and active time by callling THE IOT APPLICATIONS member functions
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        Ptr<Application> app = m_iotApps.Get(i);
        Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(app);
        totalIotBytes += iotApp->GetBytesSent();

        //calculate active time
        iotActiveTime += iotApp->ActiveTimeWithinInterval(Seconds(iStart), Seconds(iEnd));
    }

    //Iterate over socket trace totalBulkBytes
    //Sum up the counted bytes that are already stored in the socket trace
    for (uint32_t i = 0; i < m_bulkByteCounters.size(); ++i) {
        totalBulkBytes += *(m_bulkByteCounters[i]);
    }

    //goodput  = (Bytes sent ONLY in the current interval) / Time             Convert to KB/s
    goodputBulk = (totalBulkBytes - m_prevBulkBytes)       / m_intervalLength / 1024.0;

    //IoT goodput: use active time instead of total time; if activeTime = 0 RETURN GOODPUT = 0
    if (iotActiveTime > 0) {
        goodputIot = (totalIotBytes - m_prevIotBytes) / iotActiveTime / 1024.0;
    } else {
        goodputIot = 0;
    }

    NS_LOG_INFO("\n--------------------------------"
                << "\nGoodput calculation finished: "
                << "\n   totalIotBytes = : " << totalIotBytes
                << "\n   m_prevIotBytes = " << m_prevIotBytes
                << "\n   iotActiveTime = " << iotActiveTime
                << "\n->RESULT: GOODPUT = " << goodputIot
                <<"\n--------------------------------\n");

    //Update counters
    m_prevIotBytes = totalIotBytes;
    m_prevBulkBytes = totalBulkBytes;
}

}