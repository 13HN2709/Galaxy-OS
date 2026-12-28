#include "../src/network/AppViewSession.h"
#include "../src/network/AppFtxSession.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main(){
    const char* a="0123456789abcdef0123456789abcdef";
    const char* b="fedcba9876543210fedcba9876543210";
    AppViewSession lease;
    assert(!lease.start(a,false,100));
    assert(!lease.start("short",true,100));
    assert(lease.start(a,true,100));
    assert(lease.owns(a,100)&&!lease.fft(100));
    assert(!lease.start(b,true,200)&&!lease.touch(b,true,200));
    assert(lease.touch(a,true,300)&&lease.fft(300));
    assert(lease.active(12299)&&!lease.active(12300));
    lease.tick(true,12300);
    assert(!lease.touch(a,true,12301));
    assert(lease.start(b,true,12302));
    lease.stop(a,12303);
    assert(lease.owns(b,12303));
    lease.tick(false,12304);
    assert(!lease.active(12304));
    assert(lease.start(a,true,UINT32_MAX-100));
    assert(lease.active(100));
    lease.stop(a,100);
    assert(!lease.active(100));
    AppWaterfallExport out;
    out.observe(true,95400000,0,50,100);
    const auto epoch=out.epoch();
    out.observe(true,95400000,0,56,300);
    assert(out.rows(95400000,0,56,64,300)==0);
    out.observe(true,95400000,0,58,330);
    assert(out.rows(95400000,0,58,64,330)==2);
    out.observe(true,95400000,0,100,800);
    assert(out.rows(95400000,0,100,64,800)==24);
    assert(out.rows(95400000,0,100,4,800)==4);
    assert(out.rows(95500000,0,100,64,800)==0);
    assert(out.rows(95400000,0,100,64,1801)==0);
    out.observe(true,95500000,0,101,900);
    assert(out.epoch()!=epoch&&out.rows(95500000,0,101,64,900)==0);
    out.observe(false,0,0,0,901);
    assert(out.rows(95500000,0,101,64,902)==0);
    out.observe(true,95500000,0,1,1000);
    out.observe(true,95500000,0,9,1300);
    assert(out.rows(95500000,0,9,64,1300)==8);
    out.observe(true,95500000,0,2,1400);
    assert(out.rows(95500000,0,2,64,1400)==0);
    AppFtxSession ftx;
    assert(!ftx.queue(1000,false,1));
    assert(ftx.queue(7074000,true,100)&&ftx.queued());
    assert(!ftx.queue(14074000,false,200));
    assert(!ftx.timedOut(8099)&&ftx.timedOut(8100));
    ftx.failed("timeout");assert(!ftx.busy());
    assert(ftx.queue(7074000,false,8200));
    ftx.requestStop();ftx.started(true);assert(ftx.queued()&&ftx.stopWanted());
    ftx.ended();assert(!ftx.busy());
    assert(ftx.queue(7074000,false,8300));ftx.started(false);
    assert(ftx.active()&&!ftx.offline()&&!ftx.fft());
    assert(!ftx.queueVolume(64));assert(ftx.queueVolume(19)&&ftx.volumePending());
    const auto volumeId=ftx.volumeRequestId();
    assert(!ftx.queueVolume(20)&&ftx.requestedVolume()==19);
    ftx.completeVolume(true);assert(!ftx.volumePending()&&ftx.volumeCompletedId()==volumeId&&ftx.volumeResult()==1);
    assert(ftx.queueVolume(20));ftx.requestStop();assert(ftx.stopWanted()&&!ftx.volumePending()&&ftx.volumeResult()==-1);
    assert(!ftx.queueVolume(21));ftx.ended();assert(!ftx.active()&&!ftx.queueVolume(19));
    assert(!ftx.queue(7047500,true,8400,true));
    assert(ftx.queue(7047500,false,8400,true)&&ftx.ft4()&&!ftx.fft());
    assert(!ftx.queueVolume(19));ftx.started(false);
    assert(ftx.active()&&ftx.ft4()&&!ftx.offline()&&ftx.queueVolume(19));ftx.completeVolume(true);
    ftx.ended();assert(ftx.queue(7074000,true,8500)&&!ftx.ft4());ftx.ended();
    assert(!ftx.queue(7078000,true,8600,false,true));
    assert(!ftx.queue(7078000,false,8600,true,true));
    assert(ftx.queue(7078000,false,8600,false,true)&&ftx.js8()&&!ftx.ft4());
    ftx.started(true);assert(ftx.active()&&ftx.offline()&&ftx.queueVolume(21));
    ftx.requestStop();assert(ftx.stopWanted()&&!ftx.volumePending());ftx.ended();
    assert(ftx.queue(7074000,false,8700)&&!ftx.js8());ftx.ended();
    assert(!ftx.queue(14070000,true,8800,false,false,31));
    assert(!ftx.queue(14070000,false,8800,false,false,32));
    assert(!ftx.queue(14070000,false,8800,true,false,63));
    for(uint8_t mode: {31,63,125}){assert(ftx.queue(14070000,false,8800,false,false,mode));assert(ftx.psk()==mode&&!ftx.js8()&&!ftx.ft4());ftx.started(false);ftx.requestStop();ftx.ended();}
    assert(ftx.queue(7074000,false,8900)&&!ftx.psk());ftx.ended();
    assert(!ftx.queue(14071000,true,9000,false,false,0,1));
    assert(!ftx.queue(14071000,false,9000,false,false,31,1));
    assert(!ftx.queue(14071000,false,9000,false,false,0,3));
    for(uint8_t mode:{1,2}){assert(ftx.queue(14071000,false,9000,false,false,0,mode));assert(ftx.olivia()==mode&&!ftx.psk());ftx.started(false);ftx.requestStop();ftx.ended();}
    assert(ftx.queue(7074000,false,9100)&&!ftx.olivia());ftx.ended();
    assert(!ftx.queue(10147600,true,9200,false,false,0,0,true));
    assert(!ftx.queue(10147600,false,9200,false,false,0,1,true));
    assert(ftx.queue(10147600,false,9200,false,false,0,0,true)&&ftx.aprs());ftx.started(false);ftx.requestStop();ftx.ended();
    assert(ftx.queue(7074000,false,9300)&&!ftx.aprs());ftx.ended();
    assert(!ftx.queue(14095600,true,9400,false,false,0,0,false,true));
    assert(!ftx.queue(14095600,false,9400,false,false,0,0,true,true));
    assert(ftx.queue(14095600,false,9400,false,false,0,0,false,true)&&ftx.wspr());ftx.started(false);ftx.requestStop();ftx.ended();
    assert(ftx.queue(7074000,false,9500)&&!ftx.wspr());ftx.ended();
    assert(!ftx.queue(7030000,true,9600,false,false,0,0,false,false,1));
    assert(!ftx.queue(7030000,false,9600,false,false,0,0,false,true,1));
    assert(!ftx.queue(7030000,false,9600,false,false,0,0,false,false,3));
    for(uint8_t mode:{1,2}){assert(ftx.queue(7030000,false,9600,false,false,0,0,false,false,mode)&&ftx.legacyText()==mode);ftx.started(false);ftx.requestStop();ftx.ended();}
    for(uint32_t hz:{489000u,517000u,4209000u}){assert(ftx.queue(hz,false,9700,false,false,0,0,false,false,3));assert(ftx.legacyText()==3);ftx.started(false);ftx.requestStop();ftx.ended();}
    assert(!ftx.queue(490000,false,9700,false,false,0,0,false,false,3));
    assert(!ftx.queue(517000,false,9700));assert(!ftx.queue(517000,true,9700,false,false,0,0,false,false,3));
    assert(!ftx.queue(14072500,true,9700,false,false,0,0,false,false,4));
    assert(!ftx.queue(517000,false,9700,false,false,0,0,false,false,4));
    assert(ftx.queue(14072500,false,9700,false,false,0,0,false,false,4)&&ftx.legacyText()==4);ftx.started(false);ftx.requestStop();ftx.ended();
    assert(ftx.queue(7074000,false,9700)&&!ftx.legacyText());ftx.ended();
    assert(!ftx.queue(14074000,false,9700,false,false,0,0,false,false,5));
    for(uint8_t m:{5,6})for(uint32_t hz:{3735000u,3845000u,7165000u,7171000u,14230000u,21340000u,28680000u}){assert(!ftx.queue(hz,true,9700,false,false,0,0,false,false,m));assert(ftx.queue(hz,false,9700,false,false,0,0,false,false,m)&&ftx.sstv());assert(AppFtxSession::sstvWireMode(hz)==(hz<10000000?1:2));ftx.started(false);ftx.requestStop();ftx.ended();}
    assert(!ftx.queue(14074000,false,9700,false,false,0,0,false,false,7));
    for(uint32_t hz:{3620600u,4197850u,5855600u,7393100u,7431600u,7793100u,7878100u,8410600u,8680100u,9163100u,9980600u,11028100u,12627350u,12784100u,13918100u,13986600u}){assert(!ftx.queue(hz,true,9700,false,false,0,0,false,false,7));assert(ftx.queue(hz,false,9700,false,false,0,0,false,false,7)&&ftx.fax()&&!ftx.sstv());ftx.started(false);ftx.requestStop();ftx.ended();}
    std::puts("App presentation lease, remote FT8/FT4/JS8/PSK/Olivia/HF APRS/WSPR/CW/RTTY/NAVTEX/FELDHELL request and bounded FFT export verified");
}
