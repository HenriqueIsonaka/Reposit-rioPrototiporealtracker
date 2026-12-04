#include <zephyr/kernel.h>       
#include <zephyr/device.h>        
#include <zephyr/drivers/gpio.h> 
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/adc.h>

LOG_MODULE_REGISTER(MEGABRAIN, LOG_LEVEL_DBG);

// Para oeste: PINMASK setbits(1). Para leste: PINMASK clearbits(0)
// fim alto: oeste. fim baixo: leste
#define PORTA_A DT_NODELABEL(gpioa)
#define PORTA_B DT_NODELABEL(gpiob)
#define PORTA_D DT_NODELABEL(gpiod)
#define PINO_RELE1 9 // PTB 9
#define PINO_RELE2 10 // PTB 10
#define PIN_MASK (BIT(PINO_RELE1) | BIT(PINO_RELE2))

#define PINO_FIMH 12 // PTA 12
#define PINO_FIML 0 // PTD 0

#define ONOFF 11 // PTB 11: rele auxiliar

#define DEBOUNCE_TIME_MS 20

static struct k_work_delayable debounce_h;
static struct k_work_delayable debounce_l;

//ADC-LDR
#define ADC_RESOLUTION   12
#define ADC_GAIN   ADC_GAIN_1
#define ADC_REFERENCE   ADC_REF_INTERNAL
#define ADC_ACQUISITION_TIME   ADC_ACQ_TIME_DEFAULT
#define ADC_VREF_MV   3300
#define ADC_CHANNEL_ID_L   8 // PTB 0 --3
#define ADC_CHANNEL_ID_O   9 //PTB 1 --4
#define ADC_CHANNEL_ID_NOITE 12 // PTB 2
#define margem_LDR 100 // a ser definido
#define Delay_Leitura 100 // a ser definido
#define Noite   2600 // a ser definido
#define Tempo_dormir  10000 // soma com tempo fixado
//#define TEMPO_RETORNO 6000
#define FIXADO 5000
#define RETORNO_u 500000

static int16_t sample_buffer_L;
static int16_t sample_buffer_O;
static int16_t sample_buffer_noite;

int verificador = 0;
int estaNoite = 0;
int limite = 0; 

const struct device *gpioa_dev = DEVICE_DT_GET(PORTA_A);
const struct device *gpiob_dev = DEVICE_DT_GET(PORTA_B);
const struct device *gpiod_dev = DEVICE_DT_GET(PORTA_D);

static struct gpio_callback fim_cb_data_h;
static struct gpio_callback fim_cb_data_l;

int32_t ldrnoite = 0;

K_SEM_DEFINE(noite_sem, 0, 1);

void debounce_h_handler(struct k_work *work)
{
    int estado = gpio_pin_get(gpioa_dev, PINO_FIMH);
    if (estado == 0) {
        LOG_INF("Fim de curso SUPERIOR acionado!");
        gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
        k_busy_wait(RETORNO_u);
        gpio_pin_set(gpiob_dev, ONOFF, 0);
        LOG_INF("feito alto");
        limite = 1;
    }
}

void debounce_l_handler(struct k_work *work)
{
    int estado = gpio_pin_get(gpiod_dev, PINO_FIML);
    if (estado == 0) {
        LOG_INF("Fim de curso INFERIOR acionado!");
        gpio_port_set_bits_raw(gpiob_dev, PIN_MASK);
        k_busy_wait(RETORNO_u);
        gpio_pin_set(gpiob_dev, ONOFF, 0);
        LOG_INF("feito baixo");
        if(ldrnoite > Noite) {
            estaNoite = 1;
            k_sem_give(&noite_sem);
        }
        limite = 1;
    }
}
void fim_isr_h (const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
   k_work_reschedule(&debounce_h, K_MSEC(DEBOUNCE_TIME_MS));
}

void fim_isr_l (const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
    k_work_reschedule(&debounce_l, K_MSEC(DEBOUNCE_TIME_MS));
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
    struct adc_channel_cfg channel5_cfg = {
        .gain = ADC_GAIN,
        .reference = ADC_REFERENCE,
        .acquisition_time = ADC_ACQUISITION_TIME,
        .channel_id = ADC_CHANNEL_ID_NOITE,
        .differential = 0,
    };
    if (adc_channel_setup(adc_dev, &channel3_cfg) !=0) {
        printk("Erro ao configurar canal ADC\n");
        return 1;
    }
    if (adc_channel_setup(adc_dev, &channel4_cfg) !=0) {
        printk("Erro ao configurar canal ADC\n");
        return 1;
    }
    if (adc_channel_setup(adc_dev, &channel5_cfg) !=0) {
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
    struct adc_sequence sequence5 = {
        .channels = BIT(ADC_CHANNEL_ID_NOITE),
        .buffer = &sample_buffer_noite,
        .buffer_size = sizeof(sample_buffer_noite),
        .resolution = ADC_RESOLUTION,
    };
    // Configuração rele

    if(!device_is_ready(gpioa_dev)) {
        LOG_ERR("ERRO: Porta A não está pronta");
        return 1;
    }

    if(!device_is_ready(gpiob_dev)) {
        LOG_ERR("ERRO: Porta B não está pronta");
        return 1;
    }
    if(!device_is_ready(gpiod_dev)) {
        LOG_ERR("ERRO: Porta D não está pronta");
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

    int ret4 = gpio_pin_configure(gpiod_dev, PINO_FIML, GPIO_INPUT | GPIO_PULL_UP);
    if (ret4 != 0) {
        printk("Erro ao configurar pino %d\n", PINO_FIML);
        return;
    }

    int ret5  = gpio_pin_configure(gpiob_dev, ONOFF, GPIO_OUTPUT_ACTIVE);
    if(ret5 < 0) {
        LOG_ERR("ERRO: falhou em configurar pino %d\n", ONOFF);
    }

    k_work_init_delayable(&debounce_h, debounce_h_handler);
    k_work_init_delayable(&debounce_l, debounce_l_handler);

    //printk("Estado do pino 1: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE1));
    //printk("Estado do pino 2: %d\n", gpio_pin_get(gpiob_dev, PINO_RELE2));

    gpio_pin_interrupt_configure(gpioa_dev, PINO_FIMH, GPIO_INT_EDGE_FALLING);
    gpio_pin_interrupt_configure(gpiod_dev, PINO_FIML, GPIO_INT_EDGE_FALLING);
    gpio_init_callback(&fim_cb_data_h, fim_isr_h, BIT(PINO_FIMH));
    gpio_add_callback(gpioa_dev, &fim_cb_data_h);

    gpio_init_callback(&fim_cb_data_l, fim_isr_l, BIT(PINO_FIML));
    gpio_add_callback(gpiod_dev, &fim_cb_data_l);

    while(1) {
        if(limite == 1) {
            k_msleep(FIXADO);
            limite = 0;
        }
        if(estaNoite == 1) {
            k_msleep(Tempo_dormir);
            estaNoite = 0;
        }
        int err3 = adc_read(adc_dev, &sequence3);
        int err4 = adc_read(adc_dev, &sequence4);
        int err5 = adc_read(adc_dev, &sequence5);
       
        if (err3 !=0) {
            printk("Falha na leitura do ADC: %d\n", err3);
        }
        else if (err4 !=0) {
            printk("Falha na leitura do ADC: %d\n", err4);
        }
        else if (err5 !=0) {
            printk("Falha na leitura do ADC: %d\n", err5);
        }
        else {
            int32_t Lmv = sample_buffer_L;
            int32_t Omv = sample_buffer_O;
            int32_t noitemv = sample_buffer_noite;
            adc_raw_to_millivolts (ADC_VREF_MV, ADC_GAIN, ADC_RESOLUTION, &Lmv);
            adc_raw_to_millivolts (ADC_VREF_MV, ADC_GAIN, ADC_RESOLUTION, &Omv);
            adc_raw_to_millivolts (ADC_VREF_MV, ADC_GAIN, ADC_RESOLUTION, &noitemv);
            uint32_t VL = Lmv - Omv;
            uint32_t VO = Omv;
            ldrnoite = noitemv;
            printk("ADC Leste: %d (raw), %d mV\n", sample_buffer_L, VL);
            printk("ADC Oeste: %d (raw), %d mV\n", sample_buffer_O, VO);
            printk("ADC noite: %d (raw), %d mV\n", sample_buffer_noite, noitemv);
            printk("\n");

            if(noitemv > Noite) {
                gpio_pin_set(gpiob_dev, ONOFF, 1);
                gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
                k_sem_take(&noite_sem, K_FOREVER);
            } else if(VL > VO + margem_LDR && limite == 0) { // vai para Oeste 
                gpio_pin_set(gpiob_dev, ONOFF, 1);
                gpio_port_set_bits_raw(gpiob_dev, PIN_MASK);
            } else if(VO > VL + margem_LDR && limite == 0) { // vai para Leste
                gpio_pin_set(gpiob_dev, ONOFF, 1);
                gpio_port_clear_bits_raw(gpiob_dev, PIN_MASK);
            } else { 
                gpio_pin_set(gpiob_dev, ONOFF, 0);
                limite = 1;
            }
            k_msleep(Delay_Leitura);
        }
    }
    return 0;
}