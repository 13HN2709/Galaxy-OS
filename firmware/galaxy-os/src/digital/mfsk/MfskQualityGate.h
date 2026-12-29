#pragma once
// Isolated quality-qualified MFSK FEC bits. Caller supplies aligned symbols
// only after timing acquisition; Acquired/Lost/retune/gap requires reset.
// A qualified bit is NOT a checksum or proof of a protocol/message identity.
#include "MfskBitstream.h"

namespace mfsk {
enum class QualityEvent : uint8_t { Waiting, Bit, Closed };
struct QualifiedBit { QualityEvent event=QualityEvent::Waiting; bool bit=false; };

class QualityGate {
public:
  // 96 pairs cover 48 preceding + current + 47 following decoded-bit
  // transitions (48-step Viterbi traceback). A gate opening needs another
  // 24 consecutive good windows; a failed window closes immediately.
  static constexpr unsigned kWindow=96, kConfirm=24;
  void reset() {
    cursor_=filled_=confirm_=0;
    evidence_=loss_=weak_=burstCount_=weakRun_=0;
    open_=false;
  }
  bool open() const { return open_; }
  uint32_t evidence() const { return evidence_; }
  uint32_t loss() const { return loss_; }
  unsigned weak() const { return weak_; }

  QualifiedBit push(PairQuality q, DecodedBit bit) {
    // All values originate in Viterbi; clamp unexpected caller data closed.
    if(q.evidence>256 || q.loss>512 || q.weak>2) {
      bool was=open_;reset();
      return {was?QualityEvent::Closed:QualityEvent::Waiting,false};
    }
    if(filled_==kWindow) {
      auto old=history_[cursor_];
      evidence_-=old.evidence;loss_-=old.loss;weak_-=old.weak;
      burstCount_-=bursts_[cursor_];
    } else ++filled_;
    // A dense local hole can destroy code memory even when the average
    // window still looks excellent. Four consecutive fully weak pairs
    // invalidate this window until that burst ages out.
    if(q.weak==2){if(weakRun_<4)++weakRun_;}else weakRun_=0;
    bursts_[cursor_]=uint8_t(weakRun_==4);
    burstCount_+=bursts_[cursor_];
    history_[cursor_]=q;
    if(++cursor_==kWindow)cursor_=0;
    evidence_+=q.evidence;loss_+=q.loss;weak_+=q.weak;
    // Uncalibrated soft contrast, conservative experimental thresholds:
    // mean abs contrast >=48, loss <=10% of available evidence, <=1/8
    // low-contrast coded bits (<24). Do not use as an RF SNR reading.
    const bool good=filled_==kWindow && bit.ready &&
      evidence_>=kWindow*2u*48u && loss_*10u<=evidence_ &&
      weak_<=kWindow*2u/8u && burstCount_==0;
    if(!good) {
      const bool was=open_;open_=false;confirm_=0;
      return {was?QualityEvent::Closed:QualityEvent::Waiting,false};
    }
    if(confirm_<kConfirm)++confirm_;
    if(confirm_==kConfirm)open_=true;
    return open_?QualifiedBit{QualityEvent::Bit,bit.bit}:QualifiedBit{};
  }
private:
  PairQuality history_[kWindow]{};
  uint8_t bursts_[kWindow]{};
  uint32_t evidence_=0,loss_=0;
  unsigned weak_=0,burstCount_=0,weakRun_=0,cursor_=0,filled_=0,confirm_=0;
  bool open_=false;
};

// Exactly two events for every deinterleaved symbol, in chronological order.
// No event before the deinterleaver fills. On Closed discard partial Varicode
// immediately. On external reset discard parser and all FEC/quality state.
// During a few erased symbols push four neutral soft bits, not invented bits.
class QualifiedBitstream {
public:
  void reset() { interleave_.reset(); decoder_.reset(); gate_.reset(); }
  bool open() const { return gate_.open(); }
  const QualityGate& quality() const { return gate_; }
  std::size_t push(const SoftBit (&input)[4], QualifiedBit (&bits)[2]) {
    bits[0]={};bits[1]={};
    SoftBit ordered[4]{};
    if(!interleave_.push(input,ordered))return 0;
    for(unsigned i=0;i<2;++i) {
      auto decoded=decoder_.push(ordered[2*i],ordered[2*i+1]);
      bits[i]=gate_.push(decoder_.quality(),decoded);
    }
    return 2;
  }
private:
  Deinterleaver interleave_;
  Viterbi decoder_;
  QualityGate gate_;
};
}
