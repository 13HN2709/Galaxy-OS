#pragma once
// Original receive-only MFSK symbol geometry and noncoherent tone metrics.
// A caller must supply a correctly aligned symbol at 4 or 6 kHz. This is not a
// complete modem: no timing/frequency acquisition, deinterleave, FEC, text,
// image, radio access, worker, heap allocation, or transmission.
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace mfsk {
enum class Mode : uint8_t { Mfsk16, Mfsk32, Mfsk64 };
constexpr std::size_t kTones = 16, kBits = 4;
constexpr uint32_t kSampleHz = 4000;
constexpr float kPi = 3.14159265358979323846f;
constexpr std::size_t samplesPerSymbol(Mode mode, uint32_t sampleHz=kSampleHz) {
  if (sampleHz!=4000 && sampleHz!=6000) return 0;
  switch (mode) {
    case Mode::Mfsk16: return sampleHz==4000?256:384;
    case Mode::Mfsk32: return sampleHz==4000?128:192;
    case Mode::Mfsk64: return sampleHz==4000?64:96;
  }
  return 0;
}
constexpr float toneSpacing(Mode mode) {
  return samplesPerSymbol(mode) ? float(kSampleHz) / float(samplesPerSymbol(mode)) : 0.0f;
}
// Fldigi MFSK wire convention: transmit uses cumulative XOR (inverse Gray);
// receive uses adjacent XOR. Do not substitute the generic binary-to-Gray TX convention.
constexpr uint8_t grayDecode(uint8_t tone) {
  return static_cast<uint8_t>((tone ^ (tone >> 1)) & 15u);
}
constexpr float toneFrequency(Mode mode, float centerHz, std::size_t index) {
  return centerHz + (float(index) - 7.5f) * toneSpacing(mode);
}
struct SymbolMetrics {
  float power[kTones]{};
  // MSB first. Positive favors coded bit 1, negative favors bit 0.
  // Normalized max-log-like contrast, not calibrated likelihood or RF SNR.
  float soft[kBits]{};
  float peakFraction = 0.0f;
  float dominance = 0.0f;
  uint8_t bestTone = 0, grayWord = 0;
  bool valid = false, dominant = false;
};
class ToneBank {
public:
  bool configure(Mode mode, float centerHz, uint32_t sampleHz=kSampleHz) {
    const std::size_t n = samplesPerSymbol(mode,sampleHz);
    const float lower = toneFrequency(mode, centerHz, 0);
    const float upper = toneFrequency(mode, centerHz, kTones-1);
    // Keep every tone away from DC and Nyquist; reject invalid configurations.
    count_ = 0;
    if (!n || !std::isfinite(centerHz) || lower < 100.0f ||
        upper > float(sampleHz)/2.0f - 100.0f) return false;
    for (std::size_t k=0;k<kTones;++k) {
      const float theta = 2.0f*kPi*toneFrequency(mode,centerHz,k)/float(sampleHz);
      coeff_[k] = 2.0f*std::cos(theta);
    }
    count_=n;
    return true;
  }
  std::size_t symbolSamples() const { return count_; }
  SymbolMetrics analyse(const int16_t* samples, std::size_t count) const {
    SymbolMetrics out{};
    if (!samples || !count_ || count != count_) return out;
    int32_t sum=0;
    for(std::size_t i=0;i<count;++i) sum+=samples[i];
    const float mean=float(sum)/float(count);
    float energy=0.0f;
    for(std::size_t i=0;i<count;++i) {
      const float x=float(samples[i])-mean;
      energy+=x*x;
    }
    // A constant/empty input carries no tonal information.
    if (!(energy>float(count))) return out;
    float best=0.0f,second=0.0f;
    for(std::size_t k=0;k<kTones;++k) {
      float a=0.0f,b=0.0f;
      const float c=coeff_[k];
      for(std::size_t i=0;i<count;++i) {
        const float q=float(samples[i])-mean+c*a-b;
        b=a;a=q;
      }
      const float p=a*a+b*b-c*a*b;
      out.power[k]=p>0.0f?p:0.0f;
      if(out.power[k]>best) { second=best;best=out.power[k];out.bestTone=static_cast<uint8_t>(k); }
      else if(out.power[k]>second) second=out.power[k];
    }
    if (!(best>0.0f) || !std::isfinite(best)) return SymbolMetrics{};
    out.grayWord=grayDecode(out.bestTone);
    out.peakFraction=best/(float(count)*energy);
    out.dominance=best/(second+1.0f);
    // These are only conservative single-symbol quality hints. A carrier
    // can also be dominant; no modem detection/character validity is implied.
    out.dominant=out.peakFraction>=0.075f && out.dominance>=1.8f;
    for(std::size_t bit=0;bit<kBits;++bit) {
      float one=0.0f,zero=0.0f;
      const uint8_t mask=static_cast<uint8_t>(1u<<(kBits-1u-bit));
      for(std::size_t k=0;k<kTones;++k) {
        float& peak=(grayDecode(static_cast<uint8_t>(k))&mask)?one:zero;
        if(out.power[k]>peak) peak=out.power[k];
      }
      out.soft[bit]=(one-zero)/(one+zero+1.0f);
    }
    out.valid=true;
    return out;
  }
private:
  float coeff_[kTones]{};
  std::size_t count_=0;
};
}
