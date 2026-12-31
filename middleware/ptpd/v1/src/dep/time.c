/* sys.c */

#include "../ptpd.h"

/* The PTP engine is reached through the lwIP ENET port adapter of the default
 * netif; the dep layer must not touch the legacy ENET driver anymore. */
static ENET_Type *ptpEnet(void)
{
    return (ENET_Type *)hpm_lwip_enet_get_ptp_base(netif_default);
}

static uint32_t ptpClkHz(void)
{
    return hpm_lwip_enet_get_ptp_clk_freq_hz(netif_default);
}

void displayStats(const PtpClock *ptpClock)
{
}

void getTime(TimeInternal *time)
{
    enet_ll_ptp_time_t timestamp;

    if (enet_ll_ptp_get_systime(ptpEnet(), &timestamp) == status_success) {
        time->seconds = timestamp.sec;
        time->nanoseconds = timestamp.nsec;
    }
}

void setTime(const TimeInternal *time)
{
    enet_ll_ptp_time_t timestamp;

    timestamp.sec = time->seconds;
    timestamp.nsec = time->nanoseconds;

    enet_ll_ptp_set_systime(ptpEnet(), &timestamp);
    DBG("setTime: resetting system clock to %ds %dns\n", time->seconds, time->nanoseconds);
}

void updateTime(const TimeInternal *time)
{
    enet_ll_ptp_time_t offset;
    Boolean subtract;

    DBGV("updateTime: %ds %dns\n", time->seconds, time->nanoseconds);

    /* Coarse phase correction: shift the system time once by -time. The sign is
     * carried by the subtract flag, so the offset is passed as a magnitude. */
    subtract = (time->seconds > 0) || (time->seconds == 0 && time->nanoseconds > 0);

    offset.sec = subtract ? time->seconds : -time->seconds;
    offset.nsec = subtract ? time->nanoseconds : -time->nanoseconds;

    enet_ll_ptp_adjust_systime(ptpEnet(), &offset, subtract);
    DBGV("%s: updated\n", __FUNCTION__);
}

UInteger16 getRand(UInteger32 *seed)
{
    srand(*seed);
    return rand();
}

Boolean adjFreq(Integer32 adj)
{
    DBGV("adjFreq %d\n", adj);

    if (adj > ADJ_FREQ_MAX)
        adj = ADJ_FREQ_MAX;
    else if (adj < -ADJ_FREQ_MAX)
        adj = -ADJ_FREQ_MAX;

    /* Fine update method: the servo output is in parts per billion, which is
     * what the LL helper expects. */
    enet_ll_ptp_adjust_freq(ptpEnet(), ptpClkHz(), adj);
    DBGV("%s: updated\n", __FUNCTION__);
    return TRUE;
}
