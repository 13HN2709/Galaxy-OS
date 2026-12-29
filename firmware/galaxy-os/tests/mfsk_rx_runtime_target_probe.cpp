// Standalone target object probe, not flashable firmware or device test.
#include "../src/digital/mfsk/MfskRxRuntime.h"
mfsk::RxRuntime runtime;
mfsk::RxSnapshot snapshot;
extern "C" uint32_t probeStart(unsigned mode,float center,unsigned sampleUs,unsigned blockUs) { return runtime.start(static_cast<mfsk::Mode>(mode),center,sampleUs,blockUs); }
extern "C" unsigned probeSample(uint32_t epoch,int16_t sample,uint64_t seq,int64_t time,bool gap) { return unsigned(runtime.submit(epoch,sample,seq,time,gap)); }
extern "C" bool probeProcess(uint32_t epoch) { return runtime.processOne(epoch); }
extern "C" bool probeSnapshot(uint32_t epoch) { return runtime.snapshot(epoch,snapshot); }
extern "C" bool probeRequestStop(uint32_t epoch) { return runtime.requestStop(epoch); }
extern "C" bool probeFinishStop(uint32_t epoch) { return runtime.finishStop(epoch); }
