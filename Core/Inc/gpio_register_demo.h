#ifndef GPIO_REGISTER_DEMO_H
#define GPIO_REGISTER_DEMO_H

#include "stm32f446xx.h"

static inline void LED_Init_Reg(void) {
    /* 1. 打开 GPIOA 时钟（不打开，后面写寄存器都无效） */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    /* 2. PA5 设为输出：MODER[11:10] = 01 */
    GPIOA->MODER &= ~(3UL << (5U * 2U));
    GPIOA->MODER |= (1UL << (5U * 2U));

    /* 3. 推挽输出：OTYPER bit5 = 0 */
    GPIOA->OTYPER &= ~(1UL << 5U);

    /* 4. 低速：OSPEEDR[11:10] = 00（复位值就是 0，可省略） */
    GPIOA->OSPEEDR &= ~(3UL << (5U * 2U));

    /* 5. 无上下拉：PUPDR[11:10] = 00 */
    GPIOA->PUPDR &= ~(3UL << (5U * 2U));

    /* 6. 默认输出低：BSRR 高 16 位写 1 = 清零 */
    GPIOA->BSRR = (1UL << (5U + 16U));
}

static inline void LED_On(void) { GPIOA->BSRR = (1UL << 5U); /* 置位 */ }

static inline void LED_Off(void) { GPIOA->BSRR = (1UL << (5U + 16U)); /* 清零 */ }

static inline void LED_Toggle(void) { GPIOA->ODR ^= (1UL << 5U); /* 读-改-写，非原子 */ }

// -----

static volatile uint8_t g_btn_pressed = 0;

static inline void BUTTON_Init_Reg(void) {
    /* 1. 打开 GPIOC 时钟 */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;

    /* 2. PC13 设为输入：MODER[27:26] = 00 */
    GPIOC->MODER &= ~(3UL << (13U * 2U));

    /* 3. 上拉：PUPDR[27:26] = 01 */
    GPIOC->PUPDR &= ~(3UL << (13U * 2U));
    GPIOC->PUPDR |= (1UL << (13U * 2U));
}

static inline uint8_t BUTTON_Pressed(void) {
    /* IDR bit13 = 0 表示按下 */
    return ((GPIOC->IDR & (1UL << 13U)) == 0U);
}

static inline void BUTTON_EXTI_Init_Reg(void) {
    /* 1. 时钟：GPIO C + SYSCFG */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    /* 2. PC13 输入 + 上拉 */
    GPIOC->MODER &= ~(3UL << (13U * 2U));
    GPIOC->PUPDR &= ~(3UL << (13U * 2U));
    GPIOC->PUPDR |= (1UL << (13U * 2U));

    /* 3. 把 EXTI13 的源头选为 PC：
          EXTI0–3   -> EXTICR[0]
          EXTI4–7   -> EXTICR[1]
          EXTI8–11  -> EXTICR[2]
          EXTI12–15 -> EXTICR[3]
          line13 在 EXTICR[3] 的 bit[7:4]，0b0010 = 端口 C */
    SYSCFG->EXTICR[3] &= ~(0xFUL << 4U);
    SYSCFG->EXTICR[3] |= (0x2UL << 4U);

    /* 4. 配置 EXTI line 13 */
    EXTI->IMR |= (1UL << 13U);   /* 开放中断 */
    EXTI->EMR &= ~(1UL << 13U);  /* 不用事件模式 */
    EXTI->RTSR &= ~(1UL << 13U); /* 不要上升沿 */
    EXTI->FTSR |= (1UL << 13U);  /* 要下降沿（按下） */

    /* 5. NVIC：使能 EXTI15_10 中断并设优先级 */
    NVIC_SetPriority(EXTI15_10_IRQn, 5U);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* 中断服务函数：名字必须和启动文件向量表里的一致 */
void EXTI15_10_IRQHandler(void) {
    if ((EXTI->PR & (1UL << 13U)) != 0U) {
        EXTI->PR = (1UL << 13U); /* 写 1 清除挂起位 */
        g_btn_pressed = 1;
    }
}

#endif /* GPIO_REGISTER_DEMO_H */
