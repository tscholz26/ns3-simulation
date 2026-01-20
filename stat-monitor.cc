#include "stat-monitor.h"
#include "ns3/applications-module.h"
#include <fstream>

//imports for logging individual goodputs
#include <sstream>
#include <iomanip>



namespace ns3 {

NS_LOG_COMPONENT_DEFINE("StatMonitor");

StatMonitor::StatMonitor(ApplicationContainer iotApps, const std::vector<uint64_t*>& bulkCounters, const std::string &filename)
    :m_iotApps(iotApps),
     m_bulkByteCounters(bulkCounters),
     m_csvFile(filename),
     m_intervalCounter(0)
{
    //Resize arrays (reason: length is known at runtime, so its impossible to know sizes beforehand)
    m_prevIotBytes.resize(m_iotApps.GetN(), 0);
    m_prevBulkBytes.resize(m_bulkByteCounters.size(), 0);

    //also resize mac layer vectors
    m_macLayersIot.resize(m_iotApps.GetN());
    m_macLayersBulk.resize(m_bulkByteCounters.size());

    //Add header for csv file
    std::ofstream out(m_csvFile);
    out << "tStart [s], "
        << "Goodput IoT [MB/s], "
        << "Goodput Bulk [MB/s], "
        << "Queue IoT [frames], "
        << "Queue Bulk [frames], "
        << "Anzahl Mpdu pro AMpdu IoT, "
        << "Anzahl Mpdu pro AMpdu Bulk, "
        << "FCT IoT [s], "
        << "Jain Fairness Index\n";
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
        &StatMonitor::InitAfterTransientPhase,
        this);

    for (uint32_t i = 1; i <= nIntervals; ++i) {
        Simulator::Schedule(
            Seconds(start + i*length),
            &StatMonitor::Measure,
            this);
    }
}

void
StatMonitor::InitAfterTransientPhase() {
    //IMPORTANT: IN THE FIRST ITERATION, INITIALIZE prevIotBytes and prevBulkBytes

    //Calculate prevIotBytes
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        Ptr<Application> app = m_iotApps.Get(i);
        Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(app);
        
        m_prevIotBytes[i] = iotApp->GetBytesSent();
    }
            
    //Calculate prevBulkBytes
    for (uint32_t i = 0; i < m_bulkByteCounters.size(); ++i) {
        m_prevBulkBytes[i] = *(m_bulkByteCounters[i]);
    }

    //also empty everything that has been saved to the mac layer statistics so far
    this->ResetMacStats();
}

//Helper function that sets all mac statistics to zero to start with a fresh interval
void
StatMonitor::ResetMacStats()
{
    for (auto& device : m_macLayersIot) {
        device.queueLengthsSum = 0;
        device.nQueueSamples = 0;
        device.mdpuCountsSum = 0;
        device.nMpduSamples = 0;
    }

    for (auto& device : m_macLayersBulk) {
        device.queueLengthsSum = 0;
        device.nQueueSamples = 0;
        device.mdpuCountsSum = 0;
        device.nMpduSamples = 0;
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
    //Task 5: Jain Fairness index: included in CalcGoodput method
    double goodputIot = 0;
    double goodputBulk = 0;
    double jainFairness = 0;
    CalcGoodput(goodputIot, goodputBulk, jainFairness);

    //Task 2: Füllstand der aggregierten Datenframes der Sicherungsschicht
    //Task 3: Anzahl der aggregierten Datenframes der Sicherungsschicht
    double avgQueueIot = 0;
    double avgQueueBulk = 0;
    double avgAmpduSizeIot = 0;
    double avgAmpduSizeBulk = 0;
    CalcMacStats(avgQueueIot, avgQueueBulk, avgAmpduSizeIot, avgAmpduSizeBulk);

    //Task 4: Compute Flow Completion Time of IoT Devices
    double averageFCT = 0;
    CalcFCT(averageFCT);

    //Save computed stats to csv file
    std::ofstream out(m_csvFile, std::ios_base::app);

    out << start                        //Start time of interval
        << ", " << goodputIot           //IoT Goodput
        << ", " << goodputBulk          //Bulk Goodput
        << ", " << avgQueueIot          //Fuellstand IoT
        << ", " << avgQueueBulk         //Fuellstand Bulk
        << ", " << avgAmpduSizeIot      //Anz Agg Frames IoT
        << ", " << avgAmpduSizeBulk     //Anz Agg Frames Bulk
        << ", " << averageFCT           //IoT FCT
        << ", " << jainFairness         //Jain Fairness Index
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
StatMonitor::CalcGoodput(double &goodputIot, double &goodputBulk, double &jainFairness) {

    //Calculate time interval boundaries
    double iStart = m_intervalStart + m_intervalLength * m_intervalCounter;
    double iEnd = iStart + m_intervalLength;

    //Init calculation for Jain Fairness
    uint32_t nDevices = m_iotApps.GetN() + m_bulkByteCounters.size();
    std::vector<double> goodputs(nDevices,0.0);

    //Init Goodput sums
    double iotGoodputSum = 0.0;
    double bulkGoodputSum = 0.0;
    uint32_t goodputIndex = 0;

    //Iterate over IoT devices from IoT ApplicationContainer
    //Get bytes sent and active time by callling THE IOT APPLICATIONS member functions
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        Ptr<Application> app = m_iotApps.Get(i);
        Ptr<IotApplication> iotApp = DynamicCast<IotApplication>(app);

        uint64_t bytesNow = iotApp->GetBytesSent();
        uint64_t bytesPrev = m_prevIotBytes[i];
        uint64_t bytesDiff = bytesNow - bytesPrev;

        //calculate active time of the node within interval for calculating goodput later on
        double iotActiveTime = iotApp->ActiveTimeWithinInterval(Seconds(iStart), Seconds(iEnd));
        
        double goodput = 0.0;
        if (iotActiveTime > 0) {
            goodput = bytesDiff / iotActiveTime / 1024.0 / 1024.0;
        }

        goodputs[goodputIndex] = goodput;   //Store for Jain Fairness
        goodputIndex++;
        iotGoodputSum += goodput;           //Store for total goodput average calculation

        //refresh the prevIotBytes value to make sure calculations work in next stat interval
        m_prevIotBytes[i] = bytesNow;
    }

    //Iterate over socket trace totalBulkBytes
    //Sum up the counted bytes that are already stored in the socket trace
    for (uint32_t i = 0; i < m_bulkByteCounters.size(); ++i) {
        uint64_t bytesNow = *(m_bulkByteCounters[i]);
        uint64_t bytesPrev = m_prevBulkBytes[i];
        uint64_t bytesDiff = bytesNow - bytesPrev;

        double goodput = bytesDiff / m_intervalLength / 1024.0 / 1024.0;

        goodputs[goodputIndex] = goodput;   //Store for Jain Fairness
        goodputIndex++;
        bulkGoodputSum += goodput;          //Store for total goodput average calculation

        //refresh prevBulkBytes
        m_prevBulkBytes[i] = bytesNow;
    }

    //calculate final goodput avg based on individual goodputs
    goodputIot = iotGoodputSum / m_iotApps.GetN();
    goodputBulk = bulkGoodputSum / m_bulkByteCounters.size();

    //CALCULATE JAIN FAIRNESS INDEX
    double sumOfGoodputs = 0.0;
    double sumOfSquares = 0.0;

    for (uint32_t n = 0; n < nDevices; ++n) {
        sumOfGoodputs += goodputs[n];
        sumOfSquares += goodputs[n] * goodputs[n];
    }

    jainFairness = (sumOfGoodputs * sumOfGoodputs) / ( nDevices * sumOfSquares); 

    //LOGGING; PLEASE IGNORE REST OF THE METHOD...
    NS_LOG_INFO("\n--------------------------------------------------------"
                << "\nGoodput calculation finished: "
                << "\n   IoT Goodput Sum  (MB/s): " << iotGoodputSum
                << "\n   Bulk Goodput Sum (MB/s): " << bulkGoodputSum
                << "\n"
                << "\n   Average IoT Goodput  (MB/s): " << goodputIot
                << "\n   Average Bulk Goodput (MB/s): " << goodputBulk
                << "\n");

    std::ostringstream iotStream;
    iotStream << std::fixed << std::setprecision(2);
    iotStream << "   Individual IoT goodputs (MB/s): [";
    for (uint32_t i = 0; i < m_iotApps.GetN(); ++i) {
        iotStream << goodputs[i];
        if (i + 1 < m_iotApps.GetN()) {
            iotStream << ", ";
        }
    }
    iotStream << "]";
    NS_LOG_INFO(iotStream.str());

    std::ostringstream bulkStream;
    bulkStream << std::fixed << std::setprecision(2);
    bulkStream << "   Individual Bulk goodputs (MB/s): [";
    for (uint32_t i = 0; i < m_bulkByteCounters.size(); ++i) {
        bulkStream << goodputs[i + m_iotApps.GetN()];
        if (i + 1 < m_bulkByteCounters.size()) {
            bulkStream << ", ";
        }
    }
    bulkStream << "]";
    NS_LOG_INFO(bulkStream.str());

    NS_LOG_INFO("--------------------------------------------------------\n");

    NS_LOG_INFO("--------------------------------------------------------"
                << "\nCalculated Jain Fairness based on goodputs: "
                << "\n  RESULT: jain = " << jainFairness
                << "\n--------------------------------------------------------\n");

}


void
StatMonitor::CalcMacStats(double &avgQueueIot, double &avgQueueBulk, double &avgAmpduSizeIot, double &avgAmpduSizeBulk) {
    
    //Iot
    double queueAvgSumIot = 0.0;
    double ampduAvgSumIot = 0.0;
    uint32_t nIotDevices = 0;

    for (const auto& device : m_macLayersIot) {

        //calc device-average of queue
        if (device.nQueueSamples > 0) {
            queueAvgSumIot += static_cast<double>(device.queueLengthsSum) / device.nQueueSamples;
        }

        //calc device-average of A-MPDU size
        if (device.nMpduSamples > 0) {
            ampduAvgSumIot += static_cast<double>(device.mdpuCountsSum) / device.nMpduSamples;
        }

        nIotDevices++;
    }

    
    //Bulk
    double queueAvgSumBulk = 0.0;
    double ampduAvgSumBulk = 0.0;
    uint32_t nBulkDevices = 0;

    for (const auto& device : m_macLayersBulk) {

        if (device.nQueueSamples > 0) {
            queueAvgSumBulk += static_cast<double>(device.queueLengthsSum) / device.nQueueSamples;
        }

        if (device.nMpduSamples > 0) {
            ampduAvgSumBulk += static_cast<double>(device.mdpuCountsSum) / device.nMpduSamples;
        }

        nBulkDevices++;
    }

    //Calculate and store final results
    avgQueueIot = queueAvgSumIot / nIotDevices;
    avgAmpduSizeIot = ampduAvgSumIot / nIotDevices;
    avgQueueBulk = queueAvgSumBulk / nBulkDevices;
    avgAmpduSizeBulk = ampduAvgSumBulk / nBulkDevices;

    //IMPORTANT: clear stats to make sure we start fresh in the next interval
    this->ResetMacStats();
    
    NS_LOG_INFO("\n---------------------------------------------"
            << "\nCalculated MAC layer statistics:"
            << "\n"
            << "\n IoT devices:"
            << "\n   Avg queue length: " << avgQueueIot << " frames"
            << "\n   Avg A-MPDU size: " << avgAmpduSizeIot << " MPDUs"
            << "\n"
            << "\n Bulk devices:"
            << "\n   Avg queue length: " << avgQueueBulk << " frames"
            << "\n   Avg A-MPDU size: " << avgAmpduSizeBulk << " MPDUs"
            << "\n---------------------------------------------\n");
}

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
             << "\n   sumFCTs = : " << sumFCTs << "s"
             << "\n   nTotalFlows = " << nTotalFlows
             << "\n->RESULT: averageFCT = " << averageFCT << "s"
             << "\n--------------------------------\n");
}  

}