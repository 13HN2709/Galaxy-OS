#pragma once
// Isolated receive-only MFSK soft-bit deinterleaving and streaming K=7 FEC.
// Incoming 4-bit symbols must already be aligned and in Fldigi's MSB-first
// de-mapped order. No waveform acquisition, lock, character or message claim.
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace mfsk {
using SoftBit = int8_t; // -127 .. +127, zero is an erasure.
inline SoftBit quantizeSoft(float value) {
  if (!std::isfinite(value)) return 0;
  if (value >= 1.0f) return 127;
  if (value <= -1.0f) return -127;
  return static_cast<SoftBit>(std::lround(value*127.0f));
}
class Deinterleaver {
public:
  static constexpr std::size_t kLatencySymbols=30;
  void reset() {
    for(auto& v : history_) v=0;
    write30_=write20_=write10_=filled_=0;
  }
  // 10 cascaded diagonal 4x4 receive stages equal four independent
  // delays of 30,20,10,0 symbols. This equivalent uses only 60 soft bytes.
  bool push(const SoftBit (&in)[4], SoftBit (&out)[4]) {
    const SoftBit a=in[0], b=in[1], c=in[2], d=in[3];
    out[0]=exchange(0,30,write30_,a);
    out[1]=exchange(30,20,write20_,b);
    out[2]=exchange(50,10,write10_,c);
    out[3]=d;
    if(filled_<kLatencySymbols) { ++filled_; return false; }
    return true;
  }
private:
  SoftBit exchange(std::size_t start, uint8_t size, uint8_t& pos, SoftBit input) {
    SoftBit old=history_[start+pos];
    history_[start+pos]=input;
    if(++pos==size) pos=0;
    return old;
  }
  SoftBit history_[60]{};
  uint8_t write30_=0,write20_=0,write10_=0,filled_=0;
};

struct DecodedBit { bool ready=false, bit=false; };
// Evidence and loss of the best cumulative path at the latest coded pair.
// Because the previous maximum was normalized to zero, loss is nonnegative.
struct PairQuality {
  uint16_t evidence=0, loss=0;
  uint8_t weak=0;
};
class Viterbi {
public:
  static constexpr std::size_t kTraceback=48;
  // Unknown initial register state: all paths start equally likely.
  // Discard initial convergence bits at a caller-defined acquisition gate.
  void reset() {
    for(auto& v: metric_) v=0;
    for(auto& v: next_) v=0;
    for(auto& v: decision_) v=0;
    cursor_=filled_=0; quality_={};
  }
  PairQuality quality() const { return quality_; }
  // R=1/2, K=7, outputs 0x6d then 0x4f in the reference stream.
  // Soft inputs need not be calibrated LLR; zero conveys no evidence.
  DecodedBit push(SoftBit first, SoftBit second) {
    uint64_t chosen=0;
    int16_t best=-32767;
    uint8_t bestState=0;
    for(uint8_t n=0;n<64;++n) {
      const uint8_t low=uint8_t(n>>1),high=uint8_t(low|32u);
      const int16_t a=int16_t(metric_[low]+branchScore(n,first,second));
      const int16_t b=int16_t(metric_[high]+branchScore(uint8_t(n|64u),first,second));
      if(b>a) { next_[n]=b; chosen|=uint64_t(1)<<n; }
      else next_[n]=a;
      if(next_[n]>best) { best=next_[n]; bestState=n; }
    }
    const int16_t absFirst=first<0?-int16_t(first):int16_t(first);
    const int16_t absSecond=second<0?-int16_t(second):int16_t(second);
    quality_={uint16_t(absFirst+absSecond),uint16_t(absFirst+absSecond-best),
              uint8_t((absFirst<24)+(absSecond<24))};
    // Normalizing every step bounds metrics. Any state can follow any
    // earlier state in six input steps; the difference is bounded by the
    // score spread over those steps, safely below int16_t capacity.
    for(uint8_t n=0;n<64;++n) metric_[n]=int16_t(next_[n]-best);
    decision_[cursor_]=chosen;
    if(++cursor_==kTraceback) cursor_=0;
    if(filled_<kTraceback) ++filled_;
    if(filled_<kTraceback) return {};
    uint8_t state=bestState;
    uint8_t index=cursor_;
    // Trace backwards over the latest 47 transitions; the remaining
    // state bit is the input from the oldest transition in this window.
    for(std::size_t i=1;i<kTraceback;++i) {
      index=index?uint8_t(index-1):uint8_t(kTraceback-1);
      const bool fromHigh=((decision_[index]>>state)&1u)!=0;
      state=uint8_t((state>>1)|(fromHigh?32u:0u));
    }
    return {true,(state&1u)!=0};
  }
private:
  static uint8_t parity(uint8_t x) {
    x^=uint8_t(x>>4); x^=uint8_t(x>>2); x^=uint8_t(x>>1);
    return uint8_t(x&1u);
  }
  static int16_t branchScore(uint8_t reg, SoftBit a, SoftBit b) {
    return int16_t((parity(uint8_t(reg&0x6du))?int16_t(a):-int16_t(a))+
                   (parity(uint8_t(reg&0x4fu))?int16_t(b):-int16_t(b)));
  }
  int16_t metric_[64]{},next_[64]{};
  uint64_t decision_[kTraceback]{};
  uint8_t cursor_=0,filled_=0;
  PairQuality quality_{};
};

// One call per already aligned 16-tone symbol. At most two output bits.
// No assertion of carrier/symbol lock or FEC validity: an unframed Viterbi
// always finds a best path, even on noise. A later acquisition/quality gate
// must decide whether any character can be presented.
class Bitstream {
public:
  void reset() { interleave_.reset(); decoder_.reset(); }
  std::size_t push(const SoftBit (&input)[4], bool (&bits)[2]) {
    SoftBit ordered[4]{};
    if(!interleave_.push(input,ordered)) return 0;
    std::size_t n=0;
    for(std::size_t i=0;i<4;i+=2) {
      auto r=decoder_.push(ordered[i],ordered[i+1]);
      if(r.ready) bits[n++]=r.bit;
    }
    return n;
  }
private:
  Deinterleaver interleave_;
  Viterbi decoder_;
};
}
