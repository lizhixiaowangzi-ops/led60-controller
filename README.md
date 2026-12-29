# LED60 · 幻彩灯带控制器

**USB-C PD 供电的双路 WS2815 与七通道 PWM 控制器，附嘉立创 EDA 工程、ESP32 固件和 M3 外壳。**

[项目介绍](https://lizhixiaowangzi-ops.github.io/led60-controller/) · [交互式 3D 装配](https://lizhixiaowangzi-ops.github.io/led60-controller/preview.html) · [PCB 图](#pcb-三维视图) · [原理图](#原理图) · [外壳装配说明](enclosure/v3/打印与装配.txt)

![M3 外壳和透明亚克力盖板](docs/images/v3-Assembly.png)

当前版本为 **M3 样机设计**。PCB 和外壳完成文件检查，实际打印、闭壳温升、短路保护与无线性能等待样机验证。

| 项目 | 当前设计 |
|---|---|
| 主控 | ESP32-WROVER-E，Wi-Fi 热点或局域网控制 |
| 电源 | CH224A 请求 20 V，TX4138 降压至 12 V |
| 幻彩 | CN4、CN3 两路 12 V WS2815，三线接口 |
| PWM | RGB 加两组冷暖白，共七路 |
| PCB | 60 × 60 mm，四层，三个 Ø3.2 mm 非金属化安装孔 |
| 外壳 | 70 × 68 × 27.6 mm，M3 热熔螺母和滑入式 2 mm 透明亚克力 |
| 调试 | 网页预览和控制、USB 串口，现有固件 2.8 A 软件关断 |

## 硬件图册

点击图片可查看高清原图。四页[矢量原理图](hardware/schematic)可单独下载。

### PCB 三维视图

| 元件面 | 背面 |
|---|---|
| [![元件面](docs/images/3D-Top.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/3D-Top.png) | [![背面](docs/images/3D-Bottom.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/3D-Bottom.png) |

### PCB 四层布线

| L1 · 顶层信号 | L2 · 信号与电源 |
|---|---|
| [![L1 · 顶层信号](docs/images/L1-Top.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/L1-Top.png) | [![L2 · 信号与电源](docs/images/L2-Signal-Power.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/L2-Signal-Power.png) |

| L3 · 地平面 | L4 · 电源与背面走线 |
|---|---|
| [![L3 · 地平面](docs/images/L3-GND.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/L3-GND.png) | [![L4 · 电源与背面走线](docs/images/L4-Bottom.png)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/L4-Bottom.png) |

### 原理图

> 图纸对应仓库中的 M3 版工程。第 04 页的 C136、C139 标为 100 nF，后续样机设计已改用 10 nF。

| 01 · USB-C PD 与 12 V 降压 | 02 · 主控、采样与保护 |
|---|---|
| [![01 · USB-C PD 与 12 V 降压](docs/images/01_Power.png?v=641700c)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/01_Power.png?v=641700c) | [![02 · 主控、采样与保护](docs/images/02_Control.png?v=641700c)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/02_Control.png?v=641700c) |

| 03 · WS2815 与 PWM 输出 | 04 · 3.3 V 与 5 V 辅助电源 |
|---|---|
| [![03 · WS2815 与 PWM 输出](docs/images/03_Outputs.png?v=641700c)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/03_Outputs.png?v=641700c) | [![04 · 3.3 V 与 5 V 辅助电源](docs/images/04_AuxPower.png?v=641700c)](https://lizhixiaowangzi-ops.github.io/led60-controller/images/04_AuxPower.png?v=641700c) |

## 文件入口

| 资料 | 文件 |
|---|---|
| 可编辑电路工程 | [嘉立创 EDA 专业版 .epro2](hardware/LED60-M3-final.epro2) |
| 四页原理图 | [电源](hardware/schematic/01_Power.svg) · [控制](hardware/schematic/02_Control.svg) · [输出](hardware/schematic/03_Outputs.svg) · [辅助电源](hardware/schematic/04_AuxPower.svg) |
| 生产与贴装 | [Gerber](hardware/Gerber.zip) · [BOM](hardware/BOM.csv) · [贴片坐标](hardware/PickPlace-mm.csv) · [网表](hardware/LED60.net) |
| 复核 | [硬件复核](hardware/LED60-M3-review.md) · [PCB DRC 原始结果](hardware/DRC.json) |
| 固件 | [编译、接线与台架调试](firmware/README.md) |
| 外壳 | [底壳 STL](enclosure/v3/Base-breakaway.stl) · [热熔试孔 STL](enclosure/v3/Insert-test.stl) · [亚克力 DXF](enclosure/v3/Acrylic-mm.dxf) |
| 离线模型 | [GLB 下载](docs/LED60-V3.glb) · 解压打印包后打开 LED60.html |

## 接线与样机验证

CN1 和 CN2 为共正极冷暖白输出，CN3 和 CN4 按 **LED12、LED_GND、DI** 接线，CN5 按 **LED12、R、G、B** 接线。均以原理图脚号和实际插头视角核对。首次上电、串口命令和调试上限见固件说明。

![PCB 三维视图](docs/images/3D-Top.png)

## V3 外壳装配

[下载 V3 打印包及离线模型](https://github.com/lizhixiaowangzi-ops/led60-controller/raw/refs/heads/main/enclosure/v3/LED60-FDM-v3.zip) · [单独选择文件](enclosure/v3) · [在线模拟](https://lizhixiaowangzi-ops.github.io/led60-controller/preview.html)

| 后壁 SW3 推键 | 前排与侧面 XH 插拔 |
| --- | --- |
| ![推键](docs/images/v3-SW3.png) | ![插拔](docs/images/v3-Unplug.png) |

1. 两种底壳选一个，另印 [SW3.stl](enclosure/v3/SW3.stl)。带支撑版需先剪掉 9 根工艺支撑。
2. 断电安装热熔螺母。先从壳内穿入推键，再放 PCB，用三颗 M3×6 螺丝固定，确认开关松手后释放。
3. 由 PWM 一侧推入 2 mm 亚克力。两组窗口内高 15.2 mm，外高约 17.4 mm。模型中的插头、线色和按键行程仅示意，实际插拔与手感待试印，接线请核对 PCB 丝印。

[旧版底壳](enclosure/Base.stl) · [旧版分解视图](https://lizhixiaowangzi-ops.github.io/led60-controller/legacy.html) · [Three.js 许可](docs/LICENSE)
