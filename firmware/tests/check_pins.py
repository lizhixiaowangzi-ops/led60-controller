"""Run from workspace root with the saved LCEDA snapshots available."""
import json, re
from pathlib import Path

# 只读取已保存的网表和 PCB 快照，不连接 EDA。硬件变更后需要先更新这两个文件。
board = Path(__file__).resolve().parents[1]
root = board.parent
source = (board / "include/board.h").read_text(encoding="utf8")
sch = json.loads((root / "outputs/3pin-netlist.json").read_text(encoding="utf-8-sig"))
pcb = json.loads((root / "work/pc4.json").read_text(encoding="utf-8-sig"))
u3 = next(t for t in sch["components"].values() if t["props"]["Designator"]=="U3")
pad = {(r,str(p)):net for r,p,net,*_ in pcb["pins"]}
gpio = {}
# 先按 U3 焊盘号对照原理图和 PCB，再把网络名称映射到 GPIO 编号。
for p, pin in u3["pinInfoMap"].items():
    if not pin["net"]: continue
    assert pad["U3",p]==pin["net"], (p, pin)
    name=pin["name"]
    if name=="SENSOR_VP": name="IO36"
    if re.fullmatch("IO[0-9]+",name): gpio[pin["net"]]=int(name[2:])
# 从 board.h 读取实际配置，既检查单个引脚，也检查 PWM 和灯带数组的顺序。
for field,net in dict(arm="ARM",armOk="ARM_OK",clearOC="OC_RST",adc="I_ADC",key="KEY_CFG",pdScl="PD_SCL",pdSda="PD_SDA").items():
    assert int(re.search(r"\b"+field+r"=(\d+)",source)[1])==gpio[net], field
for field,nets in [("pwm","RED GRN BLU CW1 WW1 CW2 WW2"),("pixels","PIX1 PIX2 RGB_IO")]:
    actual=list(map(int,re.search(field+r"\[\]=\{([^}]+)",source)[1].split(",")))
    assert actual==[gpio[n] for n in nets.split()], field
# 按连接器脚号核对电源、地和信号，同时确认 U4 与 U10 的输出使能连接。
for ref,nets in dict(CN1="LED12 KCW2 KWW2", CN2="LED12 KCW1 KWW1", CN3="LED12 LED_GND DI2", CN4="LED12 LED_GND DI1", CN5="LED12 KRED KGRN KBLU").items():
    assert all(pad[ref,str(i)]==n for i,n in enumerate(nets.split(),1)),ref
assert pad["U4","19"]=="GND" and pad["U4","1"]=="OE_N"
assert pad["U10","1"]==pad["U10","19"]=="OE_N"
print("PASS: U3, 17 firmware GPIOs, CN1..CN5, U4/U10 OE")

