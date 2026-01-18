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
    out << "tStart, Goodput IoT, Goodput Bulk\n";
    out.close();
}


//Call Schedule function once to schedule all upcoming measurements
void
StatMonitor::ScheduleMeasurements(double start, double length, uint32_t nIntervals) {
    m_intervalStart = start;
    m_intervalLength = length;
    m_totalIntervals = nIntervals;

    for (uint32_t i = 1; i <= nIntervals; ++i) {
        Simulator::Schedule(
            Seconds(start + i*length),
            &StatMonitor::Measure,
            this);
    }
}

void
StatMonitor::Measure() {
    //Task 1: Compute Goodput
    double goodputIot = 0;
    double goodputBulk = 0;
    CalcGoodput(goodputIot, goodputBulk);

    //Save computed stats to csv file
    std::ofstream out(m_csvFile, std::ios_base::app);

    out << m_intervalStart + m_intervalCounter * m_intervalLength   //Start time of interval
        << ", " << goodputIot                                       //IoT Goodput
        << ", " << goodputBulk                                      //Bulk Goodput
        << "\n";

    out.close();

    m_intervalCounter++;
}



//-----------------------------------------
//Methods for computing specific statistics
//-----------------------------------------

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

    NS_LOG_INFO("Goodput calculation: "
                << " totalIotBytes = : " << totalIotBytes
                << " m_prevIotBytes = " << m_prevIotBytes
                << " iotActiveTime = " << iotActiveTime);

    //Update counters
    m_prevIotBytes = totalIotBytes;
    m_prevBulkBytes = totalBulkBytes;
}

}