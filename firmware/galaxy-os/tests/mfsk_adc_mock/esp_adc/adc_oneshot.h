#pragma once
// Test-only minimal SDK shape. NOT an Espressif SDK or target timing model.
#include <cstdint>
using esp_err_t=int;
constexpr esp_err_t ESP_OK=0,ESP_ERR_INVALID_ARG=0x102,ESP_ERR_INVALID_STATE=0x103,
    ESP_ERR_NOT_FOUND=0x105,ESP_ERR_TIMEOUT=0x107,ESP_ERR_INVALID_RESPONSE=0x108;
enum adc_unit_t { ADC_UNIT_1,ADC_UNIT_2 };
enum adc_channel_t { ADC_CHANNEL_0 };
enum adc_ulp_mode_t { ADC_ULP_MODE_DISABLE };
enum adc_bitwidth_t { ADC_BITWIDTH_12 };
enum adc_atten_t { ADC_ATTEN_DB_12 };
struct adc_oneshot_unit_init_cfg_t { adc_unit_t unit_id;adc_ulp_mode_t ulp_mode; };
struct adc_oneshot_chan_cfg_t { adc_bitwidth_t bitwidth;adc_atten_t atten; };
struct FakeUnit {};
using adc_oneshot_unit_handle_t=FakeUnit*;
namespace mock_adc {
struct State {
    FakeUnit unit{};
    int64_t clock=10000;
    unsigned maps=0,opens=0,configs=0,reads=0,closes=0;
    int raw=2048;
    esp_err_t mapError=ESP_OK,openError=ESP_OK,configError=ESP_OK,readError=ESP_OK,closeError=ESP_OK;
    adc_unit_t mapUnit=ADC_UNIT_2;
    bool acquired=false,badArgument=false;
};
inline State s{};
}
inline esp_err_t adc_oneshot_io_to_channel(int pin,adc_unit_t* unit,adc_channel_t* channel){
    auto& s=mock_adc::s;++s.maps;if(pin!=11)s.badArgument=true;
    *unit=s.mapUnit;*channel=ADC_CHANNEL_0;return s.mapError;
}
inline esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t* c,adc_oneshot_unit_handle_t* out){
    auto& s=mock_adc::s;++s.opens;
    if(c->unit_id!=ADC_UNIT_2||c->ulp_mode!=ADC_ULP_MODE_DISABLE)s.badArgument=true;
    if(s.openError!=ESP_OK)return s.openError;
    if(s.acquired)return ESP_ERR_NOT_FOUND;
    s.acquired=true;*out=&s.unit;return ESP_OK;
}
inline esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t h,adc_channel_t ch,const adc_oneshot_chan_cfg_t* c){
    auto& s=mock_adc::s;++s.configs;
    if(h!=&s.unit||!s.acquired||ch!=ADC_CHANNEL_0||c->bitwidth!=ADC_BITWIDTH_12||c->atten!=ADC_ATTEN_DB_12)s.badArgument=true;
    return s.configError;
}
inline esp_err_t adc_oneshot_read(adc_oneshot_unit_handle_t h,adc_channel_t ch,int* out){
    auto& s=mock_adc::s;++s.reads;
    if(!s.acquired||h!=&s.unit||ch!=ADC_CHANNEL_0)s.badArgument=true;
    *out=s.raw;return s.readError; // deliberately writes even with failure
}
inline esp_err_t adc_oneshot_del_unit(adc_oneshot_unit_handle_t h){
    auto& s=mock_adc::s;++s.closes;
    if(h!=&s.unit||!s.acquired)s.badArgument=true;
    if(s.closeError!=ESP_OK)return s.closeError;
    s.acquired=false;return ESP_OK;
}
