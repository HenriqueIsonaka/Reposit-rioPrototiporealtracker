#include <zephyr/kernel.h>       
#include <zephyr/device.h>        
#include <zephyr/drivers/gpio.h> 
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(MEGABRAIN, LOG_LEVEL_DBG);

#define PORTA_A DT_NODELABEL(gpioa)
#define PINO_RELE1 4
#define PINO_RELE2 5
#define PIN_MASK (BIT(PINO_RELE1) | BIT(PINO_RELE2))

const struct device *gpioa_dev = DEVICE_DT_GET(PORTA_A);



int main (void) {
    int ret1, ret2;
    if(!device_is_ready(gpioa_dev)) {
        LOG_ERR("ERRO: Porta A não está pronta");
        return 1;
    }
    ret1  = gpio_pin_configure(gpioa_dev, PINO_RELE1, GPIO_OUTPUT_ACTIVE);
    if(ret1 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino 4");
    }

    ret2  = gpio_pin_configure(gpioa_dev, PINO_RELE2, GPIO_OUTPUT_INACTIVE);
    if(ret1 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino 5");
    }

    printk("Estado do pino 1: %d\n", gpio_pin_get(gpioa_dev, 4));
    printk("Estado do pino 2: %d\n", gpio_pin_get(gpioa_dev, 5));
    while(1) {
        LOG_INF("Estado do pino 1: %d\n", gpio_pin_get(gpioa_dev, 4));
        LOG_INF("Estado do pino 2: %d\n", gpio_pin_get(gpioa_dev, 5));
        k_msleep(1000);
        gpio_port_clear_bits_raw(gpioa_dev, PIN_MASK);
        LOG_INF("Estado do pino 2: %d\n", gpio_pin_get(gpioa_dev, 4));
        LOG_INF("Estado do pino 1: %d\n", gpio_pin_get(gpioa_dev, 5));
        k_msleep(1000);
        gpio_port_set_bits_raw(gpioa_dev, PIN_MASK);
    }
    return 0;
}