---
name: device-vision
description: "USE when need to look at the target board through a USB camera, or tell whether something on screen changed."
disable-model-invocation: true
---

# device-vision

只依赖系统里的 `ffmpeg` 和 `python3`。脚本只抓帧，不替 agent 判断画面。

先想清楚要回答哪个问题，再选工作流——两个入口别混：

- **现在长什么样**（亮没亮、显示了什么）：走 A 单张，直接看图。
- **动没动、闪没闪、变的是哪里**：走 B 连拍，单帧只是素材，结论来自帧差图。
- **亮度是否一致**：固定曝光、白平衡、焦距、机位和环境光；每个目标取同样的 ROI，并保留黑场。普通 JPEG/GIF 只能报告相对观感，不能声称绝对光强一致。

录之前先确认目标没有被线缆、外壳或反光遮挡，摄像头节点确实可用；先拍一张定位，再开始正式连拍。会改变曝光、HDR、夜景或美颜的自动功能要关闭或记录。

## A. 看一眼：单张

```bash
python3 skills/device-vision/scripts/capture.py --list   # 先看哪个设备可用
python3 skills/device-vision/scripts/capture.py          # Linux 自动挑设备；输出路径打在 stdout
python3 skills/device-vision/scripts/capture.py --device /dev/video2
```

抓完用 `read_image` 看图。这一路的成败全在构图：画面糊多半是对焦没收敛或机位太近，先挪机位。只关心板子上一小块时用 `--crop 400:300:440:200`（`w:h:x:y`，原始像素）框住再看。

## B. 盯变化：连拍 + 帧差

```bash
python3 skills/device-vision/scripts/capture.py --fps 5 --seconds 4 --out-dir /tmp/look1
# frame_001.jpg … frame_020.jpg；--fps 与 --seconds 必须一起给。不给 --out-dir 写系统临时目录
ffmpeg -v error -y -i /tmp/look1/frame_%03d.jpg -vf "tblend=all_mode=difference,format=gray,lutyuv=y='clip(val*8,0,255)',scale=320:180,tile=5x4" -frames:v 1 /tmp/look1/diff.png
```

`tile` 行数 = 帧数 ÷ 5 向上取整（20 帧 = `5x4`），不满的空格是黑的。数格从左到右、从上到下，每行 5 格，图上没有网格线和编号，数错一格就全错。第 k 格 = 第 k+1 帧与第 k 帧的差（首格起 `frame_002` vs `frame_001`），共"帧数−1"格；只在某一帧出现的闪会同时亮相邻两格（出现、消失各一格）。每格差放大 8 倍。`read_image` 看 `diff.png` 判断：

- 全黑：没变。
- 局部亮：那个位置变了，格子里的相对位置就是画面里的相对位置。
- 整片发白：相机在晃或对焦在变，不能定位，重拍；别拿它当"灯在闪"。
- 慢变（每帧一点点）相邻帧差看不出，改比首末两帧（`blend=all_mode=difference` 比一次，同样放大）。
- 帧率决定能看见多快的闪：5 fps 抓不到比这更快的闪烁，要怀疑时先说明这个上限。

## 踩过的坑

- 设备号不固定：`/dev/video0` 可能是 OBS Virtual Camera（抓不了），`/dev/video3` 可能是 metadata 节点。先看 `--list` 标"可用"的。`--list` 和 `auto` 只问能力不开流，指示灯不亮；真正抓帧时灯会亮。
- 脚本已丢弃开头 2 秒（自动曝光收敛期），之后前几帧仍可能整体变亮，B 路别当成灯在闪，A 路别拿第一张就下结论。
- `Device or resource busy`：摄像头被别的东西占着，等一会儿重试。"可用"只代表有采集能力，不代表没被占用。
- 跨次运行整体亮度会漂，只在同一批帧内比，不要跨批比绝对亮度。
- 小灯在整幅画面里看不出来：B 路先 `--crop` 框住它再连拍，或 A 路直接放大那一块看原图。
- 只有 Linux 实测过（auto 挑设备、按能力探测）。macOS / Windows 先 `--list`，把设备名原样传 `--device`：Windows 形如 `video=HD Camera`，macOS 是序号或设备名。

## 同步与报告

需要验证外部事件时，先启动采集，再在预热结束后触发事件；串口或命令的回执要和帧目录一起保存。不要用“我发过命令”代替“板子确认收到”。

动图只用于展示，不能用来测真实频率；频率应从原始连拍逐帧统计。报告把“设备设定值”和“相机观察值”分开写：代码给出的 RGB、节拍、像素顺序可以精确断言；颜色、亮度一致性、过渡是否好看必须有同批画面证据。定量测量见 [`references/measurement.md`](references/measurement.md)。
