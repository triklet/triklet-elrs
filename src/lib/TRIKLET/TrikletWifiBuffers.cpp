#if defined(USE_TRIKLET)

#include <algorithm>

#include <esp_wifi.h>

static const int kDynamicBuffers = 8;

static const int kStaticRxBuffers = 2;

extern "C" esp_err_t __real_esp_wifi_init(const wifi_init_config_t *config);

extern "C" esp_err_t __wrap_esp_wifi_init(const wifi_init_config_t *config)
{
    wifi_init_config_t cfg = *config;
    cfg.dynamic_rx_buf_num = std::min(cfg.dynamic_rx_buf_num, kDynamicBuffers);
    cfg.dynamic_tx_buf_num = std::min(cfg.dynamic_tx_buf_num, kDynamicBuffers);
    cfg.static_rx_buf_num = std::min(cfg.static_rx_buf_num, kStaticRxBuffers);
    cfg.ampdu_rx_enable = 0;
    cfg.ampdu_tx_enable = 0;
    return __real_esp_wifi_init(&cfg);
}

#endif
