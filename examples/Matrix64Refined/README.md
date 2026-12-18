# Matrix64 精修版

[嘉立创 EDA 工程](Matrix64Refined.eprj3) · [原理图](sch/Matrix64Refined/Controller.esch2) · [PCB](pcb/Matrix64Refined.epcb2) · [焊接对照图](Assembly.png) · [走线图](Routing.png) · [裸板打样包](fab/Matrix64Refined-Gerber.zip)

STM32F103C8T6 以 3.3 V 直驱 64 × 32、1/16 扫描的 HUB75 屏。沿用 Compact 的 36.83 × 30.48 mm 双层板框、安装孔、接口位置和针序。**U4 改用五脚 ME6231C33M5G**，焊接前核对完整型号和 1 脚方向。

## 走线

[![顶层和底层走线](Routing.png)](Routing.png)

- 六路 RGB 和 OE 从主控左侧及上侧扇出，顶层直达 J1。四路 SPI 从主控下侧引出，全程走顶层。
- A–D、CLK 和 LAT 各换层一次，在底层并行接入 J1。晶体和负载电容放在主控正上方，OSC_IN 和 OSC_OUT 全程走顶层。
- 相比 Compact，信号过孔从 21 个降到 9 个，电源过孔从 8 个降到 2 个，接地过孔从 3 个增至 12 个。总过孔从 32 个降到 23 个。

## 接线

从元件面看，J1 在左，J2 在下，J3 和 J4 在右。右侧两个安装孔直径 3.20 mm，孔距 24.13 mm。

- **J1 接屏幕输入。** 左上方为第 1 脚。1–8 脚依次为 R0、G0、B0、GND、R1、G1、B1、GND，六路 RGB 对应 PA0–PA5。9–16 脚依次为 A、B、C、D、CLK、LAT、OE、GND，七路信号对应 PB6、PB5、PB4、PB3、PA15、PB7、PB0。
- **J2 接 3.3 V SPI 主机。** 从左到右为 NSS、SCK、MISO、MOSI、GND，对应 PB12–PB15 和地。第 1 脚 GND 在右侧。
- **J3 接 SWD。** 从上到下为 3V3 参考、SWDIO、SWCLK、GND。固件关闭 JTAG，保留 SWD，释放 PA15、PB3 和 PB4。
- **J4 接稳压 5 V。** 上方第 2 脚为正，下方第 1 脚为地。屏幕单独供电，与控制板共地。换屏时核对 3.3 V 输入门限、屏端上拉电压和 J1 第 8 脚定义。

## 手焊与选料

[![元件面焊接对照图](Assembly.png)](Assembly.png)

[A4 焊接定位图](Matrix64Refined-Print.pdf)含元件面放大图、原尺寸板图和 U4 脚位。打印时选择实际大小（100%），用直尺核对页脚 50 mm 校准线。

建议先焊贴片件，最后装 J1–J4。R2 左侧焊盘边缘到 J1 外框丝印中心线约 0.90 mm，先装简牛座会压缩烙铁操作空间。

- **U1** 的第 1 脚在右上角。**U4** 使用 [ME6231C33M5G](https://item.szlcsc.com/datasheet/ME6231C33M5G/641819.html)（C610253，SOT-23-5）。三脚一侧朝右，丝印圆点标出右下方的 1 脚。1 脚 VIN 接 5 V，右中 2 脚 VSS 接地，右上 3 脚 CE 接 5 V 常开。左上 4 脚 NC 悬空，左下 5 脚 VOUT 输出 3.3 V。
- [微盟数据手册](https://atta.szlcsc.com/upload/public/pdf/source/20200812/C610253_F12F3AE40CAC8D0AFC2873642595258F.pdf)给出的 SOT-23-5 封装耗散上限为 0.60 W（25 ℃）。5 V 降到 3.3 V、输出 500 mA 时，仅压差损耗即达 0.85 W。U4 只给控制电路供电。输入 C9 与输出 C10 采用 10 µF X5R 或 X7R，核对直流偏压下的有效容量。
- 阻容均为 0603，正面丝印标出位号和值。R1–R3 为 10 kΩ。C1–C4、C13 为 100 nF，C5 为 1 µF，C6、C9、C10 为 10 µF，C11、C12 为 18 pF，建议用 C0G。

## 晶体与启动

[![精修版原理图](Controller.png)](Controller.png)

X1 采用 3225 四脚无源晶体，1、3 脚接 OSC_IN、OSC_OUT，2、4 脚接地。以下两款标称负载均为 12 pF，按两颗 18 pF 串联等效 9 pF、寄生电容约 3 pF 估算。其他晶体需按额定负载重新计算 C11、C12。

- 默认 [8 MHz X32258MOB4SI](https://item.szlcsc.com/datasheet/X32258MOB4SI/2777872.html)（C2682775）。目标 72 MHz 时，HSE 不分频，PLL ×9。
- 可选 [12 MHz X322512MOB4SI](https://item.szlcsc.com/datasheet/X322512MOB4SI/71663.html)（C70565）。目标 72 MHz 时，HSE 不分频，PLL ×6。

同步设置固件的 `HSE_VALUE`。复位时 R3 上拉低有效的 OE，待行选与数据锁存完成后再使能显示。

## 打样与验证

[Gerber ZIP](fab/Matrix64Refined-Gerber.zip) 供裸板打样。[BOM](fab/BOM.csv) 和 [坐标文件](fab/CPL.csv) 含 17 个贴片件、4 个插件。采购前补选通用阻容料号，复核 J1–J4 的型号、方向和封装（C3406、C50950、C492403、C2883961）。

嘉立创 EDA 专业版 4.1.128 重开工程后，PCB DRC 为 0，飞线为 0。原理图无错误，保留一组 J1–J4 的 [ATTRMATCHCODE 警告](fab/DRC.json)。[逐脚网表](fab/Netlist.csv)含 21 个器件、112 个引脚、26 个有效网络和 16 个未连接引脚。原理图、PCB、[IPC-D-356A](fab/Matrix64Refined.356a) 与 Gerber 包内飞针数据逐脚相符。随附打样包中 GTL、GBL 的 `Copper Areas` 分别为 65 和 24，与重建双面铺铜后的结果一致。修改后自行导出时，先重建双面铺铜，再检查顶、底铜层。

本版尚未打样。首板先测 3.3 V 输出、晶体起振与系统时钟，再接屏验证复位消隐和实际排线下的显示稳定性。
