#pragma once
#include <Arduino.h>
using esp_err_t=int;
constexpr int ESP_OK=0,SPI2_HOST=2,SPI_DMA_CH_AUTO=3,SPI_DEVICE_NO_DUMMY=4;
using spi_device_handle_t=void*;
struct spi_bus_config_t{int mosi_io_num,miso_io_num,sclk_io_num,quadwp_io_num,quadhd_io_num,max_transfer_sz;};
struct spi_device_interface_config_t{int clock_speed_hz,spics_io_num,queue_size,flags;};
struct spi_transaction_t{size_t length=0;const void* tx_buffer=nullptr;};
inline esp_err_t spi_bus_initialize(int host,const spi_bus_config_t* cfg,int dma){
  assert(host==SPI2_HOST&&dma==SPI_DMA_CH_AUTO&&cfg->miso_io_num==-1&&cfg->sclk_io_num==-1);
  if(failBus||busOwned)return 1;busOwned=true;return ESP_OK;
}
inline esp_err_t spi_bus_add_device(int,const spi_device_interface_config_t* cfg,spi_device_handle_t* device){
  assert(cfg->clock_speed_hz==8000000&&cfg->spics_io_num==-1&&cfg->queue_size==1);
  if(failDevice)return 1;++devices;*device=reinterpret_cast<void*>(1);return ESP_OK;
}
inline esp_err_t spi_bus_remove_device(spi_device_handle_t){assert(devices==1);--devices;return ESP_OK;}
inline esp_err_t spi_bus_free(int){assert(busOwned&&!devices);busOwned=false;return ESP_OK;}
inline esp_err_t spi_device_transmit(spi_device_handle_t,const spi_transaction_t* tx){
  ++transfers;assert(busOwned&&devices==1&&tx->length%32==0);
  if(failTransfers){--failTransfers;return 1;}
  const uint8_t* start=static_cast<const uint8_t*>(tx->tx_buffer);
  lastWire.assign(start,start+tx->length/8);return ESP_OK;
}
