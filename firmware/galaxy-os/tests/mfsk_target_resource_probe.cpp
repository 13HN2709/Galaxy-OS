// Standalone target object probe, not a flashable firmware or device test.
#include "../src/digital/mfsk/MfskPcmQueue.h"
mfsk::TextSession session;
mfsk::PcmQueue pcmQueue;
mfsk::PcmContinuity continuity(1000);
extern "C" bool probeConfigure(unsigned mode,float center) { return session.configure(static_cast<mfsk::Mode>(mode),center,4000); }
extern "C" bool probePush(const int16_t* p,size_t n,int64_t stamp,bool gap) { return pcmQueue.tryPush(p,n,stamp,gap); }
extern "C" bool probeConsume() { return mfsk::processOnePcmBlock(pcmQueue,continuity,session); }
extern "C" void probeStop() { session.stop(); }
extern "C" bool probeResume() { return session.resumePicture(); }
extern "C" const char* probeText() { return session.output().text(); }
