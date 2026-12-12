#!/bin/sh

# build if it doesn't exist

if [[ ! -f "power_set_nvml_fixer.c" ]]; then
    echo "power_set_nvml_fixer.c is needed (in this dir!) to run"
    exit 1
fi

# this does not check if the source has changed. For full build + test,

# gcc power_set_nvml_fixer.c -o power_set_nvml_fixer.so -shared -fPIC -ldl -O1 && LD_PRELOAD=$PWD/power_set_nvml_fixer.so $(readlink -f $(which nvidia-smi)) [WHATEVER ARGS HERE]

if [[ ! -f "power_set_nvml_fixer.so" ]]; then # this does not check if the source has changed! delete and rebuild if needed
    gcc power_set_nvml_fixer.c -o power_set_nvml_fixer.so -shared -fPIC -ldl -O1
fi

# pass arguments into nvidia-smi while preloading the nvml fixer into it

LD_PRELOAD=$PWD/power_set_nvml_fixer.so $(readlink -f $(which nvidia-smi)) "$@"
