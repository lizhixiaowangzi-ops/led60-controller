#pragma once
#include <stdint.h>

// ESP32-WROVER-E, GPIO numbers, not module pad numbers.
// 硬件参数集中在这里。下方数字是 ESP32 的 GPIO 编号，不是模组焊盘号。
namespace board {
// 依次为输出请求、允许反馈、过流复位、电流采样、配网按键。GPIO 36 依靠板上外部上拉。
constexpr uint8_t arm=32, armOk=35, clearOC=33, adc=34, key=36;
// PD 通信引脚预留。当前使用 CH224A 电阻配置，程序不驱动这两根线。
constexpr uint8_t pdSda=21, pdScl=19; // CH224A in resistor mode. Do not drive.
// 顺序与网页、串口一致，分别连接 CN5 红绿蓝、CN2 冷暖白、CN1 冷暖白。
constexpr uint8_t pwm[]={25,26,27,14,4,22,23}; // R G B CW1 WW1 CW2 WW2
constexpr uint8_t pixels[]={13,18,2}; // CN4, CN3, LED3
// 前两项改为 CN4、CN3 实际灯珠数量。第三项是板载状态灯，必须保持 1。
constexpr unsigned count[]={30,30,1}; // change to actual strip lengths
// 调试上限按 0–255 标度计算。网页也使用 32，修改前需核对网页换算和实测负载。
constexpr uint8_t maxLevel=32; // commissioning brightness cap on a 0..255 scale
// 依次为零点偏移（mV）、采样斜率（mV/A）和软件过流门槛（mA）。需要用实板校准。
constexpr int adcZeroMv=0, mvPerAmp=280, tripMa=2800;
constexpr int offQuietMv=110; // ADC low-end tolerance only with ARM low
// 以下时间均为毫秒，分别用于启动等待、故障复位脉冲、无有效调光命令自动关断。
constexpr unsigned settleMs=60, clearMs=20, timeoutMs=300000;
static_assert(count[0]>0 && count[1]>0 && count[0]<=150 && count[1]<=150, "frame budget");
}

