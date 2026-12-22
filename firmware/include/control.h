#pragma once
#include "board.h"
#include <string.h>
#include <stdio.h>

// 正常启动路径为 Off → Starting → Ready。出现故障进入 Fault，满足条件后经 Resetting 返回 Off。
enum class Mode { Off, Starting, Ready, Fault, Resetting };
// 网页和串口使用枚举序号报告故障。0 正常，1 允许反馈异常，2 过流，3 驱动失败。
enum class Reason { None, Feedback, Current, Driver };
// PWM 为七个通道的等级。strip[灯带编号][颜色] 保存 RGB 基准值，编号 0 对应 CN4，1 对应 CN3。
struct Outputs {
    uint8_t pwm[7];
    uint8_t strip[2][3];
    // 模式 0 纯色、1 彩虹、2 追光、3 呼吸。started 记录每路动画单独的起始毫秒数。
    uint8_t effect[2], speed[2];
    uint32_t started[2];
};
// 控制器不直接访问引脚。sample() 接收测量，command() 接收指令，主循环负责执行结果。
struct Controller {
    Mode mode=Mode::Off;
    Reason reason=Reason::None;
    Outputs output{};
    bool changed=false;
    // since 记录启动或复位的开始时间，lastSet 记录解锁或最后一次成功调光的时间。
    uint32_t since=0, lastSet=0;
    unsigned over=0;
    int ma=0;
    bool quiet=false;

    bool armed() const { return mode==Mode::Starting || mode==Mode::Ready; }
    // 清空全部通道和动画。普通 off 保留已锁定的故障，防止通过关灯绕过复位检查。
    void stop(Reason why=Reason::None) {
        output=Outputs{};
        changed=true;
        over=0;
        if(why!=Reason::None) reason=why;
        mode=reason==Reason::None ? Mode::Off : Mode::Fault;
    }
    // Invoked on the control task only. All API clients share the same interlocks.
    // feedback 来自 ARM_OK，mv 是 I_ADC 的毫伏读数。只有关断且反馈为低时才允许用静态门槛判断安静状态。
    void sample(uint32_t now,bool feedback,int mv) {
        quiet=!armed() && !feedback && mv>=0 && mv<=board::offQuietMv;
        // 扣除零点后，用毫伏除以每安培对应的毫伏值，再换算为毫安。例：840 mV 对应约 3000 mA。
        ma=!quiet && mv>board::adcZeroMv ? (mv-board::adcZeroMv)*1000/board::mvPerAmp : 0;
        // 复位脉冲到时结束。反馈仍为高则重新锁定故障，否则保持关断，等待重新解锁。
        if(mode==Mode::Resetting) {
            if(now-since>=board::clearMs) {
                reason=Reason::None;
                stop(feedback ? Reason::Feedback : Reason::None);
            }
            return;
        }
        if(!armed()) {
            if(mode==Mode::Off && feedback) stop(Reason::Feedback);
            return;
        }
        // 连续三次达到门槛才触发软件保护，中途低于门槛就重新计数。采样延时使它无法替代硬件保护。
        over=ma>=board::tripMa ? over+1 : 0;
        if(over>=3){ stop(Reason::Current); return; }
        // 启动留出稳定时间。进入 Ready 后一旦反馈丢失就撤销输出。
        if(mode==Mode::Starting && now-since>=board::settleMs) {
            if(!feedback){stop(Reason::Feedback);return;}
            mode=Mode::Ready;
            changed=true;
        }
        if(mode==Mode::Ready && !feedback) stop(Reason::Feedback);
        if(now-lastSet>=board::timeoutMs) stop();
    }
    // Numeric arguments are unsigned decimal, strictly bounded, no trailing text.
    // 严格读取指定数量的十进制整数，每个数先限制在 0–255。调光上限在 command() 中另外校验。
    static bool values(const char* s,uint8_t* dst,unsigned count) {
        for(unsigned i=0;i<count;i++) {
            if(*s<'0'||*s>'9')return false;
            int x=0;
            do { x=x*10+(*s++-'0'); if(x>255)return false; } while(*s>='0'&&*s<='9');
            dst[i]=x;
            if(i+1<count && *s++!=' ')return false;
        }
        return !*s;
    }
    // local 只在本地串口调用时为真。网络可以关断和调光，不能解锁或清除故障。
    bool command(const char* s,uint32_t now,bool local) {
        if(!strcmp(s,"off")){stop();return true;}
        if(!strcmp(s,"clear") && local && mode==Mode::Fault && reason!=Reason::Driver && quiet){
            mode=Mode::Resetting;since=now;return true;
        }
        if(!strcmp(s,"arm") && local && mode==Mode::Off && quiet) {
            quiet=false;
            mode=Mode::Starting;since=lastSet=now;return true;
        }
        if(mode!=Mode::Ready)return false;
        // 先改副本，全部参数合法才整体提交。这样即使最后一个通道越界，也不会部分改变输出。
        Outputs next=output;
        if(!strncmp(s,"pwm ",4)){
            if(!values(s+4,next.pwm,7))return false;
        }else if(!strncmp(s,"pix1 ",5)||!strncmp(s,"pix2 ",5)){
            // pix1、pix2 的第 4 个字符是端口号。改纯色时取消这一条灯带的动画。
            unsigned p=s[3]-'1';
            if(!values(s+5,next.strip[p],3))return false;
            next.effect[p]=next.speed[p]=0;
            next.started[p]=0;
        }else if(!strncmp(s,"fx1 ",4)||!strncmp(s,"fx2 ",4)){
            unsigned p=s[2]-'1';
            // fx1 / fx2 后依次为模式、速度、红、绿、蓝。速度单独限制在 1–100。
            uint8_t args[5];
            if(!values(s+4,args,5) || args[0]<1 || args[0]>3 ||
               args[1]<1 || args[1]>100)return false;
            next.effect[p]=args[0];
            next.speed[p]=args[1];
            next.started[p]=now;
            memcpy(next.strip[p],args+2,3);
        }else return false;
        for(auto v:next.pwm)if(v>board::maxLevel)return false;
        for(auto &rgb:next.strip)for(auto v:rgb)if(v>board::maxLevel)return false;
        output=next;changed=true;lastSet=now;
        return true;
    }
    const char* state() const {
        switch(mode) {
        case Mode::Off:return "OFF";
        case Mode::Starting:return "STARTING";
        case Mode::Ready:return "READY";
        case Mode::Resetting:return "RESETTING";
        default:return "FAULT";
        }
    }
};
