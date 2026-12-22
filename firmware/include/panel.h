#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include "control.h"
#include "network.h"

namespace panel {
// PlatformIO 把 web/index.html 嵌入固件。这个符号指向网页内容的起始位置。
extern const char page[] asm("_binary_web_index_html_start");
// Snapshot 从主循环流向网页，Request 反向传递命令。epoch 是状态编号，time 是入队时刻。
struct Snapshot { Mode mode; Reason why; int ma; bool feedback; uint32_t epoch; Outputs output; int mv; };
struct Request { uint32_t epoch,time; char text[64]; };
struct Event { uint32_t id; char line[56]; };
// states 和 links 各只保留最新一项。commands 排队等主循环处理，events 用于传递调试记录。
static QueueHandle_t states,commands,links,events;
static TaskHandle_t worker=nullptr;

// Only fixed event labels enter the network log. Never mirror UART secrets.
// 只记录固定事件名、设备运行时间和故障码。不要把含密码的串口原文放到这里。
inline void logEvent(const char* label,int fault){
    static uint32_t seq=0;
    if(!events)return;
    Event e{++seq,{}};
    snprintf(e.line,sizeof e.line,"%lu ms  %s  fault=%d",(unsigned long)millis(),label,fault);
    xQueueSend(events,&e,0);
}
// 单独的网络任务负责连接 Wi-Fi、处理 HTTP 和维护最近 8 条事件，不能直接操作 ARM 或灯带。
inline void task(void*){
    WebServer web(80);
    const char *keys[]={"X-LED60"};
    web.collectHeaders(keys,1);
    String token;
    bool lan=false;
    static Event history[8]{};
    unsigned head=0;
    // 热点靠随机 Wi-Fi 密码限制接入，网页使用固定请求头。局域网使用串口打印的临时口令。
    // HTTP 没有加密，局域网模式仅用于可信网络。
    auto authorized=[&](){
        web.sendHeader("Cache-Control","no-store");
        if(token.length() && web.header("X-LED60")==token)return true;
        web.send(401,"text/plain","key required");return false;
    };
    web.on("/",HTTP_GET,[&](){
        web.sendHeader("Cache-Control","no-store");
        web.sendHeader("X-Frame-Options","DENY");
        web.send_P(200,"text/html; charset=utf-8",page);
    });
    // 只查看最新快照，不取走它。每条幻彩数据的顺序为红、绿、蓝、模式、速度。
    web.on("/status",HTTP_GET,[&](){
        if(!authorized())return;
        Snapshot s{};
        if(!xQueuePeek(states,&s,0)){web.send(503,"text/plain","starting");return;}
        Controller c;c.mode=s.mode;
        char buf[400];
        const auto &o=s.output;
        const auto &p=o.pwm;
        snprintf(buf,sizeof buf,"{\"mode\":\"%s\",\"ma\":%d,\"ok\":%d,\"fault\":%d,\"epoch\":%lu,"
            "\"mv\":%d,\"net\":\"%s\",\"count\":[%u,%u],"
            "\"pwm\":[%d,%d,%d,%d,%d,%d,%d],\"pix1\":[%d,%d,%d,%d,%d],\"pix2\":[%d,%d,%d,%d,%d],\"events\":[",
            c.state(),s.ma,s.feedback,int(s.why),(unsigned long)s.epoch,s.mv,lan?"LAN":"AP",
            board::count[0],board::count[1],p[0],p[1],p[2],p[3],p[4],p[5],p[6],
            o.strip[0][0],o.strip[0][1],o.strip[0][2],o.effect[0],o.speed[0],
            o.strip[1][0],o.strip[1][1],o.strip[1][2],o.effect[1],o.speed[1]);
        String body;body.reserve(1024);body+=buf;
        // head 指向下一次写入位置，从这里循环读取能按先旧后新的顺序输出，空记录跳过。
        bool comma=false;
        for(unsigned i=0;i<8;i++){
            const Event &e=history[(head+i)%8];
            if(!e.id)continue;
            snprintf(buf,sizeof buf,"%s[%lu,\"%s\"]",comma?",":"",(unsigned long)e.id,e.line);
            body+=buf;comma=true;
        }
        body+="]}";
        web.send(200,"application/json",body);
    });
    // 先在临时控制器中检查格式和权限。实际执行前主循环还会重新检查状态和命令有效期。
    web.on("/command",HTTP_POST,[&](){
        if(!authorized())return;
        Request r{};Snapshot s{};
        String msg=web.arg("plain");
        if(msg.length()>=sizeof r.text || msg.length()!=strlen(msg.c_str()) || !xQueuePeek(states,&s,0)){
            web.send(400,"text/plain","invalid");return;
        }
        Controller check;check.mode=s.mode;
        if(!check.command(msg.c_str(),millis(),false)){web.send(409,"text/plain","denied");return;}
        r.epoch=s.epoch;r.time=millis();msg.toCharArray(r.text,sizeof r.text);
        // 关断请求优先放队首。202 表示已排队，队列已满时返回 503。
        bool sent=msg=="off"?xQueueSendToFront(commands,&r,0):xQueueSend(commands,&r,0);
        web.send(sent?202:503,"text/plain",sent?"queued":"busy");
    });
    // 本次配网信息只在运行期间使用，不主动保存到闪存。
    WiFi.persistent(false);
    Network n{};
    bool pending=false;
    for(;;){
        // 没有请求时阻塞等待。切换网络期间如果已经取到下一条请求，先处理它，不重复等待。
        if(!pending)xQueueReceive(links,&n,portMAX_DELAY);
        pending=false;
        if(n.link==Link::Close)continue;
        lan=n.link==Link::Lan;
        char key[25];
        snprintf(key,sizeof key,"%08lx%08lx%08lx",(unsigned long)esp_random(),
                 (unsigned long)esp_random(),(unsigned long)esp_random());
        bool ready=false;
        if(lan){
            // 加入路由器时最多等 18 秒。等待期间仍能收到切换或退出网络的请求。
            WiFi.mode(WIFI_STA);
            WiFi.begin(n.ssid,n.password);
            memset(n.password,0,sizeof n.password);
            uint32_t start=millis();
            while(!WiFi.isConnected() && millis()-start<18000){
                if(xQueueReceive(links,&n,pdMS_TO_TICKS(100))){pending=true;break;}
            }
            ready=!pending && WiFi.isConnected();
            if(ready)Serial.printf("LAN http://%s/  key=%s\n",WiFi.localIP().toString().c_str(),key);
        }else{
            // 直连模式最多允许一台客户端，开放 5 分钟。这个计时与灯光自动关断相互独立。
            WiFi.mode(WIFI_AP);
            ready=WiFi.softAP("LED60-Setup",key,1,false,1);
            if(ready)Serial.printf("AP LED60-Setup password=%s http://%s/ 300s\n",key,WiFi.softAPIP().toString().c_str());
        }
        if(ready){
            token=lan?key:"panel";
            web.begin();
            uint32_t start=millis();
            // 局域网连接丢失或热点超时后结束服务。再次请求热点时，若原来就是热点则关闭。
            while(lan?WiFi.isConnected():millis()-start<300000){
                if(xQueueReceive(links,&n,0)){
                    pending=lan || n.link!=Link::ToggleAP;
                    break;
                }
                Event e;
                while(xQueueReceive(events,&e,0)){history[head]=e;head=(head+1)%8;}
                web.handleClient();vTaskDelay(pdMS_TO_TICKS(4));
            }
            web.stop();token="";
        }else if(!pending)Serial.println("Network connection failed");
        if(lan)WiFi.disconnect(true,true);
        else WiFi.softAPdisconnect(true);
        Serial.println("Network closed");
    }
}
// 先建好所有队列再启动网络任务。任一步失败都会返回 false，本地控制仍可单独工作。
inline bool begin(){
    states=xQueueCreate(1,sizeof(Snapshot));
    commands=xQueueCreate(4,sizeof(Request));
    links=xQueueCreate(1,sizeof(Network));
    events=xQueueCreate(16,sizeof(Event));
    return states && commands && links && events &&
           xTaskCreatePinnedToCore(task,"web",10240,nullptr,1,&worker,0)==pdPASS;
}
}
