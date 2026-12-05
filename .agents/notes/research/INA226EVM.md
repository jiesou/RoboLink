# INA226 参考设计

## 官方资料

- [INA226EVM 用户指南（SBOU276）](https://www.ti.com/lit/ug/sbou276/sbou276.pdf)：包含评估板原理图、PCB 布局和 BOM（第 6 章）。TI 说明该板支持最高 10 A 测量。
- [INA226EVM Rev A 源码与设计文件（SBOC410）](https://www.ti.com/tool/download/SBOC410)：TI 官方资源入口，产品页标注为 Rev A Source Code。
- [INA226EVM 产品页](https://www.ti.com/tool/INA226EVM)：汇总用户指南、设计文件和 GUI。

## 使用边界

TI 明确说明，EVM 仅用于器件基本功能评估，其布局不是目标应用电路的参考模型，也不是 EMC 测试布局。借鉴时重点查看分流器的 Kelvin 取样、输入滤波、INA226 周边连接和布局示意；不要直接照搬大电流铜箔、板框或布局。项目通道使用 25 mΩ 分流器，需按本项目电流、压降和热耗重新核算。

资料来源：Texas Instruments，SBOU276（2023 年 1 月）及 INA226EVM 产品页。
