# LED60 · 幻彩灯带控制器

**USB-C PD 供电的双路 WS2815 与七通道 PWM 控制器，附嘉立创 EDA 工程、ESP32 固件和 M3 外壳。**

[项目介绍](https://lizhixiaowangzi-ops.github.io/led60-controller/) · [交互式 3D 装配](https://lizhixiaowangzi-ops.github.io/led60-controller/preview.html) · [原理图](hardware/schematic) · [外壳装配说明](enclosure/装配与打印说明.txt)

![M3 外壳和透明亚克力盖板](docs/Closed.png)

当前版本为 **M3 样机设计**。PCB 和外壳完成文件检查，实际打印、闭壳温升、短路保护与无线性能等待样机验证。

| 项目 | 当前设计 |
|---|---|
| 主控 | ESP32-WROVER-E，Wi-Fi 热点或局域网控制 |
| 电源 | CH224A 请求 20 V，TX4138 降压至 12 V |
| 幻彩 | CN4、CN3 两路 12 V WS2815，三线接口 |
| PWM | RGB 加两组冷暖白，共七路 |
| PCB | 60 × 60 mm，四层，三个 Ø3.2 mm 非金属化安装孔 |
| 外壳 | 70 × 68 × 27.5 mm，M3 热熔螺母和滑入式 2 mm 透明亚克力 |
| 调试 | 网页预览和控制、USB 串口，现有固件 2.8 A 软件关断 |

## 文件入口

| 资料 | 文件 |
|---|---|
| 可编辑电路工程 | [嘉立创 EDA 专业版 .epro2](hardware/LED60-M3-final.epro2) |
| 四页原理图 | [电源](hardware/schematic/01_Power.svg) · [控制](hardware/schematic/02_Control.svg) · [输出](hardware/schematic/03_Outputs.svg) · [辅助电源](hardware/schematic/04_AuxPower.svg) |
| 生产与贴装 | [Gerber](hardware/Gerber.zip) · [BOM](hardware/BOM.csv) · [贴片坐标](hardware/PickPlace-mm.csv) · [网表](hardware/LED60.net) |
| 复核 | [硬件复核](hardware/LED60-M3-review.md) · [PCB DRC 原始结果](hardware/DRC.json) |
| 固件 | [编译、接线与台架调试](firmware/README.md) |
| 外壳 | [底壳 STL](enclosure/Base.stl) · [热熔试孔 STL](enclosure/Insert-test.stl) · [亚克力 DXF](enclosure/Acrylic-mm.dxf) |
| 离线模型 | [GLB 下载](docs/LED60-Assembly.glb)，下载仓库后双击 docs/preview.html |

## 接线与样机验证

CN1 和 CN2 为共正极冷暖白输出，CN3 和 CN4 按 **LED12、LED_GND、DI** 接线，CN5 按 **LED12、R、G、B** 接线。均以原理图脚号和实际插头视角核对。首次上电、串口命令和调试上限见固件说明。

![PCB 三维视图](docs/images/3D-Top.png)

## 外壳装配

先用试孔条验证热熔嵌件配合。底壳采用三颗 M3×6 螺钉固定 PCB，盖板从 RGB 和冷暖白接口所在的一端推入。首件需要用实际 USB 插头和线束确认开口。零件的详细尺寸见装配说明。

![外壳装配分解](docs/images/Exploded.png)

模型页面使用 Three.js，许可见 [docs/LICENSE](docs/LICENSE)。
