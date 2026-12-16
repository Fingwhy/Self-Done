/* V3 / STM32G431RBT6. Use the standard STM32G431 startup and the reset-default HSI16 clock. */
#include <stdint.h>

#define REG32(address) (*(volatile uint32_t *)(address))

#define RCC_AHB2ENR REG32(0x4002104Cu)
#define RCC_APB1ENR1 REG32(0x40021058u)
#define RCC_CCIPR REG32(0x40021088u)

#define GPIOA_BASE 0x48000000u
#define GPIOB_BASE 0x48000400u
#define GPIOC_BASE 0x48000800u
#define GPIO_MODER(base) REG32((base) + 0x00u)
#define GPIO_BSRR(base) REG32((base) + 0x18u)
#define GPIO_AFRL(base) REG32((base) + 0x20u)

#define USART2_CR1 REG32(0x40004400u)
#define USART2_BRR REG32(0x4000440Cu)
#define USART2_ISR REG32(0x4000441Cu)
#define USART2_TDR REG32(0x40004428u)

#define SYST_CSR REG32(0xE000E010u)
#define SYST_RVR REG32(0xE000E014u)
#define SYST_CVR REG32(0xE000E018u)

#define HSI_HZ 16000000u
#define UART_BAUD 115200u
#define USART_CR1_M0 (1u << 12)
#define USART_CR1_PCE (1u << 10)
#define USART_CR1_TE (1u << 3)
#define USART_CR1_UE 1u
#define OCP_PIN_NUMBER 12u
#define OCP_PIN (1u << OCP_PIN_NUMBER)

static void disable_bridge(void)
{
    RCC_AHB2ENR |= 0x7u;  /* GPIOA, GPIOB, GPIOC */
    (void)RCC_AHB2ENR;

    /* Set the output latches low before changing the pin modes. */
    GPIO_BSRR(GPIOB_BASE) = ((1u << 4) | (1u << 5)) << 16; /* ARM_CLK, MCU_ENABLE */
    GPIO_BSRR(GPIOA_BASE) = ((1u << 8) | (1u << 9) | (1u << 10)) << 16;
    GPIO_BSRR(GPIOC_BASE) = (1u << 3) << 16;

    /* PB12 is OCP_N. Enable the digital input and keep the external pull-up. */
    REG32(GPIOB_BASE + 0x0Cu) &= ~(3u << (2u * OCP_PIN_NUMBER));
    GPIO_MODER(GPIOB_BASE) =
        (GPIO_MODER(GPIOB_BASE) & ~((0xFu << 8) | (3u << (2u * OCP_PIN_NUMBER)))) | (0x5u << 8);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(0x3Fu << 16)) | (0x15u << 16);
    GPIO_MODER(GPIOC_BASE) = (GPIO_MODER(GPIOC_BASE) & ~(0x3u << 6)) | (1u << 6);
}

static void configure_uart(void)
{
    /* PA2 TX and PA3 RX, AF7. */
    GPIO_AFRL(GPIOA_BASE) = (GPIO_AFRL(GPIOA_BASE) & ~(0xFFu << 8)) | (0x77u << 8);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(15u << 4)) | (0xAu << 4);

    RCC_CCIPR = (RCC_CCIPR & ~(3u << 2)) | (2u << 2); /* USART2 clock: HSI16 */
    RCC_APB1ENR1 |= 1u << 17;
    (void)RCC_APB1ENR1;

    USART2_BRR = (HSI_HZ + UART_BAUD / 2u) / UART_BAUD;
    /* M0 counts parity in the frame: 9 bits = 8 data bits + even parity. */
    USART2_CR1 = USART_CR1_M0 | USART_CR1_PCE | USART_CR1_TE | (1u << 2) | USART_CR1_UE;
}

static void uart_write(const char *message)
{
    while (*message != '\0') {
        while ((USART2_ISR & (1u << 7)) == 0u) {
        }
        USART2_TDR = (uint8_t)*message++;
    }
}

#define ADC1_ISR   REG32(0x50000000u)
#define ADC1_CR    REG32(0x50000008u)
#define ADC1_SMPR1 REG32(0x50000014u)
#define ADC1_SQR1  REG32(0x50000030u)
#define ADC1_DR    REG32(0x50000040u)
#define ADC12_CCR  REG32(0x50000308u)

static void wait_us(unsigned microseconds)
{
    SYST_RVR = microseconds * (HSI_HZ / 1000000u) - 1u;
    SYST_CVR = 0;
    while ((SYST_CSR & (1u << 16)) == 0) {}
}

static int wait_flag(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        if ((*reg & mask) == expected) return 1;
        wait_us(10);
    }
    return 0;
}

static int setup_adc(void)
{
    RCC_AHB2ENR |= 1u << 13;
    (void)RCC_AHB2ENR;
    GPIO_MODER(GPIOA_BASE) |= 0xFu;
    GPIO_MODER(GPIOC_BASE) |= 0x3Fu;
    REG32(GPIOA_BASE + 0x0Cu) &= ~0xFu;
    REG32(GPIOC_BASE + 0x0Cu) &= ~0x3Fu;
    ADC12_CCR = 3u << 16; /* Synchronous HCLK / 4 */
    ADC1_CR &= ~(1u << 29); /* Exit deep power-down */
    ADC1_CR |= 1u << 28; /* Enable regulator */
    wait_us(100);
    ADC1_CR |= 1u << 31; /* Single-ended calibration */
    if (!wait_flag(&ADC1_CR, 1u << 31, 0)) return 0;
    wait_us(10);
    ADC1_SMPR1 = (7u << 3) | (7u << 6) | (7u << 18) | (7u << 21) | (7u << 24);
    ADC1_ISR = 1u; /* Clear ADRDY before enabling */
    ADC1_CR |= 1u;
    return wait_flag(&ADC1_ISR, 1u, 1u);
}

static int sample(unsigned channel)
{
    unsigned sum = 0;
    ADC1_SQR1 = channel << 6;
    for (unsigned sample_index = 0; sample_index <= 8; ++sample_index) {
        ADC1_ISR = (1u << 2) | (1u << 3) | (1u << 4);
        ADC1_CR |= 1u << 2;
        if (!wait_flag(&ADC1_ISR, 1u << 2, 1u << 2)) return -1;
        unsigned value = ADC1_DR & 4095u;
        if (sample_index) sum += value; /* Discard first reading after channel switch */
    }
    return (int)((sum + 4u) / 8u);
}

static void print_number(unsigned value)
{
    char digits[6];
    unsigned index = sizeof digits - 1u;
    digits[index] = 0;
    do {
        digits[--index] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value);
    uart_write(digits + index);
}


#define ENABLE_PIN (1u << 5)
#define ARM_PIN (1u << 4)
#define PHASE_A_MASK (3u << 8)
#define PHASE_B_TOP (1u << 10)
#define PHASE_B_BOTTOM (1u << 3)
#define USART2_ICR REG32(0x40004420u)
#define USART2_RDR REG32(0x40004424u)
#define IWDG_KR REG32(0x40003000u)
#define IWDG_PR REG32(0x40003004u)
#define IWDG_RLR REG32(0x40003008u)
#define IWDG_SR REG32(0x4000300Cu)

static void coast(void)
{
    GPIO_BSRR(GPIOB_BASE) = (ENABLE_PIN | ARM_PIN) << 16;
    GPIO_BSRR(GPIOA_BASE) = (PHASE_A_MASK | PHASE_B_TOP) << 16;
    GPIO_BSRR(GPIOC_BASE) = PHASE_B_BOTTOM << 16;
}

static int protection_clear(void)
{
    return (REG32(GPIOB_BASE + 0x10u) & OCP_PIN) != 0u;
}

static unsigned distance(int a, int b)
{
    return (unsigned)(a > b ? a - b : b - a);
}

typedef struct {
    int ocp_clear, vm, vin, temp, zero_a, zero_b;
} Preflight;

static int preflight(Preflight *reading)
{
    reading->vm = sample(6);
    reading->vin = sample(7);
    reading->temp = sample(8);
    reading->zero_a = sample(1);
    reading->zero_b = sample(2);
    reading->ocp_clear = protection_clear();
    return reading->ocp_clear &&
           reading->vm >= 1550 && reading->vm <= 2050 &&
           reading->vin >= 1550 && reading->vin <= 2050 &&
           distance(reading->vm, reading->vin) <= 120u &&
           reading->temp >= 1450 && reading->temp <= 2650 &&
           distance(reading->zero_a, 2048) <= 70u &&
           distance(reading->zero_b, 2048) <= 70u;
}

static void watchdog_feed(void) { IWDG_KR = 0xAAAAu; }

/* Same open-drain bus as V3_TTL_Encoder. PC8/PC9 use the board's JP2 pull-ups. */
#define ENC_SCL (1u << 8)
#define ENC_SDA (1u << 9)
#define ENC_BUS (ENC_SCL | ENC_SDA)
#define ENC_IDR REG32(GPIOC_BASE + 0x10u)
#define ENC_BUS_ERROR 0xFFu
#define ENC_NOT_SAMPLED 0xFEu
#define ENC_COUNTS 4096
#define TURN_STEPS 50u

typedef struct {
    unsigned status;
    int raw;
} EncoderReading;

typedef struct {
    EncoderReading before, aligned, after;
    uint8_t status[TURN_STEPS + 1u];
    unsigned samples;
    int enabled;
} TurnTrace;

static void setup_encoder(void)
{
    REG32(GPIOC_BASE + 0x04u) |= ENC_BUS;
    REG32(GPIOC_BASE + 0x0Cu) &= ~(15u << 16);
    GPIO_BSRR(GPIOC_BASE) = ENC_BUS;
    GPIO_MODER(GPIOC_BASE) = (GPIO_MODER(GPIOC_BASE) & ~(15u << 16)) | (5u << 16);
}

static void encoder_drive(unsigned value)
{
    GPIO_BSRR(GPIOC_BASE) = value;
    wait_us(6);
}

static int encoder_clock_high(int moving)
{
    encoder_drive(ENC_SCL);
    for (unsigned i = 0; i < 100u; ++i) {
        if (moving && (!protection_clear() || (USART2_ISR & 0x2Fu))) return 0;
        if (ENC_IDR & ENC_SCL) {
            wait_us(6);
            return 1;
        }
        wait_us(10);
    }
    return 0;
}

static int encoder_start(int moving)
{
    encoder_drive(ENC_SDA);
    if (!encoder_clock_high(moving) || !(ENC_IDR & ENC_SDA)) return 0;
    encoder_drive(ENC_SDA << 16);
    encoder_drive(ENC_SCL << 16);
    return 1;
}

static int encoder_bit(unsigned out, int moving)
{
    encoder_drive(out ? ENC_SDA : ENC_SDA << 16);
    if (!encoder_clock_high(moving)) return -1;
    int bit = (ENC_IDR & ENC_SDA) != 0u;
    encoder_drive(ENC_SCL << 16);
    return bit;
}

static int encoder_send(unsigned byte, int moving)
{
    for (unsigned mask = 128u; mask; mask >>= 1) {
        unsigned bit = (byte & mask) != 0u;
        if (encoder_bit(bit, moving) != (int)bit) return 0;
    }
    return encoder_bit(1u, moving) == 0;
}

static int encoder_read(unsigned reg, unsigned count, int moving)
{
    int value = -1;
    if ((ENC_IDR & ENC_BUS) != ENC_BUS) return -1;
    if (!encoder_start(moving) || !encoder_send(0x6Cu, moving) ||
        !encoder_send(reg, moving) || !encoder_start(moving) ||
        !encoder_send(0x6Du, moving)) goto stop;

    unsigned received = 0;
    for (unsigned i = 0; i < count; ++i) {
        for (unsigned j = 0; j < 8u; ++j) {
            int bit = encoder_bit(1u, moving);
            if (bit < 0) goto stop;
            received = (received << 1) | (unsigned)bit;
        }
        if (encoder_bit(i + 1u == count, moving) < 0) goto stop;
    }
    value = (int)received;

stop:
    encoder_drive(ENC_SCL << 16);
    encoder_drive(ENC_SDA << 16);
    if (!encoder_clock_high(moving)) {
        GPIO_BSRR(GPIOC_BASE) = ENC_BUS;
        return -1;
    }
    encoder_drive(ENC_SDA);
    return (ENC_IDR & ENC_BUS) == ENC_BUS ? value : -1;
}

static unsigned encoder_status(int moving)
{
    int status = encoder_read(0x0Bu, 1u, moving);
    return status < 0 ? ENC_BUS_ERROR : (unsigned)status & 0x38u;
}

static EncoderReading encoder_angle(int moving)
{
    EncoderReading reading;
    reading.status = encoder_status(moving);
    reading.raw = reading.status == 0x20u ? encoder_read(0x0Cu, 2u, moving) : -1;
    if (reading.raw >= ENC_COUNTS) reading.raw = -1;
    return reading;
}

static void print_encoder_status(unsigned status)
{
    if (status == ENC_BUS_ERROR) {
        uart_write(" BUS_ERROR");
        return;
    }
    uart_write(" MD=");
    print_number((status >> 5) & 1u);
    uart_write(" ML=");
    print_number((status >> 4) & 1u);
    uart_write(" MH=");
    print_number((status >> 3) & 1u);
}

static void print_degrees(int counts)
{
    if (counts < 0) {
        uart_write("-");
        counts = -counts;
    }
    unsigned hundredths = ((unsigned)counts * 36000u + ENC_COUNTS / 2u) / ENC_COUNTS;
    print_number(hundredths / 100u);
    uart_write(hundredths % 100u < 10u ? ".0" : ".");
    print_number(hundredths % 100u);
}

static void report_encoder(const char *label, EncoderReading reading)
{
    watchdog_feed();
    uart_write(label);
    print_encoder_status(reading.status);
    if (reading.raw < 0) {
        uart_write(reading.status == 0x20u ? " RAW_READ_ERROR" : " ANGLE_INVALID");
    } else {
        uart_write(" RAW=");
        print_number((unsigned)reading.raw);
        uart_write(" DEG=");
        print_degrees(reading.raw);
    }
    uart_write("\r\n");
}

static int wrapped_delta(int start, int end)
{
    int delta = end - start;
    if (delta >= ENC_COUNTS / 2) delta -= ENC_COUNTS;
    if (delta < -ENC_COUNTS / 2) delta += ENC_COUNTS;
    return delta;
}

static void report_turn_trace(const TurnTrace *trace)
{
    report_encoder("ENC BEFORE", trace->before);
    for (unsigned step = 0; step < trace->samples; ++step) {
        watchdog_feed();
        uart_write("ENC PHASE=");
        print_number(step);
        print_encoder_status(trace->status[step]);
        uart_write("\r\n");
    }
    if (!trace->enabled) return;
    if (trace->samples) report_encoder("ENC ALIGNED", trace->aligned);
    report_encoder("ENC AFTER", trace->after);
    if (trace->before.raw >= 0 && trace->after.raw >= 0) {
        uart_write("ENC DELTA_DEG=");
        print_degrees(wrapped_delta(trace->before.raw, trace->after.raw));
        if (trace->samples && trace->aligned.raw >= 0) {
            uart_write(" ALIGNED_TO_AFTER_DEG=");
            print_degrees(wrapped_delta(trace->aligned.raw, trace->after.raw));
        }
        uart_write("\r\n");
    }
}

static void print_reading(const char *label, int value)
{
    uart_write(label);
    if (value < 0) uart_write("TIMEOUT");
    else print_number((unsigned)value);
}

static void report_preflight(void)
{
    Preflight reading;
    int passed = preflight(&reading);
    watchdog_feed();
    print_reading("CHECK RAW OCP_N=", reading.ocp_clear);
    print_reading(" VM=", reading.vm);
    print_reading(" VIN=", reading.vin);
    print_reading(" TEMP=", reading.temp);
    print_reading(" IA=", reading.zero_a);
    print_reading(" IB=", reading.zero_b);
    uart_write("\r\n");
    watchdog_feed();
    uart_write(passed ? "CHECK OK, bridge off\r\n" : "CHECK FAILED, bridge off\r\n");
}

static int start_watchdog(void)
{
    IWDG_KR = 0xCCCCu;
    IWDG_KR = 0x5555u;
    IWDG_PR = 0u; /* LSI / 4 */
    IWDG_RLR = 159u; /* About 20 ms nominal */
    if (!wait_flag(&IWDG_SR, 3u, 0u)) return 0;
    watchdog_feed();
    return 1;
}

static int quick_sample(unsigned channel)
{
    ADC1_SQR1 = channel << 6;
    ADC1_ISR = (1u << 2) | (1u << 3) | (1u << 4);
    ADC1_CR |= 1u << 2;
    if (!wait_flag(&ADC1_ISR, 1u << 2, 1u << 2)) return -1;
    return (int)(ADC1_DR & 4095u);
}

static const char *move_once(int reverse, unsigned steps, unsigned *completed,
                             unsigned *peak, TurnTrace *trace)
{
    Preflight reading;
    coast();
    watchdog_feed();
    if (!preflight(&reading)) return "PREFLIGHT FAILED";
    if (trace) {
        watchdog_feed();
        trace->before = encoder_angle(0);
        if (trace->before.raw < 0) return "ENCODER PREFLIGHT FAILED";
        watchdog_feed();
    }

    GPIO_BSRR(GPIOB_BASE) = ARM_PIN;
    wait_us(10);
    GPIO_BSRR(GPIOB_BASE) = ARM_PIN << 16;
    if (!protection_clear()) return "OCP BEFORE ENABLE";
    GPIO_BSRR(GPIOB_BASE) = ENABLE_PIN;
    if (trace) trace->enabled = 1;

    const char *result = "DONE";
    /* Give ENA/ENB time to rise with both winding commands held at zero. */
    for (unsigned ms = 0; ms < 65; ++ms) {
        if (!protection_clear() || (USART2_ISR & 0x2Fu)) {
            result = "STOP DURING ENABLE";
            goto stop;
        }
        watchdog_feed();
        wait_us(1000);
    }

    static const uint32_t top_pulses[] = {1u << 8, 1u << 10, 1u << 9, 0u};
    /* Phase zero aligns the rotor. Only subsequent phase changes count. */
    for (unsigned step = 0; step <= steps; ++step) {
        unsigned phase = step & 3u;
        if (reverse) phase = (4u - phase) & 3u;
        for (unsigned cycle = 0; cycle < 650; ++cycle) {
            if (!protection_clear()) {
                result = "OCP";
                goto stop;
            }
            if (USART2_ISR & 0x2Fu) {
                result = "UART STOP";
                goto stop;
            }
            watchdog_feed();
            if (phase == 3u) GPIO_BSRR(GPIOC_BASE) = PHASE_B_BOTTOM;
            else GPIO_BSRR(GPIOA_BASE) = top_pulses[phase];
            wait_us(6);
            GPIO_BSRR(GPIOA_BASE) = (PHASE_A_MASK | PHASE_B_TOP) << 16;
            GPIO_BSRR(GPIOC_BASE) = PHASE_B_BOTTOM << 16;

            int ia = quick_sample(1);
            int ib = quick_sample(2);
            if (ia < 0 || ib < 0) {
                result = "ADC TIMEOUT";
                goto stop;
            }
            unsigned da = distance(ia, reading.zero_a);
            unsigned db = distance(ib, reading.zero_b);
            unsigned largest = da > db ? da : db;
            if (largest > *peak) *peak = largest;
            if (largest >= 230u) {
                result = "CURRENT SAMPLE LIMIT";
                goto stop;
            }
            wait_us(45);
        }
        *completed = step;
        if (trace) {
            /* All winding commands are low. Keep checking OCP and UART during I2C. */
            unsigned status;
            if (step == 0u) {
                trace->aligned = encoder_angle(1);
                status = trace->aligned.status;
            } else {
                status = encoder_status(1);
            }
            trace->status[trace->samples++] = (uint8_t)status;
            if (!protection_clear()) {
                result = "OCP";
                goto stop;
            }
            if (USART2_ISR & 0x2Fu) {
                result = "UART STOP";
                goto stop;
            }
            if (status != 0x20u || (step == 0u && trace->aligned.raw < 0)) {
                result = "ENCODER INVALID DURING TURN";
                goto stop;
            }
        }
    }

stop:
    coast();
    return result;
}

static int command_matches(const char *command, const char *expected)
{
    while (*command && *command == *expected) {
        ++command;
        ++expected;
    }
    return *command == *expected;
}

int main(void)
{
    char line[12];
    unsigned length = 0;
    int discard = 0;
    int attempted = 0;
    disable_bridge();
    configure_uart();
    SYST_CSR = 5u;
    if (!setup_adc() || !start_watchdog()) {
        coast();
        for (;;) { uart_write("INIT FAILED\r\n"); wait_us(500000); }
    }
    setup_encoder();
    uart_write("V3 JOG READY 8E1 DIAG 90. CHECK, ENC, JOG+, JOG-, TURN90.\r\n");
    for (;;) {
        watchdog_feed();
        unsigned status = USART2_ISR;
        if (status & 0xFu) {
            USART2_ICR = 0xFu;
            if (status & (1u << 5)) (void)USART2_RDR;
            length = 0;
            discard = 1;
            continue;
        }
        if (!(status & (1u << 5))) continue;
        char c = (char)(uint8_t)USART2_RDR;
        if (c == '\r') continue;
        if (c != '\n') {
            if (length < sizeof line - 1u && !discard && c >= 0x20 && c <= 0x7e) line[length++] = c;
            else discard = 1;
            continue;
        }
        if (discard || !length) {
            discard = 0;
            length = 0;
            continue;
        }
        line[length] = 0;
        length = 0;
        int forward = command_matches(line, "JOG+");
        int reverse = command_matches(line, "JOG-");
        int turn_90 = command_matches(line, "TURN90");
        if (command_matches(line, "CHECK")) {
            report_preflight();
        } else if (command_matches(line, "ENC")) {
            report_encoder("ENC IDLE", encoder_angle(0));
        } else if ((forward || reverse || turn_90) && !attempted) {
            attempted = 1;
            /* The original jog used eight phases, including alignment. */
            unsigned steps = turn_90 ? TURN_STEPS : 7u;
            unsigned completed = 0;
            unsigned peak = 0;
            TurnTrace trace;
            trace.before.status = ENC_NOT_SAMPLED;
            trace.samples = 0;
            trace.enabled = 0;
            const char *result = move_once(reverse, steps, &completed, &peak,
                                           turn_90 ? &trace : 0);
            if (trace.enabled) {
                /* Let the unloaded shaft and sensor settle with the bridge off. */
                for (unsigned i = 0; i < 5u; ++i) {
                    watchdog_feed();
                    wait_us(10000);
                }
                trace.after = encoder_angle(0);
            }
            if (trace.before.status != ENC_NOT_SAMPLED) {
                report_turn_trace(&trace);
            }
            watchdog_feed();
            uart_write(result);
            uart_write(" | phase steps=");
            print_number(completed);
            uart_write("/");
            print_number(steps);
            uart_write(" | peak sampled counts above zero=");
            print_number(peak);
            uart_write(" | bridge off. Reset to repeat.\r\n");
            discard = (USART2_ISR & (1u << 5)) != 0u;
        } else {
            uart_write("Use CHECK or reset before another jog.\r\n");
        }
    }
}
