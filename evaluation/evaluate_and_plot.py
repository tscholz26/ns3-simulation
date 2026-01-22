import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import os

iotValues = [2, 4 , 6 , 8, 10]
tcpValues = ["cubic", "bbr"]

pathToCsv = "./../measurements/"
pathForPlots = "./plots/"
pathForResults = "./results/"

#create output dirs
os.makedirs(pathForPlots, exist_ok=True)
os.makedirs(pathForResults, exist_ok=True)

#left side: names of csv headers
#right side: title for the plot
metrics = {
    "Goodput IoT [MB/s]": "Goodput IoT [MB/s]",
    "Queue IoT [frames]": "Füllstand MAC-Queue IoT [Frames]",
    "Anzahl Mpdu pro AMpdu IoT": "Anzahl Aggregierter Frames IoT",
    "Goodput Bulk [MB/s]": "Goodput Bulk [MB/s]",
    "Queue Bulk [frames]": "Füllstand MAC-Queue Bulk [Frames]",
    "Anzahl Mpdu pro AMpdu Bulk": "Anzahl Aggregierter Frames Bulk",
    "FCT IoT [s]": "Flow Completion Time IoT [s]",
    "Jain Fairness Index": "Jain-Fairness-Index"
}

#Calculate mean and confidence intervals for 1 csv
def mean_and_confidence(values):
    n = len(values)
    
    mean = np.mean(values)          #Durchschnitt
    var = np.var(values, ddof=1)    #Varianz, ddof=1 aktiviert Bessel-Korrektur, da bei Stichproben Var. sonst zu klein geschaetzt wird
    std = np.sqrt(var)              #Standardabweichung

    z_value = 1.96                  #Z-Wert für Konfidenzniveau 95%

    #half width = (obergrenze-untergrenze)/2 = Genauigkeitsbereich
    half_width =  z_value * std / np.sqrt(n)
    return mean, half_width

def safeRename(filename):
    safe_name = filename
    for char in " ":
        safe_name = safe_name.replace(char, "_")
    for char in "/:":
        safe_name = safe_name.replace(char, "p")
    return safe_name

#Load results
results = {metric: {tcp: [] for tcp in tcpValues} for metric in metrics}

for n in iotValues:
    for tcp in tcpValues:
        file = f"{pathToCsv}measurements_{n}_iot_tcp_{tcp}.csv"
        df = pd.read_csv(file)
        df.columns = df.columns.str.strip() #remove initial space

        for column in metrics:
            values = df[column]
            if column == "FCT IoT [s]":
                values = values * 1000  # seconds -> ms

            mean, conf = mean_and_confidence(values)
            results[column][tcp].append((mean, conf))


#----------------------------------
#Plot results
x = np.arange(len(iotValues))   #create indexes for x axis: [2,4,6,8,10] -> [0,1,2,3,4]
width = 0.2                    #bar width

for column, yAxisTitle in metrics.items():
    plotTitle = yAxisTitle
    if column == "FCT IoT [s]":
        plotTitle = "Flow Completion Time IoT [ms]"

    fig, ax = plt.subplots(figsize=(8,5))

    cubic_mean = [values[0] for values in results[column]["cubic"]]
    cubic_conf = [values[1] for values in results[column]["cubic"]]

    bbr_mean = [values[0] for values in results[column]["bbr"]]
    bbr_conf = [values[1] for values in results[column]["bbr"]]

    ax.bar(x - width/2, cubic_mean, width, yerr=cubic_conf, capsize=5, label="CUBIC", error_kw={"elinewidth": 1})   #capsize = width of conf interval bars, elinewidth = thickness

    ax.bar(x + width/2, bbr_mean, width, yerr=bbr_conf, capsize=5, label="BBR", error_kw={"elinewidth": 1})         #capsize = width of conf interval bars
    
    ax.set_xlabel("Anzahl IoT-Geräte")
    ax.set_ylabel(plotTitle)
    ax.set_title(plotTitle)
    ax.set_xticks(x)
    ax.set_xticklabels(iotValues)
    ax.grid(axis="y")
    ax.legend(loc="upper right")

    max_value = max(max(cubic_mean[i] + cubic_conf[i] for i in range(len(x))), max(bbr_mean[i] + bbr_conf[i] for i in range(len(x))))
    ax.set_ylim(0, max_value * 1.2) #make extra space for legend -> shrink axes    

    safe_name = safeRename(plotTitle)

    plt.savefig(f"{pathForPlots}{safe_name}.png", dpi=500)
    plt.close()


#----------------------------------
#Save results (mean, conf) to csv file
for column, yAxisTitle in metrics.items():
    rows = []
    for i, n in enumerate(iotValues):
        row = {"Anzahl IoT": n}
        for tcp in tcpValues:
            mean, conf = results[column][tcp][i]
                
            row[f"{tcp}_Durchschnitt"] = mean
            row[f"{tcp}_Genauigkeitsbereich_95"] = conf
        rows.append(row)
        
    exportTitle = yAxisTitle
    if column == "FCT IoT [s]":
        exportTitle = "Flow Completion Time IoT [ms]"

    df_out = pd.DataFrame(rows)
    
    safe_name = safeRename(exportTitle)
    
    df_out.to_csv(f"{pathForResults}{safe_name}.csv", index=False)


print("Stored csv results to " , os.path.abspath(pathForResults))
print("Saved plots to " , os.path.abspath(pathForPlots))
