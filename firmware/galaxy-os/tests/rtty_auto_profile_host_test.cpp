#include "../src/digital/rtty/RttyAutoProfile.h"
#include "../src/digital/rtty/RttyAutoSearch.h"
#include "../src/digital/rtty/RttyReceptionQuality.h"
#include "../src/digital/rtty/RttyDecoder.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include <array>
#include <algorithm>

namespace {
constexpr double pi=3.14159265358979323846;
struct Reference {std::vector<uint8_t> marks;std::vector<int16_t> pcm;};
// Independent UART-style 5-bit data, LSB first; mark idle, space start, 1.5 mark stops.
// Varied bit patterns, not language scoring or decoder-derived output.
Reference reference(const rttyAuto::Profile& p,float offset,unsigned seed=0x9E3779B9u,float drift=1.0f,int noise=0){
  Reference result;double position=0,phase=0;uint32_t noiseSeed=seed^0xAC273B19u;
  auto append=[&](bool mark,double bits){
    position+=bits*6000.0/(p.baud*drift);
    const auto target=static_cast<size_t>(std::lround(position));
    const bool high=mark!=p.reverse;
    const double hz=2200.0+offset+(high?0.5:-0.5)*p.shift;
    while(result.pcm.size()<target){
      result.marks.push_back(high?1:0);
      noiseSeed=noiseSeed*1664525u+1013904223u;
      const double disturbance=noise*(static_cast<double>((noiseSeed>>16)&65535u)/32767.5-1.0);
      result.pcm.push_back(static_cast<int16_t>(900*std::sin(phase)+2000+disturbance));
      phase+=2*pi*hz/6000.0;if(phase>=2*pi)phase-=2*pi;
    }
  };
  append(true,8);
  uint32_t sequence=seed;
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
// Exercise the exact bounded control model proposed for the device with
// independent PCM sequences, not just fabricated Evidence.
struct Trial {
  rtty::Decoder* decoder=nullptr;
  rttyAuto::WindowProbe probe;
  static void soft(void* ctx,float v){
    auto& t=*static_cast<Trial*>(ctx);t.probe.push(v,t.decoder->locked());
  }
};
rttyAuto::WindowResult trial(const std::vector<int16_t>& pcm,size_t pair){
  const auto profile=rttyAuto::kProfiles[2*pair];
  const int period=static_cast<int>(std::lround(6000.0/profile.baud));
  rtty::Decoder d;Trial t;t.decoder=&d;t.probe.reset(static_cast<float>(period));
  d.configure(period,2125,400,static_cast<float>(2900-profile.shift),profile.shift);
  d.ctx=&t;d.onSoft=Trial::soft;d.reset();
  for(size_t at=0;at<pcm.size()&&at<rttyAuto::kWindowSamples;at+=120){
    const size_t remaining=std::min(pcm.size()-at,static_cast<size_t>(rttyAuto::kWindowSamples)-at);
    d.process(pcm.data()+at,std::min(size_t(120),remaining));
    t.probe.observeBalance(d.toneBalance(),d.locked());
  }
  return t.probe.result();
}
void sweep(rttyAuto::SequentialSearch& search,const std::vector<int16_t>& pcm){
  for(size_t p=0;p<rttyAuto::kPairs;++p){
    assert(search.pair()==p);
    const auto result=trial(pcm,p);assert(result.complete);
    search.submit(result);
  }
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
  assert(cleanAccepted==rttyAuto::kCount);
  // Two independent 8-second sweeps: force a repeat before accepting a profile.
  unsigned repeated=0,stressAccepted=0;
  for(size_t i=0;i<rttyAuto::kCount;++i){
    const auto ref=reference(rttyAuto::kProfiles[i],70);
    const auto other=reference(rttyAuto::kProfiles[i],-35,0x1265ACBDu);
    rttyAuto::SequentialSearch search;
    sweep(search,ref.pcm);
    assert(search.selected()==-1);assert(search.pending()==static_cast<int>(i));
    sweep(search,other.pcm);
    std::printf("Sequential repeat %zu: selected=%d\n",i,search.selected());
    assert(search.selected()==static_cast<int>(i));++repeated;
    // Drift and noise are independently generated. Uncertainty is allowed,
    // a wrong accepted profile is not.
    for(float offset:{-180.0f,150.0f}){
      const auto noisy=reference(rttyAuto::kProfiles[i],offset,0xC3147566u,1.003f,180);
      const auto result=classify(noisy.pcm);
      std::printf("Impaired PCM %zu offset=%.0f: choice=%d\n",i,offset,result.index);
      assert(result.index==-1||result.index==static_cast<int>(i));
      if(result.index==static_cast<int>(i))++stressAccepted;
    }
  }
  assert(repeated==rttyAuto::kCount);
  std::printf("Sequential confirmed %u / %zu; impaired correct %u / %zu\n",repeated,rttyAuto::kCount,stressAccepted,2*rttyAuto::kCount);
  // A complete, independently confirmed winner is required even if one
  // candidate window disappears or the observed profile changes.
  rttyAuto::SequentialSearch changing;
  auto first=reference(rttyAuto::kProfiles[0],70);
  auto second=reference(rttyAuto::kProfiles[3],70);
  sweep(changing,first.pcm);assert(changing.pending()==0);
  changing.submit(rttyAuto::WindowResult{});assert(changing.pending()==-1&&changing.pair()==0);
  sweep(changing,first.pcm);
  sweep(changing,second.pcm);assert(changing.pending()==3&&changing.selected()==-1);
  // Capture-gap invalidation, even with a complete sample count.
  rttyAuto::WindowProbe gap;gap.reset(132);
  for(uint32_t i=0;i<rttyAuto::kWindowSamples;++i)gap.push(1.0f,true);
  gap.invalidate();assert(gap.ready()&&!gap.result().complete);
  changing.submit(gap.result());assert(changing.pending()==-1&&changing.pair()==0);
  // A short, exactly-known missed mutex block is evidence of no lock, not fabricated PCM.
  rttyAuto::WindowProbe missing;
  missing.reset(132);missing.missing(30);
  assert(missing.samples()==30);
  for(uint32_t i=30;i<rttyAuto::kWindowSamples;++i)missing.push(1.0f,true);
  const auto shortGap=missing.result();
  assert(shortGap.complete&&shortGap.normal.samples==rttyAuto::kWindowSamples);
  assert(shortGap.normal.lockedSamples==rttyAuto::kWindowSamples-30);
  missing.reset(132);missing.missing(61);
  for(uint32_t i=0;i<rttyAuto::kWindowSamples;++i)missing.push(-1.0f,true);
  assert(missing.ready()&&!missing.result().complete);
  rttyAuto::LossWatch loss;
  assert(!loss.observe(false,23970));
  assert(loss.observe(false,30));
  assert(loss.observe(false,30));
  assert(!loss.observe(true,30)); // a fresh paired tone resets the loss interval
  assert(!loss.observe(false,30));
  loss.reset();assert(!loss.observe(false,23999));assert(loss.observe(false,1));
  assert(!loss.observe(true,1));assert(loss.observe(false,999999));
  std::puts("RTTY device AUTO control: known short gap untrusted, long gap invalid, lock loss bounded and reset.");

  std::vector<int16_t> silence(48000,2048);
  assert(classify(silence).index==-1);
  rttyAuto::SequentialSearch quiet;sweep(quiet,silence);sweep(quiet,silence);
  assert(quiet.selected()==-1&&quiet.pending()==-1);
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
