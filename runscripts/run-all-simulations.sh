#!/bin/bash

LOGFILE="iot_simulation_full.log"
exec &> "$LOGFILE"

NS3ROOT="../../../ns3"
SCRIPT="scratch/ns3-simulation/iot-simulation-main.cc"
IOT_VALUES=(2 4 6 8 10)

START_TIME=$(date +%s)

# Cubic (default, no args needed)
for n in "${IOT_VALUES[@]}"; do
    echo "Running Cubic with nIoT=$n"
    "$NS3ROOT" run "$SCRIPT --nIoT=$n"
done

# BBR
for n in "${IOT_VALUES[@]}"; do
    echo "Running BBR with nIoT=$n"
    "$NS3ROOT" run "$SCRIPT --nIoT=$n --tcpTypeIoT=bbr"
done

# Stop timer
END_TIME=$(date +%s)
ELAPSED=$((END_TIME - START_TIME))

# Format elapsed time
HOURS=$((ELAPSED / 3600))
MINUTES=$(((ELAPSED % 3600) / 60))
SECONDS=$((ELAPSED % 60))

echo "------------------------------------------"
echo " All simulations finished"
echo " Finished at: $(date)"
echo " Elapsed time: ${HOURS}h ${MINUTES}m ${SECONDS}s"
echo "------------------------------------------"
