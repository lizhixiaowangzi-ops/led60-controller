#include "effects.h"
#include "network.h"
#include <assert.h>
// 模拟两路独立运行。起始时间靠近 32 位计数上限，覆盖 millis() 回绕场景。
static void testEffects(){
    Controller c;
    uint32_t t=0xffffff00u;
    assert(!c.command("fx1 1 50 4 0 0",t,false));
    c.sample(t,false,0);
    assert(c.command("arm",t,true));
    t+=65;
    c.sample(t,true,0);
    assert(c.command("fx1 1 100 0 0 32",t,false));
    assert(c.command("fx2 2 1 2 4 6",t,true));
    assert(effects::pixel(c.output,0,0,t).r==32);
    assert(effects::pixel(c.output,1,0,t).b==6);
    assert(effects::pixel(c.output,1,board::count[1]/2,t).b==0 || board::count[1]==1);
    // 错误的模式、速度、亮度或参数数量都应拒绝，并保持原来的灯效和超时起点。
    const char *invalid[]={"fx1 0 1 1 1 1","fx1 4 1 1 1 1","fx1 1 0 1 1 1",
        "fx1 1 101 1 1 1","fx1 1 50 33 0 0","fx2 2 50 0 0","fx3 1 1 1 1 1"};
    for(auto cmd:invalid)assert(!c.command(cmd,t+10,false));
    assert(c.lastSet==t && c.output.effect[0]==1 && c.output.effect[1]==2);
    for(unsigned dt=0;dt<40000;dt+=31){
        for(unsigned p=0;p<2;p++)for(unsigned i=0;i<board::count[p];i++){
            auto v=effects::pixel(c.output,p,i,t+dt);
            assert(v.r<=32 && v.g<=32 && v.b<=32);
        }
    }
    assert(c.command("pix1 0 3 2",t,false));
    assert(!c.output.effect[0] && c.output.effect[1]==2);
    assert(effects::pixel(c.output,0,0,t+987).g==3);
    assert(c.command("fx2 3 1 32 2 8",t,false));
    assert(effects::pixel(c.output,1,0,t).r==0);
    assert(effects::pixel(c.output,1,0,t+5000).r==32);
    assert(effects::pixel(c.output,1,0,t+10000).r==0);
    c.sample(t+board::timeoutMs,true,0);
    assert(c.mode==Mode::Off && !c.output.effect[1] && !c.output.strip[1][0]);
}
int main(){
    // 检查网络名和密码的分隔方式及长度边界，不连接真实 Wi-Fi。
    panel::Network n{};
    assert(!panel::credentials(n,"|12345678"));
    assert(!panel::credentials(n,"abc|short"));
    assert(!panel::credentials(n,"abc"));
    assert(!panel::credentials(n,"123456789012345678901234567890123|12345678"));
    assert(panel::credentials(n,"My WiFi|test|1234"));
    assert(n.link==panel::Link::Lan && !strcmp(n.ssid,"My WiFi") && !strcmp(n.password,"test|1234"));
    testEffects();
    Controller c;
    // 没有取得静态采样之前不能解锁。随后检查静态电压过高、网络解锁和启动期间调光。
    assert(!c.command("arm",0,true));
    c.sample(0,false,200);
    assert(!c.command("arm",0,true));
    c.sample(0,false,70);
    assert(!c.armed() && !c.command("pwm 1 2 3 4 5 6 7",0,true));
    assert(!c.command("arm",0,false));
    assert(c.command("arm",1,true));
    assert(!c.command("pix1 1 2 3",20,false));
    c.sample(61,true,0);
    assert(c.mode==Mode::Ready);
    assert(c.command("pwm 1 2 3 4 5 6 7",62,false));
    assert(c.output.pwm[6]==7);
    assert(c.command("pix2 32 0 0",62,true));
    assert(!c.command("pix2 33 0 0",63,true));
    assert(!c.command("pix2 -1 0 0",63,true));
    assert(!c.command("pix2 0 0",63,false));
    assert(!c.command("pix2 0 0 0x",63,false));
    assert(!c.command("pix1 256 0 1",63,true));
    assert(c.output.strip[1][0]==32);
    assert(c.command("fx1 2 50 4 4 4",65,false));
    // 模拟连续三次过流读数，验证锁定故障并清空所有输出。随后检查只能从本地发起复位。
    for(int i=0;i<3;i++)c.sample(70+i*5,true,840);
    assert(c.ma==3000 && c.reason==Reason::Current && !c.armed());
    assert(c.output.pwm[6]==0 && c.output.strip[1][0]==0 && !c.output.effect[0]);
    assert(c.command("off",85,false) && c.mode==Mode::Fault);
    assert(!c.command("clear",86,true));
    c.sample(90,false,0);
    assert(!c.command("clear",91,false));
    assert(c.command("clear",92,true));
    c.sample(111,false,0);assert(c.mode==Mode::Resetting);
    c.sample(112,false,0);assert(c.mode==Mode::Off);
    assert(c.command("arm",120,true));
    c.sample(180,false,0);assert(c.reason==Reason::Feedback);
    assert(!c.command("arm",181,true));
    // 跨越计时器回绕测试空闲关断，再模拟已就绪时 ARM_OK 突然消失。
    Controller d;
    d.sample(0,false,0);
    uint32_t t=0xfffffff0;
    assert(d.command("arm",t,true));
    d.sample(t+65,true,0);assert(d.mode==Mode::Ready);
    d.sample(t+board::timeoutMs,true,0);assert(d.mode==Mode::Off);
    Controller e;
    e.sample(0,false,0);
    e.command("arm",0,true);e.sample(65,true,0);e.sample(70,false,0);
    assert(e.reason==Reason::Feedback);
    puts("LED60 controller tests passed");
}
