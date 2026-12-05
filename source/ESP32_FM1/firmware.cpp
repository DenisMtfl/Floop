#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_random.h>
#include <usb/usb_host.h>
#include <esp_heap_caps.h>
#include "protocol.h"
#include "ui.h"

// Program via COM / UART. Native USB is exclusively used as a host.
static WebServer web(80);
static usb_host_client_handle_t client=nullptr;
static usb_device_handle_t dev=nullptr;
static usb_transfer_t *rx=nullptr,*tx=nullptr;
static uint8_t nextAddress=0,epIn=0,epOut=0,iface=0;
static uint16_t inMps=64;
static bool claimed=false,gone=false,rxPending=false,txPending=false,ready=false,hostOK=false,fsOK=false;
static bool waiting=false,replyReady=false,transportError=false;
static uint8_t expected=0,replyCmd=0,reply[512],sxRx[700];
static size_t replyLen=0,sxLen=0;
static uint32_t deadline=0,nextPoll=0;
static String linkText="Waiting for FM-1",btText="--";
static uint8_t playing=0,deviceBusy=0;
static bool compatible=false;
static String slotNames[4];
static uint8_t slotZones[4]={};
static File incoming;
static String uploadPath,uploadError;
static size_t uploadBytes=0;
static bool uploading=false;
static constexpr const char* TMP="/.upload";
enum Stage { IDLE, PRECHECK, BEGIN_SLOT, DATA_SLOT, END_SLOT, DONE, FAILED };
static Stage stage=IDLE;
static File jobFile;
static uint8_t jobHeader[wire::HEADER],raw[512];
static uint32_t doneBytes=0,totalBytes=0,retryAt=0;
static uint8_t targetSlot=0;
static unsigned retries=0;
static bool overwritten=false; // user has explicitly authorized replacement
static String jobMessage="Ready.";
static bool runningJob(){return stage>=PRECHECK&&stage<=END_SLOT;}
static String jsQuote(const String&s){String o="\"";for(size_t i=0;i<s.length();i++){char c=s[i];if(c=='"'||c=='\\')o+='\\';if((uint8_t)c>=32)o+=c;}return o+'"';}
static bool goodName(const String&s){if(!s.length()||s.length()>40)return false;for(size_t i=0;i<s.length();i++){char c=s[i];if(!isalnum((unsigned char)c)&&c!='-'&&c!='_')return false;}return true;}
static String filePath(const String&s){return "/"+s+".fsmp";}
static bool validFile(const String&p,uint8_t*header=nullptr){
 File f=LittleFS.open(p,"r");if(!f||f.size()<wire::HEADER||f.size()>wire::MAX_SLOT)return false;
 size_t n=f.size();uint8_t*buf=(uint8_t*)heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!buf)buf=(uint8_t*)malloc(n);if(!buf)return false;
 bool ok=f.read(buf,n)==n&&wire::validSlot(buf,n);if(ok&&header)memcpy(header,buf,wire::HEADER);free(buf);return ok;
}
static void failJob(const String&s){if(jobFile)jobFile.close();stage=FAILED;jobMessage=s;waiting=false;replyReady=false;}
static void endJob(){if(jobFile)jobFile.close();stage=DONE;jobMessage="Sample loaded. Select USR"+String(targetSlot+1)+" on the FM-1.";nextPoll=millis()+300;}
static void parseRx(const uint8_t*p,size_t n){
 for(size_t i=0;i+3<n;i+=4){if((p[i]>>4)!=0)continue;unsigned cin=p[i]&15,k=cin==4?3:(cin>=5&&cin<=7?cin-4:0);if(!k)continue;
 for(unsigned j=1;j<=k;j++){uint8_t b=p[i+j];if(b==0xf0)sxLen=0;
 if(!sxLen&&b!=0xf0)continue;if(sxLen==sizeof sxRx){sxLen=0;continue;}sxRx[sxLen++]=b;
 if(b==0xf7){size_t l=0;uint8_t tmp[512];int c=wire::decode(sxRx,sxLen,tmp,sizeof tmp,l);sxLen=0;
 if(waiting&&!replyReady&&(c==expected||c==0)){replyCmd=(uint8_t)c;replyLen=l;memcpy(reply,tmp,l);replyReady=true;}}}}
}
static void rxCb(usb_transfer_t*t){rxPending=false;if(t->status==USB_TRANSFER_STATUS_COMPLETED){parseRx(t->data_buffer,t->actual_num_bytes);}else if(!gone)transportError=true;}
static void txCb(usb_transfer_t*t){txPending=false;if(t->status!=USB_TRANSFER_STATUS_COMPLETED&&!gone)transportError=true;}
static void eventCb(const usb_host_client_event_msg_t*m,void*){if(m->event==USB_HOST_CLIENT_EVENT_NEW_DEV){if(!dev)nextAddress=m->new_dev.address;}else if(m->event==USB_HOST_CLIENT_EVENT_DEV_GONE&&m->dev_gone.dev_hdl==dev)gone=true;}
static void daemon(void*){while(true){uint32_t f=0;usb_host_lib_handle_events(portMAX_DELAY,&f);}}
static void releaseDevice(){
 if(dev){if(rxPending){usb_host_endpoint_halt(dev,epIn);usb_host_endpoint_flush(dev,epIn);}
 if(txPending){usb_host_endpoint_halt(dev,epOut);usb_host_endpoint_flush(dev,epOut);}}
}
static void closeDevice(){
 if(rxPending||txPending)return;
 if(rx){usb_host_transfer_free(rx);rx=nullptr;}if(tx){usb_host_transfer_free(tx);tx=nullptr;}
 if(dev){if(claimed)usb_host_interface_release(client,dev,iface);usb_host_device_close(client,dev);}
 dev=nullptr;claimed=false;gone=false;ready=false;compatible=false;waiting=false;replyReady=false;sxLen=0;
 linkText="FM-1 disconnected";btText="--";if(runningJob())failJob("USB disconnected. Target slot may be empty; original file remains on the ESP32.");
}
static bool findMidi(const usb_config_desc_t*c){
 const uint8_t*p=(const uint8_t*)c;size_t n=c->wTotalLength;
 if(n<9||n>4096)return false;bool midi=false;epIn=epOut=0;
 for(size_t i=0;i+2<=n;){uint8_t l=p[i],t=p[i+1];if(l<2||i+l>n)return false;
 if(t==4&&l>=9){if(midi&&epIn&&epOut)return true;midi=p[i+3]==0&&p[i+5]==1&&p[i+6]==3;if(midi){iface=p[i+2];epIn=epOut=0;}}
 else if(midi&&t==5&&l>=7&&(p[i+3]&3)==2){uint8_t ep=p[i+2];uint16_t m=p[i+4]|p[i+5]<<8;if(m&&m<=64){if(ep&128){epIn=ep;inMps=m;}else epOut=ep;}}
 i+=l;}return midi&&epIn&&epOut;
}
static void openDevice(uint8_t a){
 if(usb_host_device_open(client,a,&dev)!=ESP_OK)return;
 const usb_config_desc_t*c=nullptr;
 if(usb_host_get_active_config_descriptor(dev,&c)!=ESP_OK||!findMidi(c)||usb_host_interface_claim(client,dev,iface,0)!=ESP_OK){closeDevice();linkText="No USB MIDI device";return;}claimed=true;
 if(usb_host_transfer_alloc(64,0,&rx)!=ESP_OK||usb_host_transfer_alloc(1024,0,&tx)!=ESP_OK){closeDevice();return;}
 rx->device_handle=dev;rx->bEndpointAddress=epIn;rx->num_bytes=inMps;rx->callback=rxCb;
 tx->device_handle=dev;tx->bEndpointAddress=epOut;tx->callback=txCb;
 ready=true;nextPoll=millis();linkText="USB MIDI detected; checking firmware";
}
static bool sendCmd(uint8_t cmd,const uint8_t*p,size_t n){
 if(!ready||gone||waiting||txPending)return false;
 uint8_t sx[700];size_t len=wire::frame(cmd,p,n,sx,sizeof sx);if(!len)return false;
 size_t bytes=wire::usbPackets(sx,len,tx->data_buffer,tx->data_buffer_size);if(!bytes)return false;
 tx->num_bytes=bytes;expected=cmd;replyReady=false;waiting=true;deadline=millis()+9000;
 if(usb_host_transfer_submit(tx)!=ESP_OK){waiting=false;transportError=true;return false;}txPending=true;return true;
}
static bool updateStatus(){
 if(replyCmd!=wire::COMPANION||replyLen<6||reply[0]!=1||reply[3]!=4||reply[4]!=80){compatible=false;linkText="SLOOP BT-USB firmware required";return false;}
 compatible=true;playing=reply[1];deviceBusy=reply[2];btText="";for(size_t i=5;i<replyLen&&reply[i];i++)btText+=(char)reply[i];
 linkText="FM-1 connected";return true;
}
static void finishIdleReply(){
 if(expected==wire::COMPANION){updateStatus();}
 else if(expected==wire::SAMPLE&&replyCmd==wire::SAMPLE&&replyLen>=47&&reply[0]==0&&reply[1]==4){
 for(int i=0;i<4;i++){size_t o=3+11*i;slotZones[i]=reply[o];slotNames[i]="";for(int j=0;j<8&&reply[o+1+j];j++)slotNames[i]+=(char)reply[o+1+j];}}
}
static bool sendStage(){
 if(stage==PRECHECK)return sendCmd(wire::COMPANION,nullptr,0);
 if(stage==BEGIN_SLOT){raw[0]=1;raw[1]=targetSlot;return sendCmd(wire::SAMPLE,raw,2);}
 if(stage==DATA_SLOT){uint32_t k=min((uint32_t)wire::CHUNK,totalBytes-doneBytes);raw[0]=2;raw[1]=targetSlot;wire::wr32(raw+2,doneBytes);
 if(!jobFile.seek(wire::HEADER+doneBytes)||jobFile.read(raw+6,k)!=k){failJob("Library read error");return false;}return sendCmd(wire::SAMPLE,raw,k+6);}
 if(stage==END_SLOT){raw[0]=3;raw[1]=targetSlot;memcpy(raw+2,jobHeader,wire::SENT_HEADER);return sendCmd(wire::SAMPLE,raw,2+wire::SENT_HEADER);}
 return false;
}
static void jobReply(){
 if(replyCmd==0){if(replyLen==1&&reply[0]==2&&++retries<80){retryAt=millis()+250;return;}failJob("FM-1 reported error "+String(replyLen?reply[0]:0));return;}
 if(stage==PRECHECK){if(!updateStatus()){failJob("Incompatible firmware");return;}if(playing){failJob("Please stop FM-1 playback.");return;}if(deviceBusy){if(++retries<80){retryAt=millis()+250;return;}failJob("FM-1 is busy");return;}stage=BEGIN_SLOT;}
 else {
 uint8_t sub=stage==BEGIN_SLOT?1:stage==DATA_SLOT?2:3;
 if(replyCmd!=wire::SAMPLE||replyLen<2||reply[0]!=sub||reply[1]!=targetSlot){failJob("Unexpected reply; transfer aborted");return;}
 if(stage==BEGIN_SLOT){overwritten=true;stage=DATA_SLOT;jobMessage="Writing sample ...";}
 else if(stage==DATA_SLOT){uint32_t want=doneBytes+min((uint32_t)wire::CHUNK,totalBytes-doneBytes);if(replyLen<6||wire::rd32(reply+2)!=want){failJob("Offset mismatch; transfer aborted");return;}doneBytes=want;if(doneBytes==totalBytes)stage=END_SLOT;}
 else if(stage==END_SLOT){if(replyLen<3||reply[2]!=jobHeader[6]){failJob("FM-1 could not confirm the slot");return;}endJob();}}
 retries=0;retryAt=millis();
}
static void usbLoop(){
 if(!hostOK)return;usb_host_client_handle_events(client,0);
 if(gone||transportError){if(transportError){linkText="USB error - reconnect cable";transportError=false;gone=true;}releaseDevice();if(!rxPending&&!txPending)closeDevice();return;}
 if(!dev&&nextAddress){uint8_t a=nextAddress;nextAddress=0;openDevice(a);}
 if(!ready)return;
 if(!rxPending){if(usb_host_transfer_submit(rx)==ESP_OK)rxPending=true;else{transportError=true;return;}}
 if(waiting&&replyReady){waiting=false;replyReady=false;if(runningJob())jobReply();else finishIdleReply();}
 else if(waiting&&(int32_t)(millis()-deadline)>=0){waiting=false;replyReady=false;if(runningJob())failJob("Timeout. Do not retry automatically; check FM-1.");else{compatible=false;linkText="No response from FM-1";}nextPoll=millis()+1500;}
 if(waiting||txPending)return;
 if(runningJob()){if((int32_t)(millis()-retryAt)>=0)sendStage();return;}
 if(!uploading&&(int32_t)(millis()-nextPoll)>=0){static bool querySlots=false;if(compatible&&querySlots){uint8_t a=0;sendCmd(wire::SAMPLE,&a,1);}else sendCmd(wire::COMPANION,nullptr,0);querySlots=!querySlots;nextPoll=millis()+1700;}
}
static void routeStatus(){
 String s="{\"connection\":"+jsQuote(linkText)+",\"compatible\":"+(compatible?"true":"false")+",\"playing\":"+(playing?"true":"false")+",\"bt\":"+jsQuote(btText)+",\"stage\":"+String(stage)+",\"message\":"+jsQuote(jobMessage)+",\"done\":"+String(doneBytes)+",\"total\":"+String(totalBytes)+",\"flash\":"+String(ESP.getFlashChipSize())+",\"psram\":"+String(ESP.getPsramSize())+",\"free\":"+String(fsOK?(LittleFS.totalBytes()-LittleFS.usedBytes()):0)+",\"slots\":[";
 for(int i=0;i<4;i++){if(i)s+=",";s+="{\"name\":"+jsQuote(slotNames[i])+",\"zones\":"+String(slotZones[i])+"}";}s+="]}";web.send(200,"application/json",s);
}
static void routeLibrary(){
 String o="[";bool sep=false;if(fsOK){File root=LittleFS.open("/");for(File f=root.openNextFile();f;f=root.openNextFile()){String n=f.name();if(n.startsWith("/"))n.remove(0,1);if(!f.isDirectory()&&n.endsWith(".fsmp")){n.remove(n.length()-5);if(goodName(n)){if(sep)o+=",";sep=true;o+="{\"name\":"+jsQuote(n)+",\"size\":"+String(f.size())+"}";}}}}o+="]";web.send(200,"application/json",o);
}
static void recvUpload(){
 HTTPUpload&u=web.upload();
 if(u.status==UPLOAD_FILE_START){uploadError="";uploadBytes=0;uploading=false;uploadPath="";
 if(!fsOK||runningJob()){uploadError="Storage unavailable / transfer in progress";return;}
 String n=web.arg("name");if(!goodName(n)){uploadError="Invalid filename";return;}uploadPath=filePath(n);
 if(LittleFS.exists(uploadPath)){uploadError="File already exists; choose another name";return;}
 LittleFS.remove(TMP);incoming=LittleFS.open(TMP,"w");if(!incoming){uploadError="Cannot create file";return;}uploading=true;}
 else if(u.status==UPLOAD_FILE_WRITE&&uploading){if(uploadBytes+u.currentSize>wire::MAX_SLOT||incoming.write(u.buf,u.currentSize)!=u.currentSize){uploadError="File too large or storage full";incoming.close();LittleFS.remove(TMP);uploading=false;}else uploadBytes+=u.currentSize;}
 else if(u.status==UPLOAD_FILE_END&&uploading){incoming.close();uploading=false;if(!validFile(TMP)||!LittleFS.rename(TMP,uploadPath)){uploadError="Invalid FSMP format or storage error";LittleFS.remove(TMP);}}
 else if(u.status==UPLOAD_FILE_ABORTED){if(incoming)incoming.close();if(fsOK)LittleFS.remove(TMP);uploading=false;uploadError="Upload aborted";}
}
static void routeLoad(){
 if(runningJob()||waiting||txPending||!compatible||!ready||!fsOK){web.send(409,"text/plain","Device busy or disconnected");return;}
 String n=web.arg("name"),sl=web.arg("slot");if(!goodName(n)||sl.length()!=1||sl[0]<'1'||sl[0]>'4'||web.arg("confirm")!="yes"){web.send(400,"text/plain","File, target slot and confirmation required");return;}
 String p=filePath(n);if(!validFile(p,jobHeader)){web.send(400,"text/plain","File corrupted");return;}
 jobFile=LittleFS.open(p,"r");if(!jobFile){web.send(404,"text/plain","File missing");return;}
 targetSlot=sl[0]-'1';doneBytes=0;totalBytes=wire::rd32(jobHeader+16);if(!totalBytes){jobFile.close();web.send(400,"text/plain","Empty sample");return;}overwritten=false;retries=0;retryAt=millis();stage=PRECHECK;jobMessage="Checking FM-1 ...";web.send(202,"text/plain","Transfer started");
}
void setup(){
 Serial.begin(115200);

 Preferences prefs; bool prefsOK=prefs.begin("sloop-link",false);
 bool initialized=prefsOK&&prefs.getBool("fs-init",false);
 fsOK=LittleFS.begin(false);
 if(!fsOK&&prefsOK&&!initialized)fsOK=LittleFS.begin(true); // format a new board only
 if(fsOK){if(prefsOK&&!initialized)prefs.putBool("fs-init",true);LittleFS.remove(TMP);}
 const uint32_t mac=uint32_t(ESP.getEfuseMac());char ssid[32],pw[24];String password=prefsOK?prefs.getString("wifi-key",""):"";
 if(password.length()<8){snprintf(pw,sizeof pw,"FM1-%08lX%04lX",(unsigned long)esp_random(),(unsigned long)(esp_random()&65535));password=pw;if(prefsOK)prefs.putString("wifi-key",password);}
 if(prefsOK)prefs.end();
 snprintf(ssid,sizeof ssid,"SLOOP-FM1-%04lX",(unsigned long)(mac&0xffff));
 WiFi.mode(WIFI_AP);WiFi.softAP(ssid,password.c_str());Serial.printf("Wi-Fi: %s\nPassword: %s\nIP: 192.168.4.1\n",ssid,password.c_str());
 // Native USB host and UART (COM) are independent.
 usb_host_config_t h{};h.intr_flags=ESP_INTR_FLAG_LEVEL1;
 if(usb_host_install(&h)==ESP_OK){usb_host_client_config_t c{};c.is_synchronous=false;c.max_num_event_msg=8;c.async.client_event_callback=eventCb;
 if(usb_host_client_register(&c,&client)==ESP_OK){hostOK=true;xTaskCreate(daemon,"usb-daemon",4096,nullptr,10,nullptr);}}
 if(!hostOK)linkText="USB host could not start";
 web.on("/",HTTP_GET,[]{web.send_P(200,"text/html; charset=utf-8",PAGE);});
 web.on("/status",HTTP_GET,routeStatus);web.on("/library",HTTP_GET,routeLibrary);
 web.on("/upload",HTTP_POST,[]{web.send(uploadError.length()?400:200,"text/plain",uploadError.length()?uploadError:"Saved");},recvUpload);
 web.on("/load",HTTP_POST,routeLoad);
 web.on("/download",HTTP_GET,[]{String n=web.arg("name");if(!fsOK||!goodName(n)){web.send(400,"text/plain","Invalid");return;}File f=LittleFS.open(filePath(n),"r");if(!f){web.send(404,"text/plain","File missing");return;}web.sendHeader("Content-Disposition","attachment; filename="+n+".fsmp");web.streamFile(f,"application/octet-stream");});
 web.onNotFound([]{web.send(404,"text/plain","Not found");});web.begin();
}
void loop(){usbLoop();web.handleClient();usbLoop();delay(1);}
