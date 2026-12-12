#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>

/* NVIDIA RM escape ioctl: _IOWR('F', 0x2A, NVOS54_PARAMETERS) */
#define NV_IOCTL_MAGIC          0x46U
#define NV_ESC_RM_CONTROL_NR    0x2AU
#define NV_RM_CONTROL_REQ_LOW16 ((NV_IOCTL_MAGIC << 8) | NV_ESC_RM_CONTROL_NR)

/* R620+ PMGR power policy limit setter and status codes */
#define NV2080_CTRL_CMD_PMGR_SET_PL      0x2080e61eU
#define NV_OK                            0x00000000U

// This is a wrapper that goes around NVML, and if NV2080_CTRL_PERF_POLICY_SW_ID_USER_TGP fails (aka the "normal" way to set TDP/TGP), retries with NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC (for mobile silicon) and NV2080_CTRL_PERF_POLICY_SW_ID_THERM_LIMIT.
// I don't know why NV2080_CTRL_PERF_POLICY_SW_ID_SLI_GPU_BOOST_SYNC has "SLI" in the name but works on laptops

// F7FF, December 2026


// https://www.google.com/search?q=patch+nvml+to+allow+setting+mobile+tdp&oq=patch+nvml+to+allow+setting+mobile+tdp&gs_lcrp=EgZjaHJvbWUyBggAEEUYOTIHCAEQIRigATIHCAIQIRiPAjIHCAMQIRiPAtIBCDUwOTVqMGo3qAIAsAIA&sourceid=chrome&source=chrome.ob&ie=UTF-8&mstk=AUtExfCVcRwbgqZhUEd2NKfwaYdIJMvulXo-9M9lvA_tyPUh9-tEHXEYcdsk6JA_ZAnQd8KEbuWPKf8UcArF-rEzwbHCh29b6Ey8nIHIUyba2uVtLqd9utu0e0AF2w82a7vsysmQNOFqbBs2wmugmsEEMmVVxedfj5ckNDP025i6i9iKbu8T7sQosJvo8urkFruydmO6iCRpizG5i484Gxl4sw8l18_IEd7iE1Ave8_d81CzDEsLT_t_d_Gppbrbl8k8ISRkEK0vQ3b2dmViDOet3x22WGbLXCUoXsDNkIjdg2Db8A_hYvXJkNUzzLnq8ezF727gnp2x_V433ksrLs6stKogmx3Yec47LQ&csuir=1&aioh=3&aep=154&mtid=usoba-b2Befw0PEP7_XlkAI&udm=50#aof=1



typedef struct {
    uint32_t hClient;
    uint32_t hObject;
    uint32_t cmd;
    uint32_t flags;
    void    *params;
    uint32_t paramsSize;
    uint32_t status;
} NVOS54_PARAMETERS;

typedef struct {
    uint32_t policy_and_flags; /* Low byte: policyIdx (e.g., 0x01, 0x03, 0x08) */
    uint32_t limit_mw;         /* Target power limit in milliwatts */
    uint32_t reserved;
} NV2080_PL_SET_PARAMS;

typedef int (*real_ioctl_fn)(int fd, unsigned long req, ...);

/*
 * Check whether an ioctl call is an RM power-limit set request targeting
 * the hardcoded policyIdx 0x01.
 */
static bool is_pl_set_ioctl(unsigned long req, void *arg) {
    if (arg == NULL || (req & 0xFFFFUL) != NV_RM_CONTROL_REQ_LOW16) {
        return false;
    }

    NVOS54_PARAMETERS *rm = (NVOS54_PARAMETERS *)arg;
    if (rm->cmd != NV2080_CTRL_CMD_PMGR_SET_PL ||
        rm->params == NULL ||
        rm->paramsSize != sizeof(NV2080_PL_SET_PARAMS)) {
        return false;
        }

        NV2080_PL_SET_PARAMS *pl = (NV2080_PL_SET_PARAMS *)rm->params;
    return (pl->policy_and_flags & 0xFFU) == 0x01U;
}

/*
 * Attempt to set the power limit using a specific policyIdx byte.
 * Writes the ioctl syscall return value to *out_ret and RM status to *out_status.
 * Returns true if both the ioctl and RM status succeeded (0).
 */
static bool try_set_pl(real_ioctl_fn real_ioctl, int fd, unsigned long req,
                       NVOS54_PARAMETERS *rm, uint32_t orig_word0,
                       uint8_t policy_id, int *out_ret, uint32_t *out_status) {
    NV2080_PL_SET_PARAMS *pl = (NV2080_PL_SET_PARAMS *)rm->params;

    pl->policy_and_flags = (orig_word0 & ~0xFFU) | (uint32_t)policy_id;
    rm->status = 0;

    int ret = real_ioctl(fd, req, rm);
    if (out_ret)    *out_ret    = ret;
    if (out_status) *out_status = rm->status;

    return (ret == 0 && rm->status == NV_OK);
                       }

int ioctl(int fd, unsigned long req, ...) {
    // link the REAL ioctl (once)
    static real_ioctl_fn real_ioctl = NULL;
    if (!real_ioctl) {
        real_ioctl = (real_ioctl_fn)dlsym(RTLD_NEXT, "ioctl");
        if (!real_ioctl) {
            errno = ENOSYS;
            return -1;
        }
    }

    // varadic loading bullshit
    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);

    // if it's not a pl_set, pass through
    if (!is_pl_set_ioctl(req, arg)) {
        return real_ioctl(fd, req, arg);
    }

    // if it IS a pl_set, extract its parameters
    fprintf(stderr, "power_set_nvml_fixer:> 0x2080e61e (NV2080_CTRL_CMD_PERF_POLICIES_SET_STATUS) ioctl detected, parsing and attempting to run with policyIDx 0x01...\n");

    NVOS54_PARAMETERS *rm = (NVOS54_PARAMETERS *)arg;
    NV2080_PL_SET_PARAMS *pl = (NV2080_PL_SET_PARAMS *)rm->params;
    const uint32_t orig_word0 = pl->policy_and_flags;

    int orig_ret = 0;
    uint32_t orig_status = 0;

    // attempt with policyID 0x01 (this is probably already what NVML is trying anyways, but give it a shot in case it works)
    if (try_set_pl(real_ioctl, fd, req, rm, orig_word0, 0x01, &orig_ret, &orig_status)) {
        fprintf(stderr, "power_set_nvml_fixer:> policyIDx 0x01 worked. You probably don't need power_set_nvml_fixer?\n");
        return NV_OK;
    }

    fprintf(stderr, "power_set_nvml_fixer:> policyIDx 0x01 failed. Retrying with index 0x08...\n");
    if (try_set_pl(real_ioctl, fd, req, rm, orig_word0, 0x08, NULL, NULL)) {
        fprintf(stderr, "power_set_nvml_fixer:> policyIDx 0x08 seemed to work. Returning NV_OK and continuing...\n");
        return NV_OK;
    }

    fprintf(stderr, "power_set_nvml_fixer:> policyIDx 0x08 failed. Weird. Retrying with index 0x03...\n");
    if (try_set_pl(real_ioctl, fd, req, rm, orig_word0, 0x03, NULL, NULL)) {
        fprintf(stderr, "power_set_nvml_fixer:> policyIDx 0x08 seemed to work. Returning NV_OK\n");
        return NV_OK;
    }

    // nothing worked, give up and return the response from 0x01 (what WOULD have been returned if we did nothing)
    fprintf(stderr,
            "power_set_nvml_fixer:> Failed to set power limit (%u mW) across policyIdx 0x01, 0x08, and 0x03 "
            "(0x01 ret=%d, rm_status=0x%x)... did you forget sudo?\n",
            pl->limit_mw, orig_ret, orig_status);

    pl->policy_and_flags = orig_word0;
    rm->status = orig_status;
    return orig_ret;
}
