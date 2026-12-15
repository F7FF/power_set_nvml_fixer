#!/bin/sh

SCRIPT_DIR="$(dirname "$0")"
SRC_FILE="$SCRIPT_DIR/power_set_nvml_fixer.c"
LIB_FILE="$SCRIPT_DIR/power_set_nvml_fixer.so"
NVML_PATH="$(readlink -f $(which nvidia-smi))"

# this does not check if the source has changed! For full build + test, or to try with other NVML-based programs,
# gcc power_set_nvml_fixer.c -o power_set_nvml_fixer.so -shared -fPIC -ldl -O1 && LD_PRELOAD=$PWD/power_set_nvml_fixer.so $(readlink -f $(which nvidia-smi)) [WHATEVER ARGS HERE]

# build if binary is missing
if [[ ! -f "$LIB_FILE" ]]; then
    if [[ ! -f "$SRC_FILE" ]]; then
        echo "power_set_nvml_fixer.c is needed in: $SRC_FILE"
        exit 1
    fi
    gcc "$SRC_FILE" -o "$LIB_FILE" -shared -fPIC -ldl -O1
fi

# pass arguments into nvidia-smi while preloading the nvml fixer into it
LD_PRELOAD="$LIB_FILE" "$NVML_PATH" "$@"
