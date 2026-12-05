#pragma once
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include "FanIoLedRender.h"
#include "FanIoLedWire.h"

class FanIoLedTransport {
public:
  bool begin(const ofe_fanio::LedStripConfig& cfg) {
    end();
    pin_ = cfg.pin;
    digitalWrite(pin_, LOW); pinMode(pin_, OUTPUT);
    wire_bytes_ = ofe_fanio::ledWireBytes(ofe_fanio::ledFrameBytes(cfg));
    wire_ = static_cast<uint8_t*>(heap_caps_calloc(1,wire_bytes_,MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
    if (!wire_) { end(); return false; }
    spi_bus_config_t bus{};
    bus.mosi_io_num = pin_; bus.miso_io_num = -1; bus.sclk_io_num = -1;
    bus.quadwp_io_num = -1; bus.quadhd_io_num = -1;
    bus.max_transfer_sz = wire_bytes_;
    esp_err_t error = spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO);
    if (error != ESP_OK) { log_e("LED SPI bus: %d",int(error)); end(); return false; }
    owns_bus_ = true;
    spi_device_interface_config_t device{};
    device.clock_speed_hz = 8000000; device.spics_io_num = -1;
    device.queue_size = 1; device.flags = SPI_DEVICE_NO_DUMMY;
    error = spi_bus_add_device(SPI2_HOST,&device,&device_);
    if (error != ESP_OK) { log_e("LED SPI device: %d",int(error)); end(); return false; }
    return true;
  }
  bool show(const uint8_t* frame, size_t bytes, bool rgbw) {
    if (!device_ || !ofe_fanio::ledEncodeWire(frame,bytes,rgbw,wire_,wire_bytes_)) return false;
    spi_transaction_t transaction{};
    transaction.length = wire_bytes_*8;
    transaction.tx_buffer = wire_;
    // Blocking completion owns the DMA buffer until the entire frame is sent.
    return spi_device_transmit(device_,&transaction) == ESP_OK;
  }
  void end() {
    if (device_) { spi_bus_remove_device(device_); device_ = nullptr; }
    if (owns_bus_) { spi_bus_free(SPI2_HOST); owns_bus_ = false; }
    if (wire_) { heap_caps_free(wire_); wire_ = nullptr; }
    if (pin_ >= 0) { digitalWrite(pin_,LOW); pinMode(pin_,INPUT_PULLDOWN); pin_ = -1; }
    wire_bytes_ = 0;
  }
private:
  spi_device_handle_t device_ = nullptr;
  uint8_t* wire_ = nullptr;
  size_t wire_bytes_ = 0;
  int pin_ = -1;
  bool owns_bus_ = false;
};
