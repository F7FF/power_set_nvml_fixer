# power_set_nvml_fixer
A wrapper that wraps nvidia-smi, and fixes the -pl flag on mobile silicon.

-# *why is it that half of my public repos are nvidia fixes now?*

If you try to run `sudo nvidia-smi pl [power limit in watts]` on most Turing-or-later (RTX >1600) Nvidia mobile GPUs, you get:
```
Changing power management limit is not supported for GPU: 00000000:01:00.0.
Treating as warning and moving on.
```
**This is actually a lie!** It IS supported, but NVML for some reason is calling `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` (for desktops) and giving up when it doesn't work... instead of calling `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` or `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT` like it should. This preloader will trap `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` calls and, if they fail, retry with `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` and `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT`.

## Usage:
`./wrap-smi [args]` will automatically compile the wrapper and pass through arguments, and works exactly like normal `nvidia-smi`.
```bash
[f7ff@nixosalien:]$ sudo nvidia-smi -pl 100 # this will fail
[sudo] password for f7ff: 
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

## Credits:
I used some local LLMs to prototype this before writing the final version myself.
Credits to [NVDriver](https://github.com/nvdriver/nvdriver/pull/1137), this PR was the one that figured it out, all I did was slap it on official NVML.
