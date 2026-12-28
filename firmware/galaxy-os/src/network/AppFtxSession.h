#pragma once
#include <stdint.h>

// Main task request/result state, not the decoder engine or slot lifecycle.
class AppFtxSession {
public:
  enum class Stage:uint8_t{Idle,Queued,Active,Failed};
  static constexpr uint32_t kTimeoutMs=8000;
  bool queue(uint32_t hz,bool fft,uint32_t now,bool ft4=false,bool js8=false,uint8_t psk=0,uint8_t olivia=0,bool aprs=false,bool wspr=false,uint8_t legacyText=0){
    if(legacyText>7||((legacyText==5||legacyText==6)&&!sstvHz(hz))||(legacyText==7&&!faxHz(hz))||(legacyText==3&&!navtexHz(hz))||(legacyText&&(ft4||js8||psk||olivia||aprs||wspr||fft))||(wspr&&(ft4||js8||psk||olivia||aprs||fft))||(aprs&&(ft4||js8||psk||olivia||fft))||olivia>2||(olivia&&(ft4||js8||psk||fft))||busy()||(legacyText!=3&&(hz<1800000||hz>30000000))||((ft4||js8||psk)&&fft)||(ft4&&js8)||(psk&&(ft4||js8||(psk!=31&&psk!=63&&psk!=125))))return false;
    hz_=hz;fft_=fft;ft4_=ft4;js8_=js8;psk_=psk;olivia_=olivia;aprs_=aprs;wspr_=wspr;legacyText_=legacyText;queuedAt_=now;stage_=Stage::Queued;stop_=false;reason_="";return true;
  }
  static bool navtexHz(uint32_t hz){return hz==489000||hz==517000||hz==4209000;}
  static bool sstvHz(uint32_t hz){return hz==3735000||hz==3845000||hz==7165000||hz==7171000||hz==14230000||hz==21340000||hz==28680000;}
  static uint8_t sstvWireMode(uint32_t hz){return sstvHz(hz)?(hz<10000000?1:2):255;}
  static bool faxHz(uint32_t hz){return hz==3620600||hz==4197850||hz==5855600||hz==7393100||hz==7431600||hz==7793100||hz==7878100||hz==8410600||hz==8680100||hz==9163100||hz==9980600||hz==11028100||hz==12627350||hz==12784100||hz==13918100||hz==13986600;}
  bool fax()const{return legacyText_==7;}
  bool sstv()const{return legacyText_==5||legacyText_==6;}
  bool queued()const{return stage_==Stage::Queued;}
  bool active()const{return stage_==Stage::Active;}
  bool busy()const{return queued()||active();}
  bool stopWanted()const{return stop_;}
  bool timedOut(uint32_t now)const{return queued()&&now-queuedAt_>=kTimeoutMs;}
  bool fft()const{return fft_;}
  bool ft4()const{return ft4_;}
  bool js8()const{return js8_;}
  uint8_t psk()const{return psk_;}
  uint8_t olivia()const{return olivia_;}
  bool aprs()const{return aprs_;}
  bool wspr()const{return wspr_;}
  uint8_t legacyText()const{return legacyText_;}
  const char* modeName()const{return legacyText_==1?"CW":legacyText_==2?"RTTY":legacyText_==3?"NAVTEX":legacyText_==4?"FELDHELL":legacyText_==5?"SSTV":legacyText_==6?"SSTV_M1":legacyText_==7?"WEFAX":wspr_?"WSPR":aprs_?"HFAPRS":olivia_==1?"OLIVIA":olivia_==2?"CONTESTIA":psk_==31?"PSK31":psk_==63?"PSK63":psk_==125?"PSK125":js8_?"JS8":ft4_?"FT4":"FT8";}
  uint32_t hz()const{return hz_;}
  const char* reason()const{return reason_;}
  bool offline()const{return offline_;}
  const char* state()const{return queued()?"queued":active()?"active":stage_==Stage::Failed?"failed":"idle";}
  void requestStop(){if(busy()){stop_=true;cancelVolume();}}
  void started(bool offline){if(queued()&&!stop_){stage_=Stage::Active;offline_=offline;}}
  void failed(const char* reason){cancelVolume();stage_=Stage::Failed;reason_=reason;stop_=false;}
  void ended(){cancelVolume();stage_=Stage::Idle;reason_="";stop_=false;offline_=false;}
  bool queueVolume(uint32_t value){
    if(!active()||stop_||volumePending()||value>63)return false;
    if(++volumeRequest_==0)++volumeRequest_;
    volume_=static_cast<uint8_t>(value);volumeResult_=0;return true;
  }
  bool volumePending()const{return volumeRequest_!=volumeCompleted_;}
  uint8_t requestedVolume()const{return volume_;}
  uint32_t volumeRequestId()const{return volumeRequest_;}
  uint32_t volumeCompletedId()const{return volumeCompleted_;}
  int volumeResult()const{return volumeResult_;}
  void completeVolume(bool ok){if(volumePending()){volumeResult_=ok?1:-1;volumeCompleted_=volumeRequest_;}}
  void cancelVolume(){completeVolume(false);}
private:
  Stage stage_=Stage::Idle;
  uint32_t hz_=0,queuedAt_=0;
  bool fft_=false,ft4_=false,js8_=false,aprs_=false,wspr_=false,stop_=false,offline_=false;
  const char* reason_="";
  uint32_t volumeRequest_=0,volumeCompleted_=0;
  uint8_t volume_=0,psk_=0,olivia_=0,legacyText_=0;
  int volumeResult_=0;
};
