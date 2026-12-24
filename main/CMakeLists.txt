idf_component_register(
    SRCS
        "app_main.cpp"
        "led_manager/led_manager.cpp"
        "network_manager/network_manager.cpp"
        "ota/ota_manager.cpp"
        "reset_button/reset_button.cpp"
        "storage/storage.cpp"
        "web_server/web_server.cpp"
    INCLUDE_DIRS "."
    PRIV_INCLUDE_DIRS "../secrets"
    EMBED_TXTFILES "../web/setup.html"
    PRIV_REQUIRES
        app_update bootloader_support dns_server esp_app_format esp_driver_gpio esp_event esp_http_server
        esp_hw_support esp_netif esp_partition esp_timer esp_wifi nvs_flash)
