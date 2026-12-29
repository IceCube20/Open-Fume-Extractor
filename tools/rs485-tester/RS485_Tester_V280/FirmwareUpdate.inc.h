#pragma once
#include <Update.h>
#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_ota_ops.h>
#include "UpdatePage.h"

static bool firmwareUpdating=false, firmwareComplete=false;
static uint32_t firmwareActivity=0, firmwareRestartAt=0;
static size_t firmwareExpected=0, firmwareReceived=0, firmwarePrefixUsed=0;
static uint8_t firmwarePrefix[sizeof(esp_image_header_t)+sizeof(esp_image_segment_header_t)+sizeof(esp_app_desc_t)];
static String firmwareNonce, firmwareError;
static int firmwareStatus=400;

static const esp_partition_t* firmwareNextPartition(){
  const esp_partition_t* next=esp_ota_get_next_update_partition(nullptr);
  const esp_partition_t* current=esp_ota_get_running_partition();
  return next&&current&&next->address!=current->address?next:nullptr;
}

static void firmwareFail(int status,const char* message){
  if(Update.isRunning())Update.abort();
  firmwareUpdating=false;firmwareComplete=false;firmwareStatus=status;firmwareError=message;
}
static bool firmwareHeaderValid(){
  esp_image_header_t image;esp_app_desc_t app;
  memcpy(&image,firmwarePrefix,sizeof(image));
  memcpy(&app,firmwarePrefix+sizeof(esp_image_header_t)+sizeof(esp_image_segment_header_t),sizeof(app));
  return image.magic==ESP_IMAGE_HEADER_MAGIC && image.chip_id==CONFIG_IDF_FIRMWARE_CHIP_ID &&
    app.magic_word==ESP_APP_DESC_MAGIC_WORD &&
    memcmp(app.project_name,esp_app_get_description()->project_name,sizeof(app.project_name))==0;
}
static void firmwareUpload(){
  HTTPUpload& upload=web.upload();
  if(upload.status==UPLOAD_FILE_START){
    firmwareComplete=false;firmwareError="";firmwareStatus=400;
    if(firmwareRestartAt){firmwareFail(409,"Restart pending");return;}
    if(firmwareUpdating){firmwareFail(409,"Previous upload still active; retry");return;}
    if(running){firmwareFail(409,"Stop the measurement before updating");return;}
    if(web.header("Origin")!="http://"+web.hostHeader()||web.header("X-RS485-Update")!=firmwareNonce){firmwareFail(403,"Invalid update origin or token; reload the update page");return;}
    const esp_partition_t* partition=firmwareNextPartition();
    const String sizeText=web.arg("size");char* end=nullptr;
    unsigned long requested=strtoul(sizeText.c_str(),&end,10);
    if(!partition||!sizeText.length()||!end||*end||requested<sizeof(firmwarePrefix)||requested>partition->size){firmwareFail(400,"Invalid image size or no OTA partition");return;}
    if(upload.name!="firmware"||!upload.filename.endsWith(".bin")){firmwareFail(400,"Application .bin required");return;}
    firmwareExpected=requested;firmwareReceived=0;firmwarePrefixUsed=0;firmwareActivity=millis();firmwareUpdating=true;
  }else if(upload.status==UPLOAD_FILE_WRITE && firmwareUpdating){
    firmwareActivity=millis();
    if(upload.currentSize>firmwareExpected-firmwareReceived){firmwareFail(413,"Image exceeds declared size");return;}
    firmwareReceived+=upload.currentSize;
    size_t position=0;
    if(firmwarePrefixUsed<sizeof(firmwarePrefix)){
      const size_t count=min(upload.currentSize,sizeof(firmwarePrefix)-firmwarePrefixUsed);
      memcpy(firmwarePrefix+firmwarePrefixUsed,upload.buf,count);firmwarePrefixUsed+=count;position=count;
      if(firmwarePrefixUsed==sizeof(firmwarePrefix)){
        if(!firmwareHeaderValid()){firmwareFail(422,"Wrong chip, application or image header; use the normal RS485 Tester .bin");return;}
        if(!Update.begin(firmwareExpected,U_FLASH)||Update.write(firmwarePrefix,sizeof(firmwarePrefix))!=sizeof(firmwarePrefix)){firmwareFail(500,"Could not begin OTA write");return;}
      }
    }
    if(position<upload.currentSize && Update.write(upload.buf+position,upload.currentSize-position)!=upload.currentSize-position)firmwareFail(500,"Firmware write failed");
  }else if(upload.status==UPLOAD_FILE_END && firmwareUpdating){
    if(firmwareReceived!=firmwareExpected||upload.totalSize!=firmwareExpected||firmwarePrefixUsed!=sizeof(firmwarePrefix)){firmwareFail(422,"Incomplete firmware image");return;}
    firmwareComplete=true;firmwareActivity=millis();
  }else if(upload.status==UPLOAD_FILE_ABORTED){
    firmwareFail(400,"Upload aborted; installed firmware unchanged");
  }
}
static void firmwareRoutes(){
  char nonce[33];for(unsigned i=0;i<4;i++)snprintf(nonce+i*8,9,"%08lx",(unsigned long)esp_random());firmwareNonce=nonce;
  const char* headers[]={"Origin","X-RS485-Update"};web.collectHeaders(headers,2);
  web.on("/update",HTTP_GET,[]{web.sendHeader("Cache-Control","no-store");web.send_P(200,"text/html; charset=utf-8",UPDATE_PAGE);});
  web.on("/update/info",HTTP_GET,[]{
    const esp_partition_t* partition=firmwareNextPartition();
    String data="{\"version\":\"2.8.3-Preview\",\"chip\":\""+jsonEsc(ESP.getChipModel())+"\",\"capacity\":"+String(partition?partition->size:0)+",\"running\":"+(running?"true":"false")+",\"busy\":"+(firmwareUpdating||firmwareRestartAt?"true":"false")+",\"nonce\":\""+firmwareNonce+"\"}";
    web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",data);
  });
  web.on("/update",HTTP_POST,[]{
    web.sendHeader("Cache-Control","no-store");web.sendHeader("Connection","close");
    if(firmwareComplete&&firmwareUpdating){
      if(!Update.end(false))firmwareFail(422,"Firmware validation failed");
      else{
        firmwareUpdating=false;firmwareComplete=false;
        web.send(200,"text/plain; charset=utf-8","OK");firmwareRestartAt=millis()+750;return;
      }
    }
    web.send(firmwareStatus,"text/plain; charset=utf-8",firmwareError.length()?firmwareError:"No firmware received");
  },firmwareUpload);
}
static void firmwareService(){
  if(firmwareUpdating&&(uint32_t)(millis()-firmwareActivity)>30000)firmwareFail(408,"Upload timed out");
  if(firmwareRestartAt&&(int32_t)(millis()-firmwareRestartAt)>=0)ESP.restart();
}

