# power_set_nvml_fixer
A wrapper that wraps nvidia-smi, and fixes the -pl flag on mobile silicon.
-# *why is it that half of my public repos are nvidia fixes now?*

If you try to run `sudo nvidia-smi pl [power limit in watts]` on most Turing-or-later Nvidia mobile GPUs, you get:
```
Changing power management limit is not supported for GPU: 00000000:01:00.0.
Treating as warning and moving on.
```
**This is actually a lie!** It IS supported, but NVML for some reason is calling `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` (for desktops) and giving up when it doesn't work... instead of calling `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` or `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT` like it should. This preloader will trap `NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP` calls and, if they fail, retry with `NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC` and `NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT`.

## Usage:
`./wrap-smi [args]` will automatically compile the wrapper, and works exactly like normal `nvidia-smi`.
