#pragma once
#include <Arduino.h>
#include "driver/ledc.h"
#include "driver/rmt.h"
#include "effects.h"

namespace light {
// 三路 RMT 共用一块缓存，按最长灯带分配。每颗灯珠占 24 个脉冲项，必须等上一帧发完再改写。
constexpr size_t capacity = board::count[0]>board::count[1]?board::count[0]:board::count[1];
static rmt_item32_t frame[24*capacity];
static bool ok=false;
// LEDC 负责硬件 PWM。把 8 位等级换成 12 位占空比，再把七路起始位置错开，减少同时开通。
inline bool pwm(unsigned i,uint8_t level) {
    auto channel=static_cast<ledc_channel_t>(i);
    uint32_t duty=uint32_t(level)*4095/255;
    return ledc_set_duty_with_hpoint(LEDC_HIGH_SPEED_MODE,channel,duty,i*4096/7)==ESP_OK &&
           ledc_update_duty(LEDC_HIGH_SPEED_MODE,channel)==ESP_OK;
}
// 输入颜色是 RGB，线缆上传输顺序按 GRB 排列，每个字节从最高位开始发送。
inline void encode(unsigned index,effects::RGB c) {
    uint32_t grb=(uint32_t(c.g)<<16)|(uint32_t(c.r)<<8)|c.b;
    for(unsigned i=0;i<24;i++){
        auto &bit=frame[24*index+i];
        bool one=grb & (1UL<<(23-i));
        // 按 80 MHz 时钟二分频计算，每个计数为 25 ns。每位共 50 个计数，高电平长短区分 1 和 0。
        bit.level0=1; bit.duration0=one?28:14;
        bit.level1=0; bit.duration1=50-bit.duration0;
    }
}
// 阻塞等待当前端口发完，再留出 320 微秒低电平作为帧间复位时间。实际时序需实板测量。
inline bool transmit(unsigned port){
    unsigned size=24*board::count[port];
    auto ch=static_cast<rmt_channel_t>(port);
    if(rmt_write_items(ch,frame,size,true)!=ESP_OK)return false;
    delayMicroseconds(320);
    return true;
}
// 通道 2 固定连接板载 WS2812B，只有一颗，独立于两条外接灯带。
inline bool status(uint8_t r,uint8_t g,uint8_t b){
    encode(0,{r,g,b});
    return transmit(2);
}
// 先计算整条灯带每一颗的颜色并编码，完成后一次发出。
inline bool strip(const Outputs &v,unsigned p,uint32_t now){
    for(unsigned i=0;i<board::count[p];++i)encode(i,effects::pixel(v,p,i,now));
    return transmit(p);
}
// 七路 PWM 共用一个 1 kHz 定时器。三路数字灯分别使用 RMT 通道 0、1、2。全部初始化成功才置 ok。
inline bool begin() {
    ledc_timer_config_t timer{};
    timer.speed_mode=LEDC_HIGH_SPEED_MODE;
    timer.duty_resolution=LEDC_TIMER_12_BIT;
    timer.timer_num=LEDC_TIMER_0;
    timer.freq_hz=1000;
    timer.clk_cfg=LEDC_AUTO_CLK;
    if(ledc_timer_config(&timer)!=ESP_OK)return false;
    for(unsigned i=0;i<7;i++){
        ledc_channel_config_t cfg{};
        cfg.gpio_num=board::pwm[i];
        cfg.speed_mode=timer.speed_mode;
        cfg.channel=static_cast<ledc_channel_t>(i);
        cfg.timer_sel=timer.timer_num;
        if(ledc_channel_config(&cfg)!=ESP_OK)return false;
    }
    for(unsigned i=0;i<3;i++){
        auto ch=static_cast<rmt_channel_t>(i);
        rmt_config_t cfg=RMT_DEFAULT_CONFIG_TX(static_cast<gpio_num_t>(board::pixels[i]),ch);
        cfg.clk_div=2;
        cfg.mem_block_num=1;
        if(rmt_config(&cfg)!=ESP_OK||rmt_driver_install(ch,0,0)!=ESP_OK)return false;
    }
    ok=true;
    return true;
}
// 设置变化时整体写入。动画播放期间由 main.cpp 只刷新需要变化的灯带。
inline bool write(const Outputs& v) {
    if(!ok)return false;
    for(unsigned i=0;i<7;i++)if(!pwm(i,v.pwm[i]))return false;
    for(unsigned i=0;i<2;i++) {
        if(!strip(v,i,millis()))return false;
    }
    return true;
}
}

