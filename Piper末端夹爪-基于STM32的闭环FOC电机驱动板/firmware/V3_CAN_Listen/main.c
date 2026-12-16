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

static void disable_bridge(void)
{
    RCC_AHB2ENR |= 0x7u;  /* GPIOA, GPIOB, GPIOC */
    (void)RCC_AHB2ENR;

    /* Set the output latches low before changing the pin modes. */
    GPIO_BSRR(GPIOB_BASE) = ((1u << 4) | (1u << 5)) << 16; /* ARM_CLK, MCU_ENABLE */
    GPIO_BSRR(GPIOA_BASE) = ((1u << 8) | (1u << 9) | (1u << 10)) << 16;
    GPIO_BSRR(GPIOC_BASE) = (1u << 3) << 16;

    GPIO_MODER(GPIOB_BASE) = (GPIO_MODER(GPIOB_BASE) & ~(0xFu << 8)) | (0x5u << 8);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(0x3Fu << 16)) | (0x15u << 16);
    GPIO_MODER(GPIOC_BASE) = (GPIO_MODER(GPIOC_BASE) & ~(0x3u << 6)) | (1u << 6);
}

static void configure_uart(void)
{
    /* PA2, AF7: USART2 TX. PA3 remains in its reset state. */
    GPIO_AFRL(GPIOA_BASE) = (GPIO_AFRL(GPIOA_BASE) & ~(0xFu << 8)) | (7u << 8);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(3u << 4)) | (2u << 4);

    RCC_CCIPR = (RCC_CCIPR & ~(3u << 2)) | (2u << 2); /* USART2 clock: HSI16 */
    RCC_APB1ENR1 |= 1u << 17;
    (void)RCC_APB1ENR1;

    USART2_BRR = (HSI_HZ + UART_BAUD / 2u) / UART_BAUD;
    /* M0 counts parity in the frame: 9 bits = 8 data bits + even parity. */
    USART2_CR1 = USART_CR1_M0 | USART_CR1_PCE | USART_CR1_TE | USART_CR1_UE;
}

static void uart_write(const char *message)
{
    while (*message != '\0') {
        while ((USART2_ISR & (1u << 7)) == 0u) {
        }
        USART2_TDR = (uint8_t)*message++;
    }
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
#define CAN_CKDIV REG32(0x40006500u)
#define CAN_INIT (1u << 0)
#define CAN_CCE (1u << 1)
#define CAN_MON (1u << 5)
#define CAN_FIFO_LOST (1u << 2)
#define CAN_FIFO0_BASE (0x4000A400u + 0xB0u)
#define CAN_ELEMENT_BYTES 72u

typedef struct {
    uint32_t id_word, dlc_word, first_data, second_data;
} Frame;

static int wait_flag(volatile uint32_t *reg, uint32_t mask, uint32_t value,
                     unsigned timeout_ms)
{
    (void)SYST_CSR;
    while ((*reg & mask) != value) {
        if ((SYST_CSR & (1u << 16)) && --timeout_ms == 0u) return 0;
    }
    return 1;
}

static const char *start_can(void)
{
    /* Y1 provides the 8 MHz FDCAN clock. CPU and UART stay on HSI16. */
    RCC_CR |= 1u << 16;
    if (!wait_flag(&RCC_CR, 1u << 17, 1u << 17, 100u)) return "HSE8_TIMEOUT";
    RCC_CCIPR &= ~(3u << 24);
    RCC_APB1ENR1 |= 1u << 25;
    (void)RCC_APB1ENR1;

    /* PA11 AF9 receives U8 RXD. PA12 remains in its reset state. */
    GPIO_AFRH(GPIOA_BASE) = (GPIO_AFRH(GPIOA_BASE) & ~(15u << 12)) | (9u << 12);
    GPIO_MODER(GPIOA_BASE) = (GPIO_MODER(GPIOA_BASE) & ~(3u << 22)) | (2u << 22);

    CAN_CCCR &= ~(1u << 4); /* Leave clock stop if requested. */
    if (!wait_flag(&CAN_CCCR, 1u << 3, 0u, 100u)) return "FDCAN_CLOCK_STOP";
    CAN_CCCR |= CAN_INIT;
    if (!wait_flag(&CAN_CCCR, CAN_INIT, CAN_INIT, 100u)) return "FDCAN_INIT";
    CAN_CCCR = CAN_INIT | CAN_CCE;
    CAN_CCCR = CAN_INIT | CAN_CCE | CAN_MON;
    CAN_CKDIV = 0u;
    /* BRP=1, sync=1 TQ, TSEG1=6 TQ, TSEG2=1 TQ, SJW=1 TQ. */
    CAN_NBTP = 5u << 8;
    CAN_RXGFC = 3u; /* Reject remote frames, route unfiltered data frames to FIFO0. */
    CAN_IR = CAN_FIFO_LOST;
    CAN_CCCR = CAN_MON;
    if (!wait_flag(&CAN_CCCR, CAN_INIT | CAN_MON, CAN_MON, 100u)) return "FDCAN_MON";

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

static void uart_hex(uint32_t value, unsigned digits)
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

static void uart_count(unsigned value)
{
    char output[11];
    unsigned end = sizeof output - 1u;
    output[end] = '\0';
    do {
        output[--end] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value);
    uart_write(output + end);
}

static void report_frame(const Frame *frame)
{
    unsigned extended = (frame->id_word >> 30) & 1u;
    unsigned length = (frame->dlc_word >> 16) & 15u;
    uart_write(extended ? " LAST_EXT=0x" : " LAST_STD=0x");
    if (extended) uart_hex(frame->id_word & 0x1FFFFFFFu, 8u);
    else uart_hex((frame->id_word >> 18) & 0x7FFu, 3u);
    uart_write(" DLC=");
    uart_count(length);
    uart_write(" DATA=");
    for (unsigned byte = 0; byte < length && byte < 8u; ++byte) {
        uint32_t word = byte < 4u ? frame->first_data : frame->second_data;
        uart_hex(word >> ((byte & 3u) * 8u), 2u);
    }
}

int main(void)
{
    disable_bridge();
    configure_uart();
    SYST_RVR = HSI_HZ / 1000u - 1u;
    SYST_CVR = 0;
    SYST_CSR = 5u;

    const char *error = start_can();
    if (error) {
        uart_write("V3 CAN INIT FAILED ");
        uart_write(error);
        uart_write(" | bridge off\r\n");
        for (;;) {}
    }
    uart_write("V3 CAN LISTEN 1M HSE8 8E1 | bridge off\r\n");

    Frame last;
    unsigned ms = 0, frames = 0, id417 = 0, id427 = 0;
    for (;;) {
        if (receive_frame(&last)) {
            ++frames;
            if (!(last.id_word & (1u << 30))) {
                unsigned id = (last.id_word >> 18) & 0x7FFu;
                if (id == 0x417u) ++id417;
                if (id == 0x427u) ++id427;
            }
        }
        if ((SYST_CSR & (1u << 16)) && ++ms == 1000u) {
            unsigned lost = (CAN_IR & CAN_FIFO_LOST) != 0u;
            if (lost) CAN_IR = CAN_FIFO_LOST;
            unsigned protocol = CAN_PSR;
            unsigned errors = CAN_ECR;
            uart_write("CAN RX=");
            uart_count(frames);
            uart_write(" ID417=");
            uart_count(id417);
            uart_write(" ID427=");
            uart_count(id427);
            uart_write(" FIFO_LOST=");
            uart_count(lost);
            uart_write(" PSR=0x");
            uart_hex(protocol, 8u);
            uart_write(" ECR=0x");
            uart_hex(errors, 8u);
            if (frames) report_frame(&last);
            uart_write("\r\n");
            ms = frames = id417 = id427 = 0;
        }
    }
}
