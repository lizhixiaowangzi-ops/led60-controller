#pragma once
#include "control.h"

// 逐颗计算灯珠颜色，不操作硬件。网页 draw() 做近似预览，实际发送的颜色由这里决定。
namespace effects {
struct RGB { uint8_t r,g,b; };
// 把颜色乘以 0–255 的亮度系数。整数除法前加 127 用于四舍五入。
inline uint8_t scale(unsigned v,unsigned fraction){
    return (v*fraction+127)/255;
}
// p 为灯带编号，index 从第一颗的 0 开始。整条灯带共用同一个 now，避免一帧内时间不一致。
inline RGB pixel(const Outputs &o,unsigned p,unsigned index,uint32_t now){
    const auto &c=o.strip[p];
    if(!o.effect[p])return {c[0],c[1],c[2]};
    // 0.1 to 2.575 cycles per second. Reduce elapsed time before multiplication.
    // 一圈分成 6 × 256 = 1536 步。周期为 40000 ÷ (速度 + 3) 毫秒。
    // 先对经过时间取余，避免长时间运行后乘法溢出。速度 1 时一圈为 10 秒。
    unsigned phase=(((now-o.started[p])%40000)*(o.speed[p]+3)%40000)*1536/40000;
    // 把物理灯珠位置换算成相位。trail 表示落后于光点的距离，额外加一圈避免无符号数下溢。
    unsigned pos=index*1536/board::count[p];
    unsigned trail=(phase+1536-pos)%1536;
    if(o.effect[p]==1){
        // 彩虹使用 RGB 最大值作为峰值。六段依次从红过渡到黄、绿、青、蓝、品红，再回到红。
        unsigned peak=c[0];
        if(c[1]>peak)peak=c[1];
        if(c[2]>peak)peak=c[2];
        uint8_t hi=peak, up=scale(peak,trail%256), down=hi-up;
        switch(trail/256){
            case 0:return {hi,up,0};
            case 1:return {down,hi,0};
            case 2:return {0,hi,up};
            case 3:return {0,down,hi};
            case 4:return {up,0,hi};
            default:return {hi,0,down};
        }
    }
    unsigned gain;
    if(o.effect[p]==2){
        // 追光尾巴占整圈的四分之一。越远越暗，其余灯珠熄灭。
        gain=trail<384 ? (384-trail)*255/384 : 0;
    }else{
        // 呼吸效果先把一圈折成往返的三角波，再用 3x² − 2x³ 平滑两端，减轻亮暗切换的突兀感。
        unsigned t=(phase<768?phase:1536-phase)*255/768;
        gain=t*t*(765-2*t)/65025;
    }
    return {scale(c[0],gain),scale(c[1],gain),scale(c[2],gain)};
}
}
