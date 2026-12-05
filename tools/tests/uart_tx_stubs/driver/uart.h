#pragma once
#include <cstdint>
#include <cstddef>
using uart_port_t=int;
using esp_err_t=int;
constexpr uart_port_t UART_NUM_2=2;
constexpr esp_err_t ESP_OK=0,ESP_ERR_TIMEOUT=1,ESP_FAIL=-1;
int uart_tx_chars(uart_port_t,const char*,uint32_t);
int uart_write_bytes(uart_port_t,const void*,size_t);
esp_err_t uart_get_tx_buffer_free_size(uart_port_t,size_t*);
esp_err_t uart_wait_tx_done(uart_port_t,uint32_t);
