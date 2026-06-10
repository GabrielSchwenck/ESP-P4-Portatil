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
        // Não utilizamos "return;" aqui para forçar a execução do diagnóstico abaixo
    }

    // --- DIAGNÓSTICO FASE 1: TESTE RIGOROSO DE LEITURA/ESCRITA SPI ---
    ESP_LOGI(TAG, "--- INICIANDO DIAGNOSTICO SPI ---");
    writeReg(CC1101_SYNC1, 0xAB);
    uint8_t teste_spi = readReg(CC1101_SYNC1, CC1101_CONFIG_REGISTER);
    
    if(teste_spi == 0xAB) {
        ESP_LOGI(TAG, "[OK] SPI COMUNICANDO PERFEITAMENTE (Escrito: 0xAB, Lido: 0x%02X)", teste_spi);
    } else {
        ESP_LOGE(TAG, "[FALHA] ERRO NO SPI! MOSI/MISO COM PROBLEMA (Lido: 0x%02X)", teste_spi);
        ESP_LOGW(TAG, "-> Verifique os pinos 45, 46, 47 e 48. O problema e fisico ou do pino MISO.");
    }

    // --- CORRECÇÃO DE HARDWARE (EVITAR CURTO NO SINAL) ---
    // GDO2: Configurado como Entrada de Alta Impedância (Não utilizado)
    writeReg(CC1101_IOCFG2,   0x2E); 
    
    // CORRECÇÃO CRÍTICA: GDO0 configurado como Entrada (Alta Impedância).
    // O ESP32 irá forçar a saída (Output) e o CC1101 apenas lê (Input).
    writeReg(CC1101_IOCFG0,   0x2D); 
    
    // Modo assíncrono transparente (Transmissão ditada pelo pino GDO0)
    writeReg(CC1101_PKTCTRL0, 0x32); 

    // Modulação ASK/OOK, sem preâmbulo
    writeReg(CC1101_MDMCFG2,  0x30); 
    writeReg(CC1101_FREND0,   0x11); 

    // Tabela de potência de emissão RF (0x00 = Desligado, 0xC0 = Potência Máxima)
    uint8_t paTable[8] = {0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    writeBurstReg(CC1101_PATABLE, paTable, 8);

    ESP_LOGI(TAG, "CC1101 configurado com sucesso para modo transparente ASK/OOK.");
}

void task_transmissor_automatico(void *pvParameter) {
    ESP_LOGI(TAG, "Tarefa de transmissao iniciada.");

    enableTransmit(&mySwitch, PINO_RF);
    setProtocol(&mySwitch, PROTOCOLO);

    while(1) {
        ESP_LOGI(TAG, "--- INICIANDO CICLO DE TRANSMISSAO ---");
        
        // 1. Calibração obrigatória do Sintetizador (PLL) do rádio antes de emitir
        cmdStrobe(CC1101_SCAL);
        vTaskDelay(pdMS_TO_TICKS(5)); // Aguarda a calibração física estabilizar
        
        // 2. Comanda a entrada em modo Transmissão
        setTxState();
        vTaskDelay(pdMS_TO_TICKS(2)); // Aguarda estabilização de voltagem e RF
        
        // --- DIAGNÓSTICO FASE 2: VERIFICAÇÃO DO ESTADO INTERNO DO RÁDIO ---
        uint8_t marcstate = readReg(CC1101_MARCSTATE, CC1101_STATUS_REGISTER) & 0x1F;
        
        // Os estados 0x13, 0x14 ou 0x15 indicam que o rádio está verdadeiramente em TX
        if (marcstate == 0x13 || marcstate == 0x14 || marcstate == 0x15) {
            ESP_LOGI(TAG, "[OK] RADIO ESTA EM MODO TX (MARCSTATE: 0x%02X)", marcstate);
        } else {
            ESP_LOGE(TAG, "[FALHA] RADIO RECUSOU O MODO TX! Voltou para estado: 0x%02X", marcstate);
            ESP_LOGW(TAG, "-> Problema de alimentacao, ou PLL nao conseguiu travar na frequencia de 433MHz.");
        }

        // 3. Envia o código a partir do ESP32 pelo pino GDO0
        ESP_LOGI(TAG, "Transmitindo sinal -> Codigo: %d | Protocolo: %d | Bits: %d", 
                 CODIGO_FIXO, PROTOCOLO, TAMANHO_BITS);
        sendCode(&mySwitch, CODIGO_FIXO, TAMANHO_BITS);

        // 4. Retorna ao repouso para não aquecer o módulo nem gastar energia
        setIdleState();

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void app_main() {
    ESP_LOGI(TAG, "Iniciando transmissor fixo de teste...");

    init_cc1101_para_rcswitch();

    initSwich(&mySwitch);

    xTaskCreate(&task_transmissor_automatico, "task_tx_auto", 4096, NULL, 5, NULL);
}