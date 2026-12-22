#include "lighting.h"
#include "panel.h"

// 程序入口从下方 setup() 开始，之后反复执行 loop()。ctl 保存控制逻辑，applyState() 把结果写到硬件。
static Controller ctl;
static bool hasPanel;
// 每次切换状态都更新编号。旧的网络调光命令不能跨越关断、重新解锁等状态变化。
static uint32_t epoch=0;
static Mode applied=Mode::Off;
static bool first=true;
static int lastMv=0;

// 状态变化或输出有修改时才刷新。关断先撤销 ARM，启动先写入零输出，驱动正常才拉高 ARM。
static void applyState(){
    bool stateChange=first||applied!=ctl.mode;
    if(!stateChange && !ctl.changed)return;
    if(stateChange)++epoch;
    // Only the control task owns the physical enable and reset pins.
    if(!ctl.armed())digitalWrite(board::arm,LOW);
    digitalWrite(board::clearOC,ctl.mode==Mode::Resetting?HIGH:LOW);
    bool good=light::ok;
    if(good && (ctl.changed || first || ctl.mode==Mode::Starting))
        good=light::write(ctl.output);
    if(good && ctl.mode==Mode::Starting)digitalWrite(board::arm,HIGH);
    // 状态灯和外接灯带使用不同使能通道。故障红、就绪绿、关闭蓝，启动和复位期间熄灭。
    if(good && stateChange){
        // U4 pin 19 is hard-wired low, independent of the strip output enable.
        good=light::status(ctl.mode==Mode::Fault?8:0,ctl.mode==Mode::Ready?6:0,ctl.mode==Mode::Off?4:0);
    }
    // 驱动失败时直接撤销使能与复位信号，并锁定驱动故障，避免再次自动启动。
    if(!good){
        digitalWrite(board::arm,LOW);
        digitalWrite(board::clearOC,LOW);
        ctl.stop(Reason::Driver);
    }
    if(stateChange||!good){
        Serial.printf("%s fault=%d\n",ctl.state(),int(ctl.reason));
        panel::logEvent(ctl.state(),int(ctl.reason));
    }
    first=false;applied=ctl.mode;ctl.changed=false;
}
// 只在 READY 刷新动态灯带，每路间隔至少 33 ms。两路轮流发送，让主循环有机会处理采样和按键。
// 动画刷新不会调用 command()，因此不会把无人操作的超时计时清零。
static void animate(uint32_t now){
    static uint32_t sent[2]{};
    static unsigned next=0;
    if(ctl.mode!=Mode::Ready)return;
    // At most one blocking frame between control loop iterations.
    for(unsigned n=0;n<2;++n){
        unsigned p=(next+n)%2;
        if(!ctl.output.effect[p] || now-sent[p]<33)continue;
        next=1-p;
        sent[p]=now;
        if(!digitalRead(board::armOk))ctl.stop(Reason::Feedback);
        else if(!light::strip(ctl.output,p,now))ctl.stop(Reason::Driver);
        applyState();
        return;
    }
}
// 输出一行通道设置，数值顺序和串口输入命令一致。
static void printLevels(const char *name,const uint8_t *values,size_t count){
    Serial.print(name);
    for(size_t i=0;i<count;++i)Serial.printf(" %u",unsigned(values[i]));
    Serial.println();
}
// 处理本地串口指令。查询和联网在此处理，调光和解锁交给控制器统一校验。
static void serialCommand(const char *cmd){
    if(!strcmp(cmd,"help")){
        Serial.println("LED60 | status | arm | off | clear | ap | wifi SSID|password | netoff");
        Serial.println("pwm R G B CW1 WW1 CW2 WW2  (CN5 CN2 CN1)");
        Serial.println("pix1 R G B (CN4) | pix2 R G B (CN3)");
        Serial.println("fx1 / fx2 MODE SPEED R G B | 1 rainbow (max RGB), 2 chase, 3 breathe | speed 1..100");
        Serial.printf("Level 0..%u | idle cutoff %u s | software trip %d mA\n",
                      unsigned(board::maxLevel),board::timeoutMs/1000,board::tripMa);
        return;
    }
    if(!strcmp(cmd,"status")){
        Serial.printf("%s ARM_OK=%d ADC=%dmV I=%dmA fault=%d\n",ctl.state(),
            digitalRead(board::armOk),lastMv,ctl.ma,int(ctl.reason));
        printLevels("pwm",ctl.output.pwm,7);
        printLevels("pix1",ctl.output.strip[0],3);
        printLevels("pix2",ctl.output.strip[1],3);
        for(unsigned i=0;i<2;i++)Serial.printf("fx%u mode=%u speed=%u\n",i+1,
            unsigned(ctl.output.effect[i]),unsigned(ctl.output.speed[i]));
        return;
    }
    // 切换网络先关断。links 只保留最新请求，实际连接工作交给 panel.h 的网络任务。
    if(!strcmp(cmd,"ap") || !strcmp(cmd,"netoff") || !strncmp(cmd,"wifi ",5)){
        panel::Network n{};
        if(!hasPanel){Serial.println("Network unavailable");return;}
        if(!strcmp(cmd,"netoff"))n.link=panel::Link::Close;
        if(!strncmp(cmd,"wifi ",5) && !panel::credentials(n,cmd+5)){
            Serial.println("Use wifi SSID|password (1..32 / 8..63 bytes)");return;
        }
        ctl.stop();applyState();
        xQueueOverwrite(panel::links,&n);return;
    }
    if(!strcmp(cmd,"arm") && !digitalRead(board::key)){Serial.println("KEY HELD");return;}
    bool accepted=ctl.command(cmd,millis(),true);
    applyState();
    panel::logEvent(accepted?"UART OK":"UART DENIED",int(ctl.reason));
    Serial.println(accepted?"OK":"DENIED");
}
// 串口按行接收，每次循环最多读 32 字节，避免连续输入占满主循环。超长或非法行整行丢弃。
static void serialInput(){
    static char line[112];static unsigned used;static bool bad;
    for(unsigned i=0;i<32 && Serial.available();i++){
        int ch=Serial.read();
        if(ch=='\r'||ch=='\n'){
            if(used&&!bad){line[used]=0;serialCommand(line);}
            else if(bad)Serial.println("INVALID");
            memset(line,0,sizeof line);used=0;bad=false;
            break;
        }
        if(ch<32||ch==127||used>=sizeof(line)-1)bad=true;
        else line[used++]=char(ch);
    }
}
// SW3 低电平表示按下。raw 是瞬时读数，held 是稳定 35 ms 后的结果。
// 确认按下即关断，持续 3 秒发一次热点切换请求，松手后才能再次触发。
static void keyInput(uint32_t now){
    static bool raw=false,held=false,fired=false;
    static uint32_t edge=0,down=0;
    bool v=digitalRead(board::key)==LOW;
    if(v!=raw){raw=v;edge=now;}
    if(v!=held && now-edge>=35){
        held=v;
        if(held){down=now;fired=false;ctl.stop();applyState();}
    }
    if(held && !fired && now-down>=3000){
        fired=true;
        if(hasPanel){panel::Network n{};xQueueOverwrite(panel::links,&n);}
    }
}
// 上电初始化。先保证 ARM 和 OC_RST 为低，再配置采样、串口、灯光驱动和网络任务。
void setup(){
    pinMode(board::arm,OUTPUT); digitalWrite(board::arm,LOW);
    pinMode(board::clearOC,OUTPUT); digitalWrite(board::clearOC,LOW);
    pinMode(board::armOk,INPUT);pinMode(board::key,INPUT);
    pinMode(board::adc,INPUT);analogReadResolution(12);
    analogSetPinAttenuation(board::adc,ADC_6db);
    Serial.begin(115200);
    // No writes to CH224A on boot. VBUS cannot be inferred from ARM_OK.
    // CH224A 由硬件电阻配置。程序没有读取 PD 协商电压，ARM_OK 也不能证明 LED12 电压正确。
    light::begin();
    applyState();
    hasPanel=panel::begin();
    Serial.println("LED60 bench v0.3.1 | type help for commands");
}
// 主循环按采样、按键、串口、网络、动画的顺序执行。网络连接在另一任务中处理。
void loop(){
    uint32_t now=millis();
    static uint32_t sampled=0;
    // 目标间隔 5 ms。无符号时间差可跨越 millis() 回绕，阻塞发送等操作可能使实际间隔变长。
    if(now-sampled>=5){
        sampled=now;
        lastMv=analogReadMilliVolts(board::adc);
        ctl.sample(now,digitalRead(board::armOk),lastMv);
        applyState();
    }
    keyInput(now);
    serialInput();
    if(hasPanel){
        panel::Request req;
        if(xQueueReceive(panel::commands,&req,0)){
            bool off=!strcmp(req.text,"off");
            // 关断请求不受过期限制。调光请求必须仍处于同一状态，且入队时间不足 500 ms。
            if(off || (req.epoch==epoch && millis()-req.time<500)){
                bool accepted=ctl.command(req.text,millis(),false);
                applyState();
                panel::logEvent(accepted?"WEB OK":"WEB DENIED",int(ctl.reason));
            }else panel::logEvent("WEB EXPIRED",int(ctl.reason));
        }
        // 把同一时刻的设置和测量值一起交给网络任务。网页无需直接读取正在变化的 ctl。
        panel::Snapshot view{ctl.mode,ctl.reason,ctl.ma,bool(digitalRead(board::armOk)),epoch,ctl.output,lastMv};
        xQueueOverwrite(panel::states,&view);
    }
    animate(millis());
    delay(1);
}
