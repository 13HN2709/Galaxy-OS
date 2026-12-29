#pragma once
#include "esp_adc/adc_oneshot.h"
inline int64_t esp_timer_get_time(){auto& s=mock_adc::s;const auto t=s.clock;s.clock+=3;return t;}
