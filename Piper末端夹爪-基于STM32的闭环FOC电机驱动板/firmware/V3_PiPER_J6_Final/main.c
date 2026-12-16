/* V3 / STM32G431RBT6. Use the standard STM32G431 startup and the reset-default HSI16 clock. */
#include <stdint.h>

#define REG32(address) (*(volatile uint32_t *)(address))

#define RCC_AHB2ENR REG32(0x4002104Cu)
#define RCC_APB1ENR1 REG32(0x40021058u)
#define RCC_CCIPR REG32(0x40021088u)
#define RCC_CSR REG32(0x40021094u)
#define RCC_RESET_FLAGS_CLEAR (1u << 23)
#define RCC_WATCHDOG_RESET (1u << 29)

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
    /* Keep optional J4 RX idle high when the serial adapter is unplugged. */
    REG32(GPIOA_BASE + 0x0Cu) = (REG32(GPIOA_BASE + 0x0Cu) & ~(3u << 6)) | (1u << 6);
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

#define RCC_CR REG32(0x40021000u)
#define GPIO_AFRH(base) REG32((base) + 0x24u)
#define CAN_REG(offset) REG32(0x40006400u + (offset))
#define CAN_CCCR CAN_REG(0x18u)
#define CAN_NBTP CAN_REG(0x1Cu)
#define CAN_ECR CAN_REG(0x40u)
#define CAN_PSR CAN_REG(0x44u)
#define CAN_IR CAN_REG(0x50u)
#define CAN_RXGFC CAN_REG(0x80u)
#define CAN_RXF0S CAN_REG(0x90u)
#define CAN_RXF0A CAN_REG(0x94u)
#define CAN_RXF1S CAN_REG(0x98u)
#define CAN_RXF1A CAN_REG(0x9Cu)
#define CAN_CKDIV REG32(0x40006500u)
#define CAN_INIT (1u << 0)
#define CAN_CCE (1u << 1)
#define CAN_MON (1u << 5)
#define CAN_FIFO_LOST (1u << 2)
#define CAN_STANDARD_FILTER REG32(0x4000A400u)
#define CAN_FIFO0_BASE (0x4000A400u + 0xB0u)
#define CAN_FIFO1_BASE (0x4000A400u + 0x188u)
#define CAN_ELEMENT_BYTES 72u
#define TIM2_REG(offset) REG32(0x40000000u + (offset))
#define TARGET_ID 0x417u
#define CONTROL_ID 0x427u

typedef struct {
    uint32_t id_word, dlc_word, first_data, second_data;
} Frame;

static uint32_t milliseconds(void)
{
    return TIM2_REG(0x24u);
}

static void start_timer(void)
{
    RCC_APB1ENR1 |= 1u;
    (void)RCC_APB1ENR1;
    TIM2_REG(0x28u) = HSI_HZ / 1000u - 1u;
    TIM2_REG(0x2Cu) = UINT32_MAX;
    TIM2_REG(0x14u) = 1u;
    TIM2_REG(0x00u) = 1u;
}

static int can_wait(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    uint32_t start = milliseconds();
    while ((*reg & mask) != value) {
        watchdog_feed();
        if (milliseconds() - start >= 100u) return 0;
    }
    return 1;
}

static const char *start_can(void)
{
    /* Y1 provides the 8 MHz FDCAN clock. CPU and UART stay on HSI16. */
    RCC_CR |= 1u << 16;
    if (!can_wait(&RCC_CR, 1u << 17, 1u << 17)) return "HSE8_TIMEOUT";
    RCC_CCIPR &= ~(3u << 24);
    RCC_APB1ENR1 |= 1u << 25;
    (void)RCC_APB1ENR1;

    /* PA11 AF9 receives U8 RXD. PA12 remains in its reset state. */
    GPIO_AFRH(GPIOA_BASE) = (GPIO_AFRH(GPIOA_BASE) & ~(15u << 12)) | (9u << 12);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(3u << 22)) | (2u << 22);

    CAN_CCCR &= ~(1u << 4); /* Leave clock stop if requested. */
    if (!can_wait(&CAN_CCCR, 1u << 3, 0u)) return "FDCAN_CLOCK_STOP";
    CAN_CCCR |= CAN_INIT;
    if (!can_wait(&CAN_CCCR, CAN_INIT, CAN_INIT)) return "FDCAN_INIT";
    CAN_CCCR = CAN_INIT | CAN_CCE;
    CAN_CCCR = CAN_INIT | CAN_CCE | CAN_MON;
    CAN_CKDIV = 0u;
    /* BRP=1, sync=1 TQ, TSEG1=6 TQ, TSEG2=1 TQ, SJW=1 TQ. */
    CAN_NBTP = 5u << 8;
    /* Keep motion IDs in FIFO0 and route other data frames to a diagnostic FIFO. */
    CAN_STANDARD_FILTER = (1u << 30) | (1u << 27) | (TARGET_ID << 16) | CONTROL_ID;
    CAN_RXGFC = (1u << 16) | (1u << 4) | (1u << 2) | 3u;
    CAN_IR = CAN_FIFO_LOST;
    CAN_CCCR = CAN_MON;
    if (!can_wait(&CAN_CCCR, CAN_INIT | CAN_MON, CAN_MON)) return "FDCAN_MON";

    /* Only leave standby after monitoring mode is confirmed. Keep JP5 open. */
    GPIO_BSRR(GPIOB_BASE) = 1u << (6u + 16u);
    GPIO_MODER(GPIOB_BASE) = (GPIO_MODER(GPIOB_BASE) & ~(3u << 12)) | (1u << 12);
    return 0;
}

static int receive_frame(Frame *frame)
{
    uint32_t status = CAN_RXF0S;
    if (!(status & 15u)) return 0;
    unsigned index = (status >> 8) & 3u;
    volatile uint32_t *element = (volatile uint32_t *)(CAN_FIFO0_BASE + index * CAN_ELEMENT_BYTES);
    frame->id_word = element[0];
    frame->dlc_word = element[1];
    frame->first_data = element[2];
    frame->second_data = element[3];
    CAN_RXF0A = index;
    return 1;
}

enum {
    MIN_TARGET = 0x7FFF, MAX_TARGET = 0x91DF, MIN_CHANGE = 64,
    BASELINE_MS = 250, TARGET_TIMEOUT_MS = 150, PAIR_MS = 1000,
    MOTION_TIMEOUT_MS = 18000, MIN_FRAME_GAP_MS = 3,
    STABLE_FRAMES = 3, JOG_STEPS = 50
};

typedef enum { HALTED, WAITING, MOVING } Mode;

typedef struct {
    Mode mode;
    uint32_t started, last_target, baseline_since, candidate_since, last_candidate, enable_at;
    unsigned baseline, candidate, stable_frames;
    int have_target, baseline_ready, have_enable;
} Gate;

typedef struct {
    unsigned target_frames, control_frames, target, control;
    unsigned other_frames, host159_frames;
    uint32_t other_id;
    int other_extended;
} Traffic;

static void sample_other_traffic(Traffic *traffic)
{
    /* Only called with the bridge off. FIFO1 cannot delay the active jog. */
    for (unsigned n = 0; n < 3u; ++n) {
        uint32_t status = CAN_RXF1S;
        if (!(status & 15u)) return;
        unsigned index = (status >> 8) & 3u;
        uint32_t header = REG32(CAN_FIFO1_BASE + index * CAN_ELEMENT_BYTES);
        CAN_RXF1A = index;
        ++traffic->other_frames;
        traffic->other_extended = (header & (1u << 30)) != 0u;
        traffic->other_id = traffic->other_extended ? header & 0x1FFFFFFFu : (header >> 18) & 0x7FFu;
        if (!traffic->other_extended && traffic->other_id == 0x159u) ++traffic->host159_frames;
    }
}

static void print_hex(uint32_t value, unsigned digits)
{
    static const char hex[] = "0123456789ABCDEF";
    char output[9];
    output[digits] = '\0';
    while (digits) {
        output[--digits] = hex[value & 15u];
        value >>= 4;
    }
    uart_write(output);
}

static int valid_target(unsigned target)
{
    return target >= MIN_TARGET && target <= MAX_TARGET;
}

static const char *handle_frame(Gate *gate, Traffic *traffic, const Frame *frame, uint32_t now)
{
    unsigned dlc = (frame->dlc_word >> 16) & 15u;
    if ((frame->id_word & (3u << 29)) || (frame->dlc_word & (1u << 21))) return 0;
    unsigned id = (frame->id_word >> 18) & 0x7FFu;
    unsigned word = ((frame->first_data & 0xFFu) << 8) | ((frame->first_data >> 8) & 0xFFu);

    if (id == CONTROL_ID) {
        if (dlc != 2u) return gate->mode == HALTED ? 0 : "CONTROL DLC";
        traffic->control = word;
        ++traffic->control_frames;
        if (gate->mode == HALTED || !gate->baseline_ready) return 0;
        if (word != 0x0101u) return "CONTROL STOP";
        gate->enable_at = now;
        gate->have_enable = 1;
        return 0;
    }
    if (id != TARGET_ID) return 0;
    if (dlc != 8u) return gate->mode == HALTED ? 0 : "TARGET DLC";
    traffic->target = word;
    ++traffic->target_frames;
    if (gate->mode == HALTED) return 0;
    if (!valid_target(word)) return gate->have_target ? "TARGET OUTSIDE TEST RANGE" : 0;
    gate->last_target = now;
    if (!gate->baseline_ready) {
        if (!gate->have_target || gate->baseline != word) {
            gate->baseline = word;
            gate->baseline_since = now;
        } else if (now - gate->baseline_since >= BASELINE_MS) {
            gate->baseline_ready = 1;
            watchdog_feed();
            uart_write("J6 BASELINE RAW=");
            print_number(word);
            uart_write("\r\n");
        }
        gate->have_target = 1;
        return 0;
    }
    if (gate->mode == MOVING) return word == gate->candidate ? 0 : "TARGET CHANGED";
    if (distance((int)word, (int)gate->baseline) < MIN_CHANGE) {
        gate->stable_frames = 0;
    } else if (!gate->stable_frames || gate->candidate != word ||
               now - gate->candidate_since >= PAIR_MS) {
        gate->candidate = word;
        gate->candidate_since = gate->last_candidate = now;
        gate->stable_frames = 1;
    } else if (gate->stable_frames < STABLE_FRAMES &&
               now - gate->last_candidate >= MIN_FRAME_GAP_MS) {
        gate->last_candidate = now;
        ++gate->stable_frames;
    }
    return 0;
}

static const char *service_can(Gate *gate, Traffic *traffic)
{
    uint32_t now = milliseconds();
    if (gate->mode != HALTED) {
        if (gate->have_target && now - gate->last_target >= TARGET_TIMEOUT_MS) return "TARGET TIMEOUT";
        /* V21 observed a one-shot enable frame. Once started, supervise the
           live target stream, explicit control withdrawal and total run time. */
        if (gate->mode == MOVING && now - gate->started >= MOTION_TIMEOUT_MS) return "MOTION TIMEOUT";
        if (CAN_PSR & (1u << 7)) return "CAN BUS OFF";
    }
    if (CAN_IR & CAN_FIFO_LOST) {
        CAN_IR = CAN_FIFO_LOST;
        if (gate->mode != HALTED) return "CAN FIFO OVERRUN";
    }
    Frame frame;
    for (unsigned n = 0; n < 3u && receive_frame(&frame); ++n) {
        const char *stop = handle_frame(gate, traffic, &frame, milliseconds());
        if (stop) return stop;
    }
    return 0;
}

static const char *motion_permit(Gate *gate, Traffic *traffic)
{
    if (!protection_clear()) return "OCP";
    if (USART2_ISR & 0x2Fu) return "UART STOP";
    return service_can(gate, traffic);
}

static int pair_ready(const Gate *gate, uint32_t now)
{
    return gate->mode == WAITING && gate->have_enable &&
           gate->stable_frames == STABLE_FRAMES && now - gate->enable_at < PAIR_MS &&
           now - gate->candidate_since < PAIR_MS;
}

static void prepare_next_target(Gate *gate)
{
    /* Keep the last target timestamp so losing the broadcast still disarms. */
    gate->baseline = gate->candidate;
    gate->stable_frames = 0;
    gate->have_enable = 0;
    gate->mode = WAITING;
}

static const char *jog(Gate *gate, Traffic *traffic, unsigned *completed, unsigned *peak)
{
    Preflight reading;
    coast();
    watchdog_feed();
    if (!preflight(&reading)) return "PREFLIGHT FAILED";
    const char *result = motion_permit(gate, traffic);
    if (result) return result;

    GPIO_BSRR(GPIOB_BASE) = ARM_PIN;
    wait_us(10);
    GPIO_BSRR(GPIOB_BASE) = ARM_PIN << 16;
    if (!protection_clear()) return "OCP BEFORE ENABLE";
    GPIO_BSRR(GPIOB_BASE) = ENABLE_PIN;
    for (unsigned ms = 0; ms < 65u; ++ms) {
        result = motion_permit(gate, traffic);
        if (result) goto stop;
        watchdog_feed();
        wait_us(1000);
    }

    static const uint32_t top_pulses[] = {1u << 8, 1u << 10, 1u << 9, 0u};
    int reverse = gate->candidate < gate->baseline;
    for (unsigned step = 0; step <= JOG_STEPS; ++step) {
        unsigned phase = step & 3u;
        if (reverse) phase = (4u - phase) & 3u;
        for (unsigned cycle = 0; cycle < 650u; ++cycle) {
            if (!protection_clear()) {
                result = "OCP";
                goto stop;
            }
            if (USART2_ISR & 0x2Fu) {
                result = "UART STOP";
                goto stop;
            }
            if ((cycle & 7u) == 0u) {
                result = service_can(gate, traffic);
                if (result) goto stop;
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
    }
    result = "DONE";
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

static void report_pair(const char *label, const Gate *gate)
{
    watchdog_feed();
    uart_write(label);
    uart_write(" BASE=");
    print_number(gate->baseline);
    uart_write(" TARGET=");
    print_number(gate->candidate);
    uart_write(gate->candidate < gate->baseline ? " DIR=-\r\n" : " DIR=+\r\n");
}

int main(void)
{
    disable_bridge();
    int watchdog_reset = (RCC_CSR & RCC_WATCHDOG_RESET) != 0u;
    RCC_CSR |= RCC_RESET_FLAGS_CLEAR;
    configure_uart();
    SYST_CSR = 5u;
    start_timer();
    if (!setup_adc() || !start_watchdog()) {
        uart_write("ADC OR WATCHDOG INIT FAILED | bridge off\r\n");
        for (;;) {}
    }
    const char *error = start_can();
    if (error) {
        uart_write(error);
        uart_write(" | bridge off\r\n");
        for (;;) watchdog_feed();
    }
    uart_write("V3 J6 AUTO 90 1M | CHECK STATUS STOP | bridge off\r\n");
    if (watchdog_reset) uart_write("WATCHDOG RESET | motion halted until reset\r\n");

    Gate gate = {.mode = watchdog_reset ? HALTED : WAITING};
    Traffic traffic = {.target_frames = 0};
    char line[12];
    unsigned length = 0;
    int discard = 0;
    for (;;) {
        watchdog_feed();
        const char *stop = service_can(&gate, &traffic);
        if (stop) {
            /* Lose pending commands while idle. A bus-off still needs a manual reset. */
            gate = (Gate){.mode = command_matches(stop, "CAN BUS OFF") ? HALTED : WAITING};
            uart_write(stop);
            uart_write(gate.mode == HALTED ? " | bridge off until reset\r\n" :
                                              " | bridge off, waiting for baseline\r\n");
        }
        if (pair_ready(&gate, milliseconds())) {
            unsigned completed = 0, peak = 0;
            gate.mode = MOVING;
            gate.started = milliseconds();
            const char *result = jog(&gate, &traffic, &completed, &peak);
            discard = (USART2_ISR & (1u << 5)) != 0u;
            length = 0;
            report_pair("J6 MOTION", &gate);
            watchdog_feed();
            uart_write(result);
            uart_write(" | phase steps=");
            print_number(completed);
            uart_write("/");
            print_number(JOG_STEPS);
            uart_write(" | ADC PEAK=");
            print_number(peak);
            uart_write(" | bridge off\r\n");
            if (command_matches(result, "DONE")) {
                prepare_next_target(&gate);
                uart_write("J6 READY FOR NEXT TARGET\r\n");
            } else {
                gate.mode = HALTED;
            }
        }
        sample_other_traffic(&traffic);
        unsigned status = USART2_ISR;
        if (status & 0xFu) {
            USART2_ICR = 0xFu;
            if (status & (1u << 5)) (void)USART2_RDR;
            gate.mode = HALTED;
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
        line[length] = '\0';
        length = 0;
        if (command_matches(line, "CHECK")) {
            report_preflight();
        } else if (command_matches(line, "STATUS")) {
            uart_write("J6 TARGET_FRAMES_MOD100000=");
            print_number(traffic.target_frames % 100000u);
            uart_write(" TARGET_RAW=");
            print_number(traffic.target);
            uart_write(" CONTROL_FRAMES_MOD100000=");
            print_number(traffic.control_frames % 100000u);
            uart_write(" CONTROL_RAW=");
            print_number(traffic.control);
            uart_write("\r\n");
            watchdog_feed();
            uart_write("CAN OTHER_SAMPLES_MOD100000=");
            print_number(traffic.other_frames % 100000u);
            uart_write(" HOST159_MOD100000=");
            print_number(traffic.host159_frames % 100000u);
            if (traffic.other_frames) {
                uart_write(traffic.other_extended ? " LAST_EXT=0x" : " LAST_STD=0x");
                print_hex(traffic.other_id, traffic.other_extended ? 8u : 3u);
            }
            uart_write(" PSR=0x");
            print_hex(CAN_PSR, 8u);
            uart_write(" ECR=0x");
            print_hex(CAN_ECR, 8u);
            uart_write("\r\n");
        } else if (command_matches(line, "STOP")) {
            gate.mode = HALTED;
            coast();
            uart_write("DISARMED | bridge off until reset\r\n");
        }
    }
}
