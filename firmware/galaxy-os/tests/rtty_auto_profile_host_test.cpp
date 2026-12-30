#include "../src/digital/rtty/RttyAutoProfile.h"
#include "../src/digital/rtty/RttyReceptionQuality.h"
#include "../src/digital/rtty/RttyDecoder.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include <array>

namespace {
constexpr double pi=3.14159265358979323846;
struct Reference {std::vector<uint8_t> marks;std::vector<int16_t> pcm;};
// Independent UART-style 5-bit data, LSB first; mark idle, space start, 1.5 mark stops.
// Varied bit patterns, not language scoring or decoder-derived output.
Reference reference(const rttyAuto::Profile& p,float offset){
  Reference result;double position=0,phase=0;
  auto append=[&](bool mark,double bits){
    position+=bits*6000.0/p.baud;
    const auto target=static_cast<size_t>(std::lround(position));
    const bool high=mark!=p.reverse;
    const double hz=2200.0+offset+(high?0.5:-0.5)*p.shift;
    while(result.pcm.size()<target){
      result.marks.push_back(high?1:0);
      result.pcm.push_back(static_cast<int16_t>(900*std::sin(phase)+2000));
      phase+=2*pi*hz/6000.0;if(phase>=2*pi)phase-=2*pi;
    }
  };
  append(true,8);
  uint32_t sequence=0x9E3779B9u;
  for(unsigned i=0;i<64;++i){
    sequence=sequence*1664525u+1013904223u;
    const uint8_t c=static_cast<uint8_t>((sequence>>24)&31u);
    append(false,1);for(unsigned bit=0;bit<5;++bit)append((c&(1u<<bit))!=0,1);
    append(true,1.5);
  }
  append(true,6);
  return result;
}
struct PairProbe {
  rtty::Decoder* decoder=nullptr;
  rttyAuto::FrameProbe normal,reverse;
  static void soft(void* ctx,float v){
    auto& p=*static_cast<PairProbe*>(ctx);const bool lock=p.decoder->locked();
    p.normal.push(v>0,lock);p.reverse.push(v<0,lock);
  }
};
rttyAuto::Decision classify(const std::vector<int16_t>& pcm){
  rttyAuto::Evidence scores[rttyAuto::kCount]{};
  for(size_t i=0;i<rttyAuto::kCount;i+=2){
    const auto profile=rttyAuto::kProfiles[i];
    rtty::Decoder d;PairProbe pair;pair.decoder=&d;
    const auto period=static_cast<int>(std::lround(6000.0/profile.baud));
    pair.normal.reset(static_cast<float>(period));pair.reverse.reset(static_cast<float>(period));
    d.configure(period,2125,400,static_cast<float>(2900-profile.shift),profile.shift);
    d.ctx=&pair;d.onSoft=PairProbe::soft;d.reset();
    float balances=0;unsigned observed=0;
    for(size_t at=0;at<pcm.size();at+=120){
      const size_t n=pcm.size()-at<120?pcm.size()-at:120;
      d.process(pcm.data()+at,n);
      if(d.locked()){balances+=d.toneBalance();++observed;}
    }
    scores[i]=pair.normal.evidence();scores[i+1]=pair.reverse.evidence();
    scores[i].toneBalance=scores[i+1].toneBalance=observed?balances/observed:0;
  }
  return rttyAuto::choose(scores);
}
rttyAuto::Decision ideal(const Reference& ref,const rttyAuto::Profile& trueProfile){
  rttyAuto::Evidence scores[rttyAuto::kCount]{};
  for(size_t i=0;i<rttyAuto::kCount;++i){
    const auto p=rttyAuto::kProfiles[i];
    rttyAuto::FrameProbe probe;probe.reset(6000.0f/p.baud);
    for(uint8_t high:ref.marks)probe.push(static_cast<bool>(high)!=p.reverse,true);
    scores[i]=probe.evidence();
    // In this isolated slicer-reference trial, only matching physical spacing gets
    // valid independent spectrum evidence. Full PCM trials below test the tones themselves.
    scores[i].toneBalance=p.shift==trueProfile.shift?1.0f:0.0f;
  }
  return rttyAuto::choose(scores);
}
}
int main(){
  std::setvbuf(stdout,nullptr,_IONBF,0);
  unsigned cleanAccepted=0;
  for(size_t i=0;i<rttyAuto::kCount;++i){
    const auto ref=reference(rttyAuto::kProfiles[i],70);
    const auto pristine=ideal(ref,rttyAuto::kProfiles[i]);
    std::printf("Ideal frame reference %zu: choice=%d score=%.3f other=%.3f\n",i,pristine.index,pristine.score,pristine.runnerUp);
    assert(pristine.index==static_cast<int>(i));
    const auto result=classify(ref.pcm);
    std::printf("Independent PCM reference %zu: choice=%d score=%.3f other=%.3f\n",i,result.index,result.score,result.runnerUp);
    assert(result.index==-1||result.index==static_cast<int>(i)); // uncertainty is allowed; never accept wrong profile.
    if(result.index==static_cast<int>(i))++cleanAccepted;
  }
  std::printf("PCM clean accepted %u / %zu\n",cleanAccepted,rttyAuto::kCount);
  // Qualification stage: minimum evidence before device integration. All undecided cases must be investigated.
  assert(cleanAccepted>=4);
  std::vector<int16_t> silence(48000,2048);
  assert(classify(silence).index==-1);
  uint32_t seed=12345678;
  std::vector<int16_t> noise(48000);
  for(auto& x:noise){seed=seed*1664525u+1013904223u;x=static_cast<int16_t>(2048+static_cast<int>((seed>>23)&511)-256);}
  assert(classify(noise).index==-1);
  for(size_t i=0;i<noise.size();++i)noise[i]=static_cast<int16_t>(2048+800*std::sin(2*pi*2200*i/6000.0));
  assert(classify(noise).index==-1);
  rttyAuto::Evidence tied[rttyAuto::kCount]{};
  for(size_t i=0;i<2;++i){auto& e=tied[i];e.samples=e.lockedSamples=6000;e.valid=e.attempted=20;e.validEdges=40;e.edgeError=1;e.symbols=0xFF;e.toneBalance=1;}
  assert(rttyAuto::choose(tied).index==-1);
  std::puts("RTTY auto host-only qualification: timing, polarity, shift hypotheses, ambiguity/noise/carrier rejection.");
}
