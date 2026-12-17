# PawCloser · 凑凑

一只会放下键盘，跑到屏幕前看你的小猫。

![奶牛猫的三种姿态，从敲键盘、歪头注意到主人，到双爪扒住屏幕边缘](docs/art/tuxedo-concept.webp)

*奶牛猫概念稿，供造型和动作设计参考。运行时根据输入实时计算每个姿态。*

**当前进度｜Windows 10 / 11 x64 实时原型**　点击凑凑召唤，移动鼠标引导视线，再点一次折返。敲键为模拟演示。暂未接入摄像头、全局键盘和音频。

[25 秒 Windows 动作合集](https://github.com/Terryxtl/PawCloser/actions/runs/50054673949/artifacts/17117142868) · [重新录制](docs/PROTOTYPE.md#record) · [角色评审稿](docs/STUDY.md) · [三档桌面尺寸](docs/art/scales.svg) · [构建、操作与测试记录](docs/PROTOTYPE.md)

在 [GitHub Actions](https://github.com/Terryxtl/PawCloser/actions/workflows/build.yml) 打开对应分支的成功运行，下载 `PawCloser-Windows-x64` 并解压运行 `PawCloser.exe`。右键猫或托盘图标打开菜单，左键托盘图标可恢复位置。原型未经签名，不会安装服务或注册开机启动。

[完整开发与验收计划](docs/PLAN.md) · [美术方向](docs/PLAN.md#art) · [手势交互](docs/PLAN.md#gestures) · [性能预算](docs/PLAN.md#performance) · [交付顺序](docs/PLAN.md#roadmap)

## 目标体验 · 一次招手

你正在打字，猫跟着敲键盘。你向它勾勾食指，它先看过来，耳朵竖起，悬着的那只爪子慢慢收回。它绕过键盘跑到屏幕前，两只白爪搭在边缘。你把手指移向左边，它的视线先跟上，脑袋再转过去。你放下手，它等一会儿，自己回去上班。

## 设计约定

- **原创造型**。先打磨一只奶牛猫的眼神、体态与动作，再扩展到 11 只猫。以桌面实际显示尺寸评审。
- **连续动作**。骨骼、网格、视线、步态和尾巴实时求解。动作中途可以改向和打断，不用 GIF、序列帧或视频驱动角色。
- **摄像头可选**。首次启动关闭。只在本机识别手势，关闭即释放摄像头。拒绝权限也能正常使用键鼠和音乐功能。
- **独显优先，核显可用**。首选可用的独显，无独显或初始化失败时使用核显。以 UHD 620 级笔记本在 1080p 下流畅运行 60 FPS 为基准目标，尚待实测。

## 第一轮要验证什么

1. 同一只猫在浅色、深色和复杂壁纸上，缩小后仍能看清视线和爪子落点。
2. 从敲键、抬头、走近到折返，随机改变目标时动作没有跳变和滑步。
3. 在核显上同时运行手势识别和动画，记录帧时间、延迟及占用。

功能参考 [Clack-Clack v0.2.44](https://github.com/Chingyim/Clack-Clack/releases/tag/v0.2.44)。项目独立实现，使用原创角色、动画和声音。仓库保持私有。
