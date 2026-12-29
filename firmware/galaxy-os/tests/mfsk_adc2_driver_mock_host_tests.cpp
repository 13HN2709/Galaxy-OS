// Exercises actual adapter control flow against TEST-ONLY SDK call doubles.
// No physical ADC, ESP32 target compile, real-time scheduling or RF claim.
// g++ -std=c++17 -DCONFIG_IDF_TARGET_ESP32S3=1 -I .../tests/mfsk_adc_mock .../tests/mfsk_adc2_driver_mock_host_tests.cpp .../src/digital/mfsk/MfskAdc2OneShot.cpp
#include "../src/digital/mfsk/MfskAdc2OneShot.h"
#include "mfsk_adc_mock/esp_adc/adc_oneshot.h"
#include <cassert>
#include <cstdio>
using namespace mfsk;
int main(){
    auto& s=mock_adc::s;
    Adc2OneShot adc;
    assert(!adc.openAfterExclusiveQuiescence(false,true)&&!adc.openAfterExclusiveQuiescence(true,false));
    assert(!s.maps&&!s.opens&&!s.reads);
    s.mapError=ESP_ERR_INVALID_ARG;
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&!s.opens);
    s.mapError=ESP_OK;s.mapUnit=ADC_UNIT_1;
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&!s.opens);
    s.mapUnit=ADC_UNIT_2;s.openError=ESP_ERR_NOT_FOUND;
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&!adc.ownsUnit()&&!s.closes);
    s.openError=ESP_OK;s.configError=ESP_ERR_INVALID_ARG;
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&!adc.ownsUnit()&&s.closes==1);
    s.closeError=ESP_ERR_INVALID_STATE;
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&adc.ownsUnit()&&!adc.ready());
    assert(!adc.openAfterExclusiveQuiescence(true,true)&&adc.read().status==AdcReadStatus::Fault&&!s.reads);
    s.closeError=ESP_OK;assert(adc.closeQuiescent()&&!adc.ownsUnit());
    s.configError=ESP_OK;
    assert(adc.openAfterExclusiveQuiescence(true,true)&&adc.ready()&&s.acquired);
    assert(!adc.openAfterExclusiveQuiescence(true,true));
    s.raw=0;auto o=adc.read();assert(o.status==AdcReadStatus::Observed&&o.pcm==-2048&&o.finishedUs-o.startedUs==3);
    s.raw=4095;o=adc.read();assert(o.status==AdcReadStatus::Observed&&o.pcm==2047);
    s.raw=2048;o=adc.read();assert(o.status==AdcReadStatus::Observed&&o.pcm==0);
    s.raw=-1;o=adc.read();assert(o.status==AdcReadStatus::Fault);
    s.raw=4096;o=adc.read();assert(o.status==AdcReadStatus::Fault);
    s.raw=32767;s.readError=ESP_ERR_TIMEOUT;o=adc.read();
    assert(o.status==AdcReadStatus::Timeout&&o.pcm==0);
    s.readError=ESP_ERR_INVALID_STATE;assert(adc.read().status==AdcReadStatus::Fault);
    s.closeError=ESP_ERR_INVALID_STATE;assert(!adc.closeQuiescent()&&adc.ownsUnit()&&!adc.ready());
    const auto reads=s.reads;assert(adc.read().status==AdcReadStatus::Fault&&s.reads==reads);
    s.closeError=ESP_OK;assert(adc.closeQuiescent()&&adc.closeQuiescent()&&!adc.ownsUnit());
    s.readError=ESP_OK;s.raw=2048;
    RxRuntime rx;Adc2Producer producer;
    const auto epoch=rx.start(Mode::Mfsk16,1500,20,1000,true);
    assert(epoch&&!producer.openAfterExclusiveQuiescence(true,true,0));
    assert(!producer.openAfterExclusiveQuiescence(true,true,epoch,{100,100}));
    assert(producer.openAfterExclusiveQuiescence(true,true,epoch)&&producer.ready());
    const auto firstReads=s.reads;assert(producer.pump(rx,epoch+1)==CaptureStep::Inactive&&s.reads==firstReads);
    for(unsigned i=0;i<24;++i){s.clock=producer.nextDeadlineUs();assert(producer.pump(rx,epoch)==CaptureStep::Observed);}
    assert(rx.processOne(epoch));
    RxSnapshot snap;assert(rx.snapshot(epoch,snap)&&snap.hasBlock&&!snap.text[0]);
    s.clock=producer.nextDeadlineUs();s.readError=ESP_ERR_TIMEOUT;
    assert(producer.pump(rx,epoch)==CaptureStep::Missing);
    s.readError=ESP_ERR_INVALID_STATE;s.clock=producer.nextDeadlineUs();
    assert(producer.pump(rx,epoch)==CaptureStep::Fault&&!producer.ready()&&producer.ownsUnit());
    const auto lastReads=s.reads;assert(producer.pump(rx,epoch)==CaptureStep::Inactive&&s.reads==lastReads);
    producer.stopQuiescent();assert(producer.closeQuiescent()&&!producer.ownsUnit());
    assert(rx.requestStop(epoch)&&rx.finishStop(epoch)&&!s.badArgument&&!s.acquired);
    std::printf("MFSK ADC2 driver mock: %u maps, %u opens, %u configurations, %u reads, %u closes; failure/lifecycle paths passed\n",
                s.maps,s.opens,s.configs,s.reads,s.closes);
}
