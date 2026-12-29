#pragma once
const char INVENTORY_IDS_JS[] PROGMEM=R"IDS(
window.rs485ShortId=function(id,records){
  id=String(id);
  if(!/^[a-f0-9]{16}$/i.test(id))return id;
  let length=4;
  while(length<16&&(records||[]).some(record=>record.id!==id&&String(record.id).slice(-length).toLowerCase()===id.slice(-length).toLowerCase()))length+=2;
  return 'RS-'+id.slice(-length).toUpperCase();
};
)IDS";
