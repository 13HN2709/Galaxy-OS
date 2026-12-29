#pragma once
// Isolated receive-only sample -> text session. No radio, UI, task, capture,
// filesystem, clock or decoder lifecycle integration. Single owner only.
#include "MfskCenterSearch.h"
#include "MfskSymbolTiming.h"
#include "MfskQualityGate.h"
#include "MfskVaricode.h"
#include <cstring>

namespace mfsk {
class TextOutput {
public:
    static constexpr std::size_t kCapacity=384;
    void reset() {
        count_=pendingCount_=0; text_[0]=0;
        paused_=between_=previousCr_=false;
        revision_=accepted_=skipped_=0;
    }
    const char* text() const { return text_; }
    std::size_t size() const { return count_; }
    uint32_t revision() const { return revision_; }
    uint32_t accepted() const { return accepted_; }
    uint32_t skipped() const { return skipped_; }
    bool picturePaused() const { return paused_; }
    // Never join an interrupted Varicode/header candidate across gaps.
    // A display-only LF separates retained earlier text from new text.
    void boundary() {
        pendingCount_=0;previousCr_=false;
        between_=count_!=0;
    }
    void resume() { paused_=false;boundary(); }
    void accept(VaricodeEvent e) {
        if(paused_||e.kind==VaricodeKind::None)return;
        if(e.kind==VaricodeKind::Discarded) { ++skipped_;boundary();return; }
        const unsigned byte=e.byte;
        if(byte=='\r'||byte=='\n') {
            flushPending();
            if(byte!='\n'||!previousCr_)appendReceived('\n');
            previousCr_=byte=='\r';
            return;
        }
        previousCr_=false;
        if(e.kind!=VaricodeKind::TextOctet||byte<32||byte>126) {
            // No executable terminal/control bytes, no guessed encoding.
            // NUL and EOT are common; flush buffered ordinary text before
            // discarding these terminators, and delimit the next segment.
            if(byte==0||byte==4)flushPending();
            ++skipped_;boundary();return;
        }
        // Buffer only a possible picture header. Invalid/incomplete prefix
        // is not a picture; on a mismatch release ordinary ASCII in order.
        if(pendingCount_==sizeof(pending_)) { // defensive bound
            boundary();++skipped_;return;
        }
        pending_[pendingCount_++]=char(byte);
        while(pendingCount_) {
            const auto state=headerState();
            if(state==Header::Prefix)return;
            if(state==Header::Complete) {
                pendingCount_=0;paused_=true;boundary();++revision_;return;
            }
            appendReceived(pending_[0]);
            --pendingCount_;
            std::memmove(pending_,pending_+1,pendingCount_);
        }
    }
private:
    enum class Header : uint8_t { Invalid, Prefix, Complete };
    // Fldigi text header syntax: Pic:WIDTHxHEIGHT[C][p2/4/8];
    // This is a conservative recognized-header guard, not an image decoder.
    // Missing/corrupt headers cannot be guaranteed detectable.
    Header headerState() const {
        constexpr char magic[]="Pic:";
        std::size_t i=0;
        for(;i<4;++i) {
            if(i==pendingCount_)return Header::Prefix;
            if(pending_[i]!=magic[i])return Header::Invalid;
        }
        for(unsigned field=0;field<2;++field) {
            unsigned value=0,digits=0;
            while(i<pendingCount_&&pending_[i]>='0'&&pending_[i]<='9') {
                value=value*10u+unsigned(pending_[i++]-'0');
                if(++digits>4||value>4095)return Header::Invalid;
            }
            if(i==pendingCount_)return Header::Prefix;
            if(!digits||!value)return Header::Invalid;
            if(field==0&&pending_[i++]!='x')return Header::Invalid;
        }
        if(pending_[i]=='C')++i;
        if(i==pendingCount_)return Header::Prefix;
        if(pending_[i]=='p') {
            if(++i==pendingCount_)return Header::Prefix;
            if(pending_[i]!='2'&&pending_[i]!='4'&&pending_[i]!='8')return Header::Invalid;
            if(++i==pendingCount_)return Header::Prefix;
        }
        return pending_[i]==';'&&i+1==pendingCount_?Header::Complete:Header::Invalid;
    }
    void flushPending() {
        for(std::size_t i=0;i<pendingCount_;++i)appendReceived(pending_[i]);
        pendingCount_=0;
    }
    void appendReceived(char ch) {
        if(between_) {
            if(count_&&text_[count_-1]!='\n'&&ch!='\n')append('\n');
            between_=false;
        }
        append(ch);++accepted_;
    }
    void append(char ch) {
        if(count_==kCapacity) {
            std::memmove(text_,text_+1,kCapacity-1);--count_;
        }
        text_[count_++]=ch;text_[count_]=0;++revision_;
    }
    char text_[kCapacity+1]{},pending_[20]{};
    std::size_t count_=0,pendingCount_=0;
    uint32_t revision_=0,accepted_=0,skipped_=0;
    bool paused_=false,between_=false,previousCr_=false;
};

enum class TextState : uint8_t { Idle, CenterSearch, SymbolSearch, Quality, Receiving, PicturePaused };
class TextSession {
public:
    // A single caller provides ordered PCM at the declared rate. Unknown
    // gaps always reset; only bounded, explicitly counted missing grid
    // positions may advance time without supplying evidence.
    static constexpr unsigned kMaxMissingRun=8;
    bool configure(Mode mode,float nominalHz,uint32_t rate,bool allowObservedFit=false) {
        output_.reset();losses_=acquisitions_=observedSymbols_=0;missingRun_=0;
        mode_=mode;rate_=rate;observedFit_=allowObservedFit;
        state_=TextState::Idle;
        timing_.reset();stream_.reset();parser_.reset();
        if(!center_.configure(mode,nominalHz,rate))return false;
        symbolSamples_=samplesPerSymbol(mode,rate);
        attemptSamples_=0;state_=TextState::CenterSearch;return true;
    }
    TextState state() const { return state_; }
    const TextOutput& output() const { return output_; }
    uint32_t losses() const { return losses_; }
    uint32_t acquisitions() const { return acquisitions_; }
    uint32_t observedSymbols() const { return observedSymbols_; }
    float centerHz() const {
        return state_==TextState::SymbolSearch||state_==TextState::Quality||
               state_==TextState::Receiving?timing_.centerHz():0.0f;
    }
    void stop() { clearDownstream();timing_.reset();center_.reset();state_=TextState::Idle; }
    void gap() {
        missingRun_=0;
        if(state_==TextState::Idle||state_==TextState::PicturePaused)return;
        ++losses_;searchAgain();
    }
    bool resumePicture() {
        if(state_!=TextState::PicturePaused)return false;
        output_.resume();searchAgain();return true;
    }
    void push(int16_t sample) { missingRun_=0;advance(sample,true); }
    // Count must come from the source's known nominal grid, not a guess
    // from a block timestamp. Bound both CPU work and contiguous loss;
    // split calls cannot bypass the limit. Unknown gaps use gap().
    void missingSamples(unsigned count) {
        if(!count||state_==TextState::Idle||state_==TextState::PicturePaused)return;
        if(missingRun_>kMaxMissingRun)return; // already reset for this loss
        if(count>kMaxMissingRun-missingRun_) {
            gap();missingRun_=kMaxMissingRun+1;return;
        }
        missingRun_+=count;
        for(unsigned i=0;i<count;++i)advance(0,false);
    }
private:
    void advance(int16_t sample,bool valid) {
        if(state_==TextState::Idle||state_==TextState::PicturePaused)return;
        if(state_==TextState::CenterSearch) {
            float hz=0;
            if(valid?center_.push(sample,hz):center_.pushMissing(hz)) {
                if(timing_.configure(mode_,hz,rate_,true,true,observedFit_)) {
                    attemptSamples_=0;state_=TextState::SymbolSearch;
                } else center_.reset();
            }
            return;
        }
        // Bounded unsuccessful phase/FEC attempts; never stay stuck at a
        // previously estimated center. 240 symbols include gate warm-up.
        if((state_==TextState::SymbolSearch&&++attemptSamples_>96*symbolSamples_)||
           (state_==TextState::Quality&&++attemptSamples_>240*symbolSamples_)) {
            ++losses_;searchAgain();return;
        }
        const auto event=valid?timing_.push(sample,metrics_):timing_.pushMissing(metrics_);
        if(event==TimingEvent::None)return;
        if(event==TimingEvent::Acquired) {
            ++acquisitions_;clearDownstream();attemptSamples_=0;state_=TextState::Quality;return;
        }
        if(event==TimingEvent::Lost) { ++losses_;searchAgain();return; }
        SoftBit q[4]{};
        if(event==TimingEvent::Symbol) {
            if(timing_.lastObservedFit()&&observedSymbols_!=~uint32_t(0))++observedSymbols_;
            for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(metrics_.soft[k]);
        }
        QualifiedBit filtered[2]{};
        const auto count=stream_.push(q,filtered);
        for(std::size_t k=0;k<count;++k) {
            if(filtered[k].event==QualityEvent::Closed) {
                parser_.reset();output_.boundary();attemptSamples_=0;state_=TextState::Quality;
            } else if(filtered[k].event==QualityEvent::Bit) {
                state_=TextState::Receiving;
                output_.accept(parser_.push(filtered[k].bit));
                if(output_.picturePaused()) {
                    clearDownstream();timing_.reset();center_.reset();
                    state_=TextState::PicturePaused;return;
                }
            }
        }
    }
    void clearDownstream() { stream_.reset();parser_.reset();output_.boundary(); }
    void searchAgain() {
        clearDownstream();timing_.reset();center_.reset();
        attemptSamples_=0;state_=TextState::CenterSearch;
    }
    CenterSearch center_;
    SymbolTiming timing_;
    QualifiedBitstream stream_;
    VaricodeRx parser_;
    TextOutput output_;
    // Reuse the metrics object rather than allocating it on every sample.
    SymbolMetrics metrics_;
    Mode mode_=Mode::Mfsk16;
    uint32_t rate_=0,losses_=0,acquisitions_=0,observedSymbols_=0;
    std::size_t symbolSamples_=0,attemptSamples_=0;
    unsigned missingRun_=0;
    bool observedFit_=false;
    TextState state_=TextState::Idle;
};
}
