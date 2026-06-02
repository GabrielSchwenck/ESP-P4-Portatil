#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "RCSwitch.h"
#include "cc1101.h"

static const char *TAG = "RF_TX_PERIODICO";

#define PINO_RF       49         
#define CODIGO_FIXO   1234567   
#define PROTOCOLO     1          
#define TAMANHO_BITS  24         

RCSWITCH_t mySwitch;


void init_cc1101_para_rcswitch() {

    if (init(CFREQ_433, CSPEED_4800) != ESP_OK) {
        ESP_LOGE(TAG, "Falha na inicializacao do CC1101 via SPI!");
        return;
    }

    writeReg(CC1101_IOCFG2,   0x0D); 
    writeReg(CC1101_IOCFG0,   0x0D); 
    writeReg(CC1101_PKTCTRL0, 0x32); 

    writeReg(CC1101_MDMCFG2,  0x30); 
    writeReg(CC1101_FREND0,   0x11); 

    uint8_t paTable[8] = {0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    writeBurstReg(CC1101_PATABLE, paTable, 8);

    ESP_LOGI(TAG, "CC1101 configurado com sucesso para modo transparente ASK/OOK.");
}

void task_transmissor_automatico(void *pvParameter) {
    ESP_LOGI(TAG, "Tarefa de transmissao iniciada.");

    enableTransmit(&mySwitch, PINO_RF);
    setProtocol(&mySwitch, PROTOCOLO);

    while(1) {
        ESP_LOGI(TAG, "Transmitindo sinal -> Codigo: %d | Protocolo: %d | Bits: %d", 
                 CODIGO_FIXO, PROTOCOLO, TAMANHO_BITS);

        setTxState();

        sendCode(&mySwitch, CODIGO_FIXO, TAMANHO_BITS);

        setIdleState();

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main() {
    ESP_LOGI(TAG, "Iniciando transmissor fixo de teste...");

    init_cc1101_para_rcswitch();

    initSwich(&mySwitch);

    xTaskCreate(&task_transmissor_automatico, "task_tx_auto", 4096, NULL, 5, NULL);
}