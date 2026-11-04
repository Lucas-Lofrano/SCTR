# esp_adc entra na lista para o Kconfig dele valer no sdkconfig (RR-08), mesmo antes de o ADC real ser usado.
idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES mu_nucleo mu_mock mu_protocolo esp_timer freertos log esp_adc)
