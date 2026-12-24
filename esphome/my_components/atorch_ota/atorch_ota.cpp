#include "atorch_ota.h"
#include <Arduino.h>
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include "esphome/core/util.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace esphome::atorch_ota {
static constexpr uint32_t ACK_LIMIT_MS=12000;
static constexpr uint32_t RESEND_MS=1500;
static constexpr unsigned RESEND_MAX=5;
// 0B ACK loss is ambiguous. Replaying accepted data advances the loader twice.
static const char *const OTA_TAG="atorch_ota";
static bool pending() {return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS;}
static void be32(uint8_t *p, unsigned x) {for(int i=3;i>=0;--i){p[i]=x; x>>=8;}}
// lt_heap_get_max_alloc() is a weak stub on BK72xx and always returns 0, so the
// 4096-byte block is really allocated and released. The message shows free bytes.
static const char *low_ram(){
  static char msg[48];
  unsigned free_now=lt_heap_get_free();
  void *block=malloc(4096);
  bool ok=block!=nullptr;
  free(block);
  if(free_now>=16384 && ok)return nullptr;
  snprintf(msg,sizeof msg,"Insufficient RAM: free %u, 4K block %s",free_now,ok?"ok":"no");
  return msg;
}
void AtorchOTA::setup(){state_->publish_state("Idle");result_->publish_state("No transfer since boot");progress(0);}
void AtorchOTA::progress(unsigned n){
  if(int(n)!=progress_){progress_=n;pct_->publish_state(float(n));}
}
void AtorchOTA::step(Phase p,const char *s){
  phase_=p;since_=millis();if(s)state_->publish_state(s);
}
void AtorchOTA::done(const char *s){
  const unsigned pending_block=phase_==ACK ? ack_+1 : 0;
  ESP_LOGI(OTA_TAG,"Stop resend: this_block=%u total=%u",retries_,resent_total_);
  ESP_LOGI(OTA_TAG,"Stop: %s | phase=%u ack=%u/%u pending=%u elapsed=%lu ms rx=%u",
           s,unsigned(phase_),ack_,COUNT,pending_block,(unsigned long)(millis()-since_),rxlen_);
  ESP_LOGI(OTA_TAG,"Stop UART: tx=%02x tx_age_ms=%lu bytes_since_tx=%u total=%u frames=%u last_cmd=%02x last_rx_age_ms=%lu pos=%u buffered=%u",
    last_tx_,(unsigned long)(millis()-tx_at_),after_tx_,uart_count_,frames_,last_cmd_,
    (unsigned long)(uart_count_?millis()-rx_at_:0),pos_,have_);
  sock_.reset();result_->publish_state(s);step(locked_?RELEASE:IDLE,s);
  if(!locked_)fast_.stop();
}
void AtorchOTA::begin(const char *meta){
  if(active())return;
  // Trusted HA state via encrypted native API, snapshotted once before HTTP.
  if(!meta || *meta!='v')return done("No release in HA");
  const char *p=meta+1;
  for(unsigned i=0;i<3;++i){
    const char *q=p;
    while(*p>='0' && *p<='9')++p;
    if(p==q || p-q>4 || (p-q>1 && *q=='0') || *p!=(i==2?'|':'.'))return done("Invalid version");
    ++p;
  }
  if(strlen(p)!=64 || strspn(p,"0123456789abcdef")!=64)return done("Invalid digest");
  memcpy(hash_,p,65);
  snprintf(path_,sizeof path_,"/local/atorch/atorch_s1bw_%.*s_ota.bin",int(p-meta-1),meta);
  if(const char *err=low_ram())return done(err);
  uart_count_=after_tx_=frames_=last_cmd_=last_tx_=0;retries_=resent_total_=0;rx_at_=tx_at_=millis();
  ack_=rxlen_=0;off_=mode_off_=final_=false;hello_=0;progress(0);fast_.start();open_file(false);
}
void AtorchOTA::open_file(bool second){
  second_=second;pos_=have_=sent_=total_headers_=0;length_=false;first_line_=true;
  digest_.init();
  req_len_=snprintf(line_,sizeof line_,
      "GET %s HTTP/1.1\r\nHost: %s:8123\r\nConnection: close\r\nAccept-Encoding: identity\r\n\r\n",path_,host_);
  sockaddr_storage addr{};
  auto *sa=reinterpret_cast<sockaddr *>(&addr);
  auto len=socket::set_sockaddr(sa,sizeof(addr),host_,8123);
  sock_=socket::socket(AF_INET,SOCK_STREAM,0);
  if(!len || req_len_>=sizeof line_ || !sock_ || sock_->setblocking(false)!=0)return done("Socket error");
  int ret=sock_->connect(sa,len);
  if(ret && !pending())return done("HA connection failed");
  step(ret?CONNECTING:REQUEST,second?"Opening file again":"Checking file SHA-256");
  last_=millis();
}
bool AtorchOTA::header(){
  line_[line_len_]=0; line_len_=0;
  if(first_line_){
    first_line_=false;
    return !strncmp(line_,"HTTP/1.1 200 ",13) || !strncmp(line_,"HTTP/1.0 200 ",13);
  }
  if(!line_[0]){
    if(!length_)return false;
    step(BODY,second_?"Transferring":"Checking file SHA-256");
    return true;
  }
  char *v=strchr(line_,':');if(!v)return false;
  *v++=0;while(*v==' '||*v=='\t')++v;
  if(!strcasecmp(line_,"Content-Length")){
    if(length_ || strcmp(v,"528384"))return false;
    length_=true;
  }
  if(!strcasecmp(line_,"Transfer-Encoding"))return false;
  if(!strcasecmp(line_,"Content-Encoding") && strcasecmp(v,"identity"))return false;
  return true;
}
void AtorchOTA::http(){
  if(millis()-last_>10000)return done("HTTP timeout - stopped");
  if(phase_==CONNECTING){
    sockaddr_storage addr{};socklen_t len=sizeof addr;
    if(sock_->getpeername(reinterpret_cast<sockaddr *>(&addr),&len)!=0)return;
    step(REQUEST);
  }
  if(phase_==REQUEST){
    auto n=sock_->write(line_+sent_,req_len_-sent_);
    if(n<0 && pending())return;
    if(n<=0)return done("HTTP request failed");
    sent_+=n;if(sent_!=req_len_)return;
    line_len_=0;step(HEADERS);
  }
  // Never read more payload than fits in the pending frame. TCP may split a block.
  if(phase_==HEADERS){
    for(unsigned i=0;i<96 && phase_==HEADERS;i++){
      char c;auto n=sock_->read(&c,1);
      if(n<0 && pending())return;
      if(n!=1 || !c || ++total_headers_>4096)return done("Invalid HTTP response");
      last_=millis();
      if(c=='\n'){if(!header())return done("Need HTTP 200 and 528384 bytes");}
      else if(c!='\r'){if(line_len_>=sizeof(line_)-1)return done("HTTP header too long");line_[line_len_++]=c;}
    }
    if(phase_!=BODY)return;
  }
  auto n=sock_->read(tx_+10+have_,BLOCK-have_);
  if(n<0 && pending())return;
  if(n<=0 || unsigned(n)>BLOCK-have_)return done("Short file or network error");
  last_=millis();have_+=n;
  if(have_!=BLOCK)return;
  if(pos_>=SIZE || (second_ && pos_!=ack_*BLOCK))return done("Block sequence error");
  const uint8_t head[]={0xdc,0xee,0xbf,0x1d,0x30,0x2e,0x30,0x31,0xf0,0x31,0xac,0x67,0xc5,0xad,0xff,0x68,0x41,0x43,0x36,0x33,0x32,0x4e};
  if(!pos_ && memcmp(tx_+10,head,sizeof head)!=0)return done("Wrong S1BW header");
  digest_.add(tx_+10,BLOCK);have_=0;
  if(second_){
    be32(tx_+6,pos_);pos_+=BLOCK;
    step(ACK);send(0x0B,tx_+6,4+BLOCK);
    return;
  }
  pos_+=BLOCK;
  if(pos_!=SIZE)return;
  sock_.reset();digest_.calculate();
  if(!digest_.equals_hex(hash_))return done("Preflight SHA-256 mismatch");
  // Detach both UART clients. Their timers can still run but cannot reach the MCU.
  tuya_->set_uart_parent(&silent_);screen_->set_uart_parent(&silent_);
  locked_=true;rxlen_=0;step(DRAIN,"Identifying MCU");
}
void AtorchOTA::send(uint8_t cmd,const uint8_t *payload,unsigned n){
  last_tx_=cmd;after_tx_=0;tx_at_=millis();
  tx_[0]=0x55;tx_[1]=0xAA;tx_[2]=0;tx_[3]=cmd;tx_[4]=n>>8;tx_[5]=n;
  if(n && payload!=tx_+6)memcpy(tx_+6,payload,n);
  uint8_t sum=0;for(unsigned i=0;i<6+n;i++)sum+=tx_[i];
  tx_[6+n]=sum;tx_len_=7+n;retries_=0;bus_->write_array(tx_,7+n);
}
void AtorchOTA::erase(){
  if(const char *err=low_ram())return done(err);
  uint8_t size[4];be32(size,SIZE);step(ERASE,"Erasing - wait");send(10,size,4);
}
void AtorchOTA::finish(){
  if(final_ || !second_ || ack_!=COUNT || pos_!=SIZE || have_!=0)return done("Incomplete transfer");
  sock_.reset();digest_.calculate();
  if(!digest_.equals_hex(hash_))return done("Second SHA-256 mismatch - restart from beginning");
  final_=true;uint8_t size[4];be32(size,SIZE);
  step(FINAL_WAIT,"Transferred - waiting for app");send(11,size,4);
}
void AtorchOTA::frame(uint8_t cmd,uint8_t *p,unsigned n){
  if(phase_==ACK){
    if(cmd!=11 || n!=0 || ack_>=COUNT || pos_!=(ack_+1)*BLOCK)return done("Unexpected block reply - start again");
    const unsigned long dt=millis()-since_;
    ++ack_;
    if(ack_==1 || ack_%64==0 || ack_==COUNT || dt>=250)
      ESP_LOGI(OTA_TAG,"ACK %u/%u in %lu ms",ack_,COUNT,dt);
    else
      ESP_LOGV(OTA_TAG,"ACK %u/%u in %lu ms",ack_,COUNT,dt);
    progress(ack_*100/COUNT);
    if(retries_)ESP_LOGW(OTA_TAG,"Block %u accepted after %u resend(s)",ack_,retries_);
    if(ack_==COUNT)return finish();
    last_=millis();step(BODY);return;
  }
  if(phase_==ERASE){
    if(cmd!=10 || n!=1 || p[0]!=0)return done("Unexpected erase reply - start again");
    open_file(true);return;
  }
  if(phase_==FINAL_WAIT)return; // terminal ACK is optional
  if((phase_==OFF_QUERY || phase_==OFF_WAIT) && cmd==7){
    for(unsigned i=0;i<n;){
      if(i+4>n)return done("Short relay response");
      unsigned l=p[i+2]*256u+p[i+3];if(i+4+l>n)return done("Bad relay response");
      if(l==1 && p[i]==1 && p[i+1]==1)off_=p[i+4]==0;
      if(l==1 && p[i]==131 && p[i+1]==4)mode_off_=p[i+4]==1;
      if(l==1 && p[i]==112 && p[i+1]==4)controlled_=p[i+4]==0;
      if(l==4 && p[i]==9 && p[i+1]==2)no_timer_=(p[i+4]|p[i+5]|p[i+6]|p[i+7])==0;
      i+=4+l;
    }
    return;
  }
  if(phase_==IDENTIFY || phase_==LOADER || phase_==CHECK){
    if(cmd!=1 || n<10 || n>240)return;
    p[n]=0;
    const char *s=reinterpret_cast<const char *>(p);
    if(!strstr(s,"\"p\":\"pl28o0wkaopyft8u\""))return;
    bool app=strstr(s,"\"v\":\"1.0.8\"")!=nullptr;
    bool loader=strstr(s,"\"v\":\"1.0.0\"")!=nullptr;
    if(app==loader)return;
    if(phase_==CHECK)return done(app?"OK - transferred, app started":"Incomplete - loader active, start again");
    if(loader){erase();return;}
    if(phase_==LOADER)return;
    // DP1 is optional on query. A positive ON report vetoes the transfer.
    off_=true;
    const uint8_t stop[]={131,4,0,1,1};
    step(OFF_WAIT,"Turning relay off");send(6,stop,sizeof stop);return;
  }
  if(second_ && (phase_==BODY || phase_==HEADERS || phase_==REQUEST || phase_==CONNECTING))
    done("Unsolicited reply - start again");
}
void AtorchOTA::receive(){
  uint8_t x;
  for(int j=0;j<768 && bus_->available();++j){
    if(!bus_->read_byte(&x))return;
    ++uart_count_;++after_tx_;rx_at_=millis();
    if(phase_==DRAIN || phase_==RELEASE || phase_==REBOOT_WAIT || phase_==FINAL_WAIT){rxlen_=0;continue;}
    bool strict=phase_==ACK || phase_==ERASE || (second_ && phase_<=BODY);
    if((rxlen_==0 && x!=0x55)||(rxlen_==1 && x!=0xaa)||(rxlen_==2 && x!=3)){
      rxlen_=0;if(strict)return done("Unexpected UART bytes");continue;
    }
    rx_[rxlen_++]=x;if(rxlen_<6)continue;
    unsigned n=rx_[4]*256u+rx_[5];
    if(n>708){rxlen_=0;if(strict)return done("Bad UART length");continue;}
    if(rxlen_!=n+7)continue;
    uint8_t sum=0;for(unsigned i=0;i<n+6;i++)sum+=rx_[i];
    rxlen_=0;
    if(x!=sum){if(strict)return done("Bad UART checksum");continue;}
    ++frames_;last_cmd_=rx_[3];
    frame(rx_[3],rx_+6,n);
    if(phase_==RELEASE)return;
  }
}
// After the MCU alone restarts, the ESPHome tuya component does not repeat an unchanged
// Wi-Fi state: no Wi-Fi icon, no clock, and its own start-up never finishes. Tell the MCU
// ourselves for 30 s (tuya notices the restart at its next heartbeat, within 15 s).
void AtorchOTA::hello(){
  uint32_t now=millis();
  if(!hello_ || now-hello_at_<2000)return;
  hello_at_=now;--hello_;
  tx_[6]=remote_is_connected()?4:3;send(3,tx_+6,1);
}
void AtorchOTA::loop(){
  if(phase_==IDLE){hello();return;}
  if(locked_)receive();
  uint32_t now=millis(),age=now-since_;
  switch(phase_){
    case CONNECTING:case REQUEST:case HEADERS:case BODY:
      if(locked_ && rxlen_)return done("Unexpected UART data");
      http();break;
    case DRAIN:if(age>=400){step(IDENTIFY);probe_=now;send(1);}break;
    case OFF_WAIT:if(age>=800){mode_off_=controlled_=no_timer_=false;step(OFF_QUERY,"Confirming OFF mode");send(8);}break;
    case OFF_QUERY:
      if(off_ && mode_off_ && controlled_ && no_timer_ && !rxlen_ && age>=500){
        uint8_t size[4];be32(size,SIZE);step(REBOOT_WAIT,"Entering loader");send(10,size,4);
      }else if(age>5000)done("Need OFF, Controlled and timer 0");
      break;
    case REBOOT_WAIT:if(age>=1600){step(LOADER);probe_=now;send(1);}break;
    case ERASE:if(age>90000)done("Erase timeout - start again");break;
    case ACK:
      if(age>ACK_LIMIT_MS){done("ACK timeout - start again");break;}
      if(retries_<RESEND_MAX && after_tx_==0 && rxlen_==0 && tx_len_==7+4+BLOCK && now-tx_at_>=RESEND_MS){
        ++retries_;++resent_total_;tx_at_=now;
        ESP_LOGW(OTA_TAG,"No reply to block %u in %u ms - sending it again (%u/%u)",ack_+1,(unsigned)RESEND_MS,retries_,RESEND_MAX);
        bus_->write_array(tx_,tx_len_);
      }
      break;
    case FINAL_WAIT:if(age>=6500){step(CHECK,"Checking app version");probe_=now;send(1);}break;
    case IDENTIFY:case LOADER:case CHECK:
      if(age>18000)return done(phase_==CHECK?"No app reply - power on holding +":"No MCU version - power on holding +");
      if(now-probe_>=1500){probe_=now;rxlen_=0;send(1);}
      break;
    case RELEASE:
      if(age>=2500){
        tuya_->set_uart_parent(bus_);screen_->set_uart_parent(bus_);
        locked_=false;fast_.stop();step(IDLE);
        hello_=15;hello_at_=now-2000;
      }
      break;
    default:break;
  }
}
}
