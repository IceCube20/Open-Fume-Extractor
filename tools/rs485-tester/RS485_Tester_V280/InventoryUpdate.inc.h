#pragma once
#include <cJSON.h>

// Keep the existing file ID: saved measurements refer to it.
static void inventory_update_handler() {
  if(!dbReady){web.send(503,"text/plain; charset=utf-8","LittleFS unavailable");return;}
  if(running){web.send(409,"text/plain; charset=utf-8","Measurement running");return;}
  const String id=web.arg("id");
  if(!dbIdValid(id)||web.args()>5){web.send(400,"text/plain; charset=utf-8","Invalid module ID or arguments");return;}
  const String path="/inventory/"+id+".json";
  if(!LittleFS.exists(path)){web.send(404,"text/plain; charset=utf-8","Module not found");return;}
  const char* keys[]={"name","source","chip","notes"};
  const size_t limits[]={320,800,320,800};
  cJSON* object=cJSON_CreateObject();
  if(!object){web.send(507,"text/plain; charset=utf-8","Not enough RAM");return;}
  for(unsigned i=0;i<4;i++){
    String value=web.arg(keys[i]);if(i==0)value.trim();
    if((i==0&&!value.length())||value.length()>limits[i]||value.length()!=strlen(value.c_str())){
      cJSON_Delete(object);web.send(400,"text/plain; charset=utf-8","Invalid module metadata");return;
    }
    if(!cJSON_AddStringToObject(object,keys[i],value.c_str())){
      cJSON_Delete(object);web.send(507,"text/plain; charset=utf-8","Not enough RAM");return;
    }
  }
  char* encoded=cJSON_PrintUnformatted(object);cJSON_Delete(object);
  if(!encoded){web.send(507,"text/plain; charset=utf-8","Not enough RAM");return;}
  const size_t length=strlen(encoded);
  const char* temporary="/inventory/edit.tmp";
  File file=LittleFS.open(temporary,"w");
  if(!file){cJSON_free(encoded);web.send(507,"text/plain; charset=utf-8","Write failed");return;}
  const size_t written=file.write(reinterpret_cast<const uint8_t*>(encoded),length);
  file.flush();file.close();cJSON_free(encoded);
  // Never delete the original before replacing it.
  if(written!=length||!LittleFS.rename(temporary,path)){
    LittleFS.remove(temporary);web.send(507,"text/plain; charset=utf-8","Update failed; original module retained");return;
  }
  web.send(200,"text/plain; charset=utf-8",id);
}
