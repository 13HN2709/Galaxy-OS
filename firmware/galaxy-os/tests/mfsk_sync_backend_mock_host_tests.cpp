// Test the actual ESP critical-section branch using host mutex call doubles.
// No ESP-IDF target execution, interrupt or real-time measurements.
#include "../src/digital/mfsk/MfskRxRuntime.h"
#include <cassert>
#include <cstdio>
#include <type_traits>
using namespace mfsk;
int main() {
    static_assert(!std::is_copy_constructible<PcmQueue>::value);
    static_assert(!std::is_copy_constructible<EpochGate>::value);
    static_assert(!std::is_move_constructible<RxRuntime>::value);
#if !defined(MFSK_USE_ESP_CRITICAL)
#error This fixture requires -DMFSK_TEST_ESP_CRITICAL and test-only FreeRTOS header
#endif
    PcmQueue q;PcmBlock b;
    int16_t samples[24]{};
    // A producer-lock miss drops the arriving block without overwriting.
    // The next accepted block has an UNKNOWN gap, even if its grid is known.
    mfsk_sync_mock::failNextTry=true;
    assert(!q.tryPush(samples,24,0)&&!mfsk_sync_mock::depth);
    assert(q.tryPush(samples,24,6000));
    // A consumer-lock miss leaves the oldest block intact.
    mfsk_sync_mock::failNextTry=true;
    assert(!q.tryPop(b)&&!mfsk_sync_mock::depth);
    assert(q.tryPop(b)&&b.gapBefore&&b.startUs==6000);
    assert(!q.tryPop(b));
    b.gridKnown=true;b.gapBefore=false;b.startUs=12000;b.endUs=17750;
    b.firstSequence=48;b.lastSequence=71;
    mfsk_sync_mock::failNextTry=true;assert(!q.tryPushGrid(b));
    b.firstSequence+=24;b.lastSequence+=24;b.startUs+=6000;b.endUs+=6000;
    assert(q.tryPushGrid(b)&&q.tryPop(b)&&b.gapBefore&&b.firstSequence==72);
    q.resetQuiescent();
    EpochGate g;assert(g.closedAndIdle()&&g.open(1)&&g.tryEnter(1));
    // Close while an operation is admitted, then release; no gate lock held
    // across ADC/DSP work, no stale entry admitted after reopen.
    assert(!mfsk_sync_mock::depth);
    g.close();assert(!g.closedAndIdle()&&!g.tryEnter(1)&&!g.open(2));
    g.leave();assert(g.closedAndIdle()&&g.open(2)&&!g.tryEnter(1)&&g.tryEnter(2));
    g.leave();g.close();assert(g.closedAndIdle());
    assert(mfsk_sync_mock::entered==mfsk_sync_mock::exited&&mfsk_sync_mock::failedTry==3);
    std::printf("MFSK ESP critical backend mock: %u balanced entries, 3 forced try-lock misses, no stale gate entry or nesting\n",mfsk_sync_mock::entered.load());
}
