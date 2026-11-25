#include <zephyr/kernel.h>       
#include <zephyr/device.h>        
#include <zephyr/drivers/gpio.h> 
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/adc.h>

LOG_MODULE_REGISTER(MEGABRAIN, LOG_LEVEL_DBG);


#define PORTA_A DT_NODELABEL(gpioa)
#define PORTA_B DT_NODELABEL(gpiob)
#define PINO_RELE1 9 // PTB 9
#define PINO_RELE2 10 // PTB 10
#define PIN_MASK (BIT(PINO_RELE1) | BIT(PINO_RELE2))

#define PINO_FIMH 12 // PTA 12
#define PINO_FIML 13 // PTA 13

#define ONOFF 11 // PTB 11

//ADC-LDR
#define ADC_RESOLUTION   12
#define ADC_GAIN   ADC_GAIN_1
#define ADC_REFERENCE   ADC_REF_INTERNAL
#define ADC_ACQUISITION_TIME   ADC_ACQ_TIME_DEFAULT
#define ADC_VREF_MV   3300
#define ADC_CHANNEL_ID_L   0 // PTB 0 --3
#define ADC_CHANNEL_ID_O   1 //PTB 1 --4
#define ADC_CHANNEL_ID_NOITE 2 // PTB 20
// #define margem_LDR 100 // a ser definido
// #define Delay_Leitura 2000 // a ser definido
// #define Noite   200 // a ser definido
// #define Tempo_dormir  15000

static int16_t sample_buffer_L;
static int16_t sample_buffer_O;

int verificador = 0;

const struct device *gpioa_dev = DEVICE_DT_GET(PORTA_A);
const struct device *gpiob_dev = DEVICE_DT_GET(PORTA_B);

static struct gpio_callback fim_cb_data_h;
static struct gpio_callback fim_cb_data_l;

void fim_isr_h (const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
    /*if(gpio_pin_get(gpiob_dev, PINO_RELE1) == 1) {
        gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
    } else {
        gpio_port_set_bits_raw(gpiob_dev, PIN_MASK);
    }
    gpio_pin_set(gpiob_dev, ONOFF, 1);
    k_msleep(3000);
    gpio_pin_set(gpiob_dev, ONOFF, 0);
    */
    LOG_INF("interrupcao! alto !!");
    gpio_remove_callback(gpioa_dev, &fim_cb_data_h);
}

void fim_isr_l (const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
    /*if(gpio_pin_get(gpiob_dev, PINO_RELE1) == 1) {
        gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
    } else {
        gpio_port_set_bits_raw(gpiob_dev, PIN_MASK);
    }
    gpio_pin_set(gpiob_dev, ONOFF, 1);
    k_msleep(3000);
    gpio_pin_set(gpiob_dev, ONOFF, 0);
    */
    LOG_INF("interrupcao! baixo!!");
    gpio_remove_callback(gpioa_dev, &fim_cb_data_l);
}


int main (void) {
    // configuração adc
    const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc0));

    if(!device_is_ready(adc_dev)) {
        printk("ADC não está pronto\n");
        return 1;
    } 

    struct adc_channel_cfg channel3_cfg = {
        .gain = ADC_GAIN,
        .reference = ADC_REFERENCE,
        .acquisition_time = ADC_ACQUISITION_TIME,
        .channel_id = ADC_CHANNEL_ID_L,
        .differential = 0,
    };
    if (adc_channel_setup(adc_dev, &channel3_cfg) !=0) {
        printk("Erro ao configurar canal ADC\n");
        return 1;
    }
    struct adc_channel_cfg channel4_cfg = {
        .gain = ADC_GAIN,
        .reference = ADC_REFERENCE,
        .acquisition_time = ADC_ACQUISITION_TIME,
        .channel_id = ADC_CHANNEL_ID_O,
        .differential = 0,
    };
    if (adc_channel_setup(adc_dev, &channel4_cfg) !=0) {
        printk("Erro ao configurar canal ADC\n");
        return 1;
    }

    struct adc_sequence sequence3 = {
        .channels = BIT(ADC_CHANNEL_ID_L),
        .buffer = &sample_buffer_L,
        .buffer_size = sizeof(sample_buffer_L),
        .resolution = ADC_RESOLUTION,
    };
    struct adc_sequence sequence4 = {
        .channels = BIT(ADC_CHANNEL_ID_O),
        .buffer = &sample_buffer_O,
        .buffer_size = sizeof(sample_buffer_O),
        .resolution = ADC_RESOLUTION,
    };
    // Configuração rele

    if(!device_is_ready(gpioa_dev)) {
        LOG_ERR("ERRO: Porta A não está pronta");
        return 1;
    }

    if(!device_is_ready(gpiob_dev)) {
        LOG_ERR("ERRO: Porta A não está pronta");
        return 1;
    }
    int ret1  = gpio_pin_configure(gpiob_dev, PINO_RELE1, GPIO_OUTPUT_ACTIVE);
    if(ret1 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino 4");
    }

    int ret2  = gpio_pin_configure(gpiob_dev, PINO_RELE2, GPIO_OUTPUT_ACTIVE);
    if(ret2 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino 5");
    }

    int ret3 = gpio_pin_configure(gpioa_dev, PINO_FIMH, GPIO_INPUT | GPIO_PULL_UP);
    if (ret3 != 0) {
        printk("Erro ao configurar pino %d\n", PINO_FIMH);
        return;
    }

    int ret4 = gpio_pin_configure(gpioa_dev, PINO_FIML, GPIO_INPUT | GPIO_PULL_UP);
    if (ret4 != 0) {
        printk("Erro ao configurar pino %d\n", PINO_FIML);
        return;
    }

    int ret5  = gpio_pin_configure(gpiob_dev, ONOFF, GPIO_OUTPUT_INACTIVE);
    if(ret5 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino %d\n", ONOFF);
    }


    //printk("Estado do pino 1: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE1));
    //printk("Estado do pino 2: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE2));

    gpio_pin_interrupt_configure(gpioa_dev, PINO_FIMH, GPIO_INT_EDGE_FALLING);
    gpio_pin_interrupt_configure(gpioa_dev, PINO_FIML, GPIO_INT_EDGE_FALLING);
    gpio_init_callback(&fim_cb_data_h, fim_isr_h, BIT(PINO_FIMH));
    gpio_add_callback(gpioa_dev, &fim_cb_data_h);

    gpio_init_callback(&fim_cb_data_l, fim_isr_l, BIT(PINO_FIML));
    gpio_add_callback(gpioa_dev, &fim_cb_data_l);

    while(1) {
       // LOG_INF("Estado do pino 1: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE1));
       // LOG_INF("Estado do pino 2: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE2));
        k_msleep(2000);
        gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
       // LOG_INF("Estado do pino 2: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE1));
        //LOG_INF("Estado do pino 1: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE2));
        k_msleep(2000);
        gpio_port_set_bits_raw(gpiob_dev, PIN_MASK);
    }
    return 0;
}