#pragma once
#include <string.h>
namespace panel {
// 由串口或按键发起的网络操作。默认值对应切换热点，Lan 为加入路由器，Close 为关闭网络。
enum class Link { ToggleAP, Lan, Close };
struct Network {
    Link link;
    char ssid[33], password[64];
};
// 输入格式为 网络名
// 密码，第一个竖线是分隔符，密码中可以继续包含竖线。
// 长度按字节计算，数组多留一字节存字符串结束符。先清零再复制，不把密码打印到日志。
inline bool credentials(Network &n,const char *args){
    const char *sep=strchr(args,'|');
    if(!sep || sep==args || sep-args>32)return false;
    const size_t len=strlen(sep+1);
    if(len<8 || len>63)return false;
    n=Network{Link::Lan,{},{}};
    memcpy(n.ssid,args,sep-args);
    memcpy(n.password,sep+1,len);
    return true;
}
}
