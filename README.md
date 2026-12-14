# power_set_nvml_fixer
## Problem:
If you try to run `sudo nvidia-smi pl [power limit in watts]` on most Turing-or-later (RTX >1600) Nvidia mobile GPUs, you get:
```
Changing power management limit is not supported for GPU: 00000000:01:00.0.
Treating as warning and moving on.
```
**This is actually a lie!** It IS supported, but NVML for some reason is calling `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` (the desktop power setting) and giving up when it doesn't work... instead of calling `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` or `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT` like it should. I have a feeling this might be because laptop power accounting includes the VRAM in the power calculations, while desktops don't?

This wrapper will look for `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` calls and, if they fail, retry with `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` and `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT`. It seems to work on Turing, Ampere, and Ada, and might work on Blackwell but that hasn't been tested.

## Usage:
`./wrap-smi.sh [args]` will automatically compile the wrapper and pass through arguments, and works exactly like normal `nvidia-smi`.
```
[f7ff@nixosalien:]$ sudo nvidia-smi -pl 100 # this will fail
Changing power management limit is not supported for GPU: 00000000:01:00.0.
Treating as warning and moving on.
All done.

[f7ff@nixosalien:]$ sudo ./wrap-smi.sh -pl 100 # works
power_set_nvml_fixer:> 0x2080e61e (NV2080_CTRL_CMD_PERF_POLICIES_SET_STATUS) ioctl detected, parsing and attempting to run with policyIDx 0x01...
power_set_nvml_fixer:> policyIDx 0x01 failed. Retrying with index 0x08...
power_set_nvml_fixer:> policyIDx 0x08 seemed to work. Returning NV_OK and continuing...
Power limit for GPU 00000000:01:00.0 was set to 100.00 W from 80.00 W.

Warning: persistence mode is disabled on device 00000000:01:00.0. [ ... ]
All done.
```
Afterwards, it's a good idea to verify if it works with a benchmark of some kind, while checking power usage in nvidia-settings (or LACT, nvtop, or whatever). Note that there are MANY internal limits to GPU power (eg. battery limits, thermal throttling, platform current rating) and GPUs will pick the LOWEST one.

I'm not sure if persistence is possible on non-Quadro models, but you can get around it by making a service that applies this at boot.

## Credits:
I used some local LLMs to prototype this before writing the final version myself.

Credits to [NVDriver](https://github.com/nvdriver/nvdriver/pull/1137), this PR was the one that figured it out, all I did was slap it on official NVML.

Why is it that half of my public repos are nvidia fixes now?
