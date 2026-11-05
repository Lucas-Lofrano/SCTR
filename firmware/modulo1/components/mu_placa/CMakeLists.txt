idf_component_register(SRCS "mu_placa.c" "mu_tarefas.c" "mu_controle.c" "mu_fonte_adc_mock.c" "mu_fonte_adc_real.c" "mu_saidas.c" "mu_nvs.c"
                            "mu_rede.c" "mu_bancada.c" "mu_teste_rede.c"
                       INCLUDE_DIRS "include"
                       REQUIRES mu_nucleo mu_mock mu_protocolo
                       PRIV_REQUIRES esp_driver_gpio esp_driver_gptimer esp_driver_usb_serial_jtag esp_ringbuf esp_timer
                                     esp_rom freertos log nvs_flash espressif__led_strip esp_system esp_adc esp_wifi
                                     esp_netif esp_event lwip esp_hw_support esp_hal_ana_conv)
