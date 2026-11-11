// current.c : motor current from a 1 ohm low-side shunt on ADC1 IN0 (PA0).
// All the motor current returns through the shunt, so V(PA0) = I * 1 ohm.
// 12-bit ADC: 1 count = VDDA / 4096 = 3.3 V / 4096 = 0.81 mV = 0.81 mA through 1 ohm.
// The ADC converts nonstop; DMA fills a 256-sample circular buffer with no CPU work.
// When each half fills, it is averaged while DMA writes the other half.
#include "bench.h"

#define BUF_LEN   256
#define VDDA_MV   3300      // replace with your measured 3V3 (metric 2)
#define SHUNT_MOHM 1000     // replace with your measured shunt resistance, in milliohms

static ADC_HandleTypeDef *adc;
static uint16_t buf[BUF_LEN];
static volatile uint32_t avg_x16;       // latest average * 16 (keeps 4 extra bits)
static int32_t offset_x16;

static void average(const uint16_t *p, uint32_t n)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; i++) sum += p[i];
    avg_x16 = sum * 16 / n;
}

void current_init(ADC_HandleTypeDef *hadc)
{
    adc = hadc;
    HAL_ADC_Start_DMA(adc, (uint32_t *)buf, BUF_LEN);
}

void current_on_dma_half(void) { average(&buf[0], BUF_LEN / 2); }
void current_on_dma_full(void) { average(&buf[BUF_LEN / 2], BUF_LEN / 2); }

void current_zero(void)
{
    offset_x16 = (int32_t)avg_x16;      // run with the motor stopped: this is the 0 mA reading
}

int32_t current_ma_x10(void)
{
    int32_t counts_x16 = (int32_t)avg_x16 - offset_x16;
    // mA = counts * VDDA / 4096 / R.  With x16 and x10 scaling kept in integers:
    return (int32_t)((int64_t)counts_x16 * VDDA_MV * 10 * 1000 / (4096LL * 16 * SHUNT_MOHM));
}

// Before/after metric: spread of 200 raw samples vs 200 averages of 16.
void current_noise_test(void (*print)(const char *fmt, ...))
{
    uint16_t rmin = 0xFFFF, rmax = 0, amin = 0xFFFF, amax = 0;
    for (int i = 0; i < 200; i++) {
        uint16_t raw = buf[(i * 37) % BUF_LEN];   // spread picks across the buffer
        if (raw < rmin) rmin = raw;
        if (raw > rmax) rmax = raw;
        HAL_Delay(1);
    }
    for (int i = 0; i < 200; i++) {
        uint32_t s = 0;
        int start = (i * 16) % BUF_LEN;
        for (int k = 0; k < 16; k++) s += buf[(start + k) % BUF_LEN];
        uint16_t a = (uint16_t)(s / 16);
        if (a < amin) amin = a;
        if (a > amax) amax = a;
        HAL_Delay(1);
    }
    print("noise raw: min %u max %u spread %u counts\r\n", rmin, rmax, rmax - rmin);
    print("noise avg16: min %u max %u spread %u counts\r\n", amin, amax, amax - amin);
}
