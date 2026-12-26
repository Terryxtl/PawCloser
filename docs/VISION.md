# P3 · 本地摄像头互动

[19 秒桌宠回放](art/gestures.mp4) · [手势与验收目标](PLAN.md#gestures) · [3D 工作台](NPR.md#workbench)

回放只渲染桌宠，输入是已确认的合成手势，不是摄像头实测。**原型可用，真人识别率、误召回、实机隐私与 UHD 620 验收仍未完成。**

`vision` 目录里有 `vision_worker.exe` 时，桌宠默认使用[原生 CPU 视觉包](VISION_CPU.md)，无需 Python。[安装包](DESKTOP.md#installer)可自带精简版。没有该文件时走下方 Python 路径。两者都在时，设 `PAWCLOSER_VISION=python` 改用 Python，设为 `cpu` 则强制 MediaPipe CPU。两者使用相同的授权和停止入口。开发调试页使用 Python 采集，也能把推理交给原生进程。

**隐私待核查**　使用公开测试图片对照时，MediaPipe 0.10.35 报告 Clearcut 连接失败。该日志未显示请求内容，无法判断传输内容，也未证明离线运行时没有联网尝试。该依赖的网络行为需在发布前复核。原生进程不加载 MediaPipe，显式关闭 ONNX Runtime 遥测，仍需独立的网络验收。

## 安装 Python 视觉包

供开发调试和核显推理使用。仅 Windows x64 的「3D 互动工作台」使用。不开摄像头不需要 Python、模型或网络。以下为一次性联网安装，在仓库根目录用 PowerShell 执行。需 Python 3.12 x64 和 `uv`。`$bin` 指向包含 `PawCloser.exe` 的目录；Visual Studio 多配置构建一般是 `build\Release`。在可信位置新建独立环境，不要复用其他项目的 `vision` 目录。

```powershell
$bin = 'build'
$vision = "$bin\vision"
uv venv --python 3.12 $vision
uv pip install --python "$vision\Scripts\python.exe" --only-binary :all: mediapipe==0.10.35 opencv-contrib-python==5.1.0.95
Copy-Item tools\vision.py "$vision\worker.py"
$url = 'https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task'
Invoke-WebRequest $url -OutFile "$vision\hand_landmarker.task"
if ((Get-FileHash "$vision\hand_landmarker.task").Hash -ne 'fbc2a30080c3c557093b5ddfc334698132eb341044ccee322ccf8bcf3607cde1') { throw 'Unexpected model' }
& "$bin\camera_win_test.exe" --model
```

最后一行需本地构建测试目标；只用空白图，不枚举或打开摄像头。启动时还会在读入模型后、初始化推理和打开设备前核对 SHA-256。更新 `tools/vision.py` 后重新复制。停止摄像头并退出后，可删除独立的 `vision` 目录。该环境不随基础程序分发，不能直接复制到另一台机器。[MediaPipe](https://github.com/google-ai-edge/mediapipe) 和 [OpenCV](https://opencv.org/license/) 主项目为 Apache-2.0；模型、wheel 附带的 FFmpeg 等第三方组件及其再分发条款需在打包前另审。

## 可选核显推理

Windows x64 的 MediaPipe Python 0.10.35 未编入 GPU 支持。安装好上面的 CPU 包后，可以加装 [ONNX Runtime DirectML](https://onnxruntime.ai/docs/execution-providers/DirectML-ExecutionProvider.html) 和 OpenCV Zoo 的 [手掌检测](https://github.com/opencv/opencv_zoo/tree/48b10fa505aeb51fbd127fc60a5c660040e823b7/models/palm_detection_mediapipe)、[手部关键点](https://github.com/opencv/opencv_zoo/tree/48b10fa505aeb51fbd127fc60a5c660040e823b7/models/handpose_estimation_mediapipe) 模型。两份模型为 Apache-2.0，打包前需一并审查运行库与模型的再分发条款。沿用前面的 PowerShell 变量，停止桌宠摄像头并退出调试服务后执行。

```powershell
uv pip install --python "$vision\Scripts\python.exe" --only-binary :all: onnxruntime-directml==1.24.4
$zoo = 'https://media.githubusercontent.com/media/opencv/opencv_zoo/48b10fa505aeb51fbd127fc60a5c660040e823b7/models'
foreach ($name in 'palm_detection_mediapipe','handpose_estimation_mediapipe') {
    $file = "${name}_2023feb.onnx"
    Invoke-WebRequest "$zoo/$name/$file" -OutFile "$vision\$file"
}
Copy-Item tools\vision.py "$vision\worker.py"
& "$vision\Scripts\python.exe" -I -B "$vision\worker.py" --check > $null
```

- 最后一行只测空白图，标准错误显示 `DirectML` 或 `MediaPipe CPU`。调试台在推理耗时上方也显示实际后端。已启动的服务需要重启。
- 桌宠和调试台使用相同策略。模型仅在本机读取并校验 SHA-256。DirectML 通过 Windows 的低功耗 GPU 偏好选择设备，适用于有兼容驱动的 DirectX 12 Intel 和 AMD 核显。实际选卡由系统决定，独立于桌宠渲染选卡。手掌检测和关键点网络在 GPU 运行，图像裁剪、坐标换算和手势判定使用 CPU。
- 缺少可选依赖、ONNX 文件不匹配、初始化或推理抛出异常时，本次会话退回 MediaPipe CPU。保留原始 `hand_landmarker.task`，它必须通过校验。驱动卡死或进程崩溃仍按桌宠超时和退出规则停用。若要对照测试，在启动程序的 PowerShell 中设置 `$env:PAWCLOSER_VISION = 'cpu'`，用 `Remove-Item Env:PAWCLOSER_VISION` 恢复自动选择，重启程序生效。
- 两种后端共用动态采样间隔和手势判定。调试页 FPS 统计最近 20 个识别样本的时间戳，预览只发送参与推理的帧。切换 GPU 不会取消限帧。两套模型及跟踪实现的关键点尤其是深度可能有差异，需分别做真人验收。

用公开的 MediaPipe 测试图验证核显路径，无需打开摄像头。此项要求 DirectML 实际启动，覆盖旋转、镜像、手部丢失与跟踪、数据包、模拟初始化失败与设备丢失。最后两项会输出预期的错误提示。

```powershell
Invoke-WebRequest 'https://storage.googleapis.com/mediapipe-assets/pointing_up.jpg' -OutFile "$bin\vision-test-pointing_up.jpg"
& "$vision\Scripts\python.exe" -B tests\vision_directml.py $vision "$bin\vision-test-pointing_up.jpg"
```

## 开启和停止

1. 右键猫或托盘 →「设置…」→「手势」。按名称选择 Windows 检测到的摄像头。只有一台时自动选用，未检测到时无法开启。不会为列出设备预先打开摄像头。先停用再换设备。可切换镜像、三档灵敏度、五项手势和呼噜声（默认静音）。
2. 选「开启摄像头（仅本次）」并确认。托盘黄色警告图标表示正在启动或采集，悬停查看状态。**左键单击托盘图标立即停止**，或在右键菜单选「立即停止摄像头」。停止后左键恢复原有的位置重置功能。全局键鼠同步需要另外授权。
3. 面向镜头，尽量让一只手完整入镜。先用食指左右移动检查镜像方向；下表的掌向均指实际掌心。默认正视角最便于观察。

| 手势 | 做法 | 预期 |
| --- | --- | --- |
| 勾手 | 指尖向上，掌心或手背朝镜头，其余三指收拢；食指从伸直开始，3 秒内两次弯曲再伸直，指根或指节弯都可以 | 眼耳先动，敲完当前键或放下鼠标，走到任务栏后面探头。再次勾手会凑近 |
| 追踪 | 只伸食指，指住约 0.3 秒后慢慢移动 | 眼睛先跟、头后转；短暂丢失保持约 0.3 秒，随后交回指针 |
| 击掌 | 在桌前或搭稳后，掌心朝镜头、四指向上伸直，停约半秒 | 盯住手掌，同侧前爪举到脸旁，亮出肉垫向前拍，回弹后收爪。落稳才切换，持续举手不连发 |
| 抚摸 | 搭稳后，掌心朝下，手掌在画面上半部中央左右慢移一个来回 | 蹭头、眯眼；可独立开启合成呼噜声 |
| 推回 | 掌心朝镜头，张手向镜头推，避免横移 | 收爪并沿回程路线走回工作台；已起步或击掌时先完成当前动作 |
| 挥手、捏合、竖拇指、剪刀手、握拳、比心、快速扑击 | 见[十二项试次](VISION_TRIALS.md#p4-十二项逐项试次) | 各做一次对应动作，做完再响应下一个请求 |

猫扒稳任务栏后，只要有互动就一直待着，停下 5 秒后折返。做手势、手在镜头前移动、在猫旁边移动鼠标都算互动；回应动作做完才开始计时。点击、菜单和手势召唤相同。双手比心默认启用，此时工作进程跟踪两只手，任一只手都能做其余手势，两只手同时做只响应一次。画面里只有一只手时，约每 0.4 秒找一次第二只手，刚丢失时逐帧找回；MediaPipe CPU 后端由其自身调度。在「手势设置」关闭比心后只跟踪一只手，更改前需先停止摄像头。旧版 `worker.py` 不认识双手模式，会启动失败，更新后请重新复制。识别以手别、位置、手掌尺度和时间间隔隔离连续动作，不能区分同一区域交替出现的同侧手。

同时像几种手势时，按这个顺序取第一个：比心、捏合、竖拇指、剪刀手、握拳、扑击或挥手、勾手、推回、击掌、抚摸、追踪。追踪排最后，别的手势正在做、刚做完或猫正在回应时都不追踪。

相近手势靠这些区别分开。**捏合**时其余三指至少伸开一指，全收着算握拳。**击掌**要停稳约半秒，左右还在动就不算。**挥手**要来回摆两次，幅度够大时一个来回即可。做完握拳、捏合等手势后约 1.5 秒内张开手不会触发击掌，挥完手停在原处也不会。

## 本机手势调试页

在 Windows x64 单配置构建目录 `build` 中安装好上面的视觉包后，双击 [tools/vision_debug.cmd](../tools/vision_debug.cmd)。它会构建 `gesture_probe` 并打开本机网页。需要已配置的 CMake 构建目录。页面依赖本地服务，直接打开 HTML 文件无法运行识别。

- 先左键单击桌宠的黄色托盘图标，释放摄像头。点「开启预览」后才会采集。部分设备不支持两个进程同时读取。
- 画面上可开关镜像、骨骼、点号和抚摸区。镜像只影响显示。定格保留当前画面和读数，动作记录仍会更新。按 Esc、停止预览或关闭标签页释放调试摄像头。「退出服务」会关闭本机服务。
- 「模型」可选桌宠、Lite、Full 或同帧对比。MediaPipe 手部模型只有 Lite 和 Full，没有 Heavy。桌宠的两个 ONNX 文件就是 Lite。「桌宠」一项优先运行 `vision_worker.exe`，没有时使用 Python 视觉包。
- 同帧对比把每帧同时交给三者，各自判定手势，骨骼按表中颜色叠加。「P4 手势」的试次另列每个模型的命中数。检出率以任一模型看到手的帧为分母。抖动是逐帧速度变化与掌宽之比，越低越稳。桌宠的耗时含约 18 ms 画面传输，不能直接与另外两者比较。
- Lite 需另外下载，文件由程序核对 SHA-256，沿用前面的 `$vision` 变量：

  ```powershell
  foreach ($name in 'palm_detection_lite','hand_landmark_lite') {
      Invoke-WebRequest "https://storage.googleapis.com/mediapipe-assets/$name.tflite" -OutFile "$vision\$name.tflite"
  }
  ```
- 从工作台开始可测试召唤到折返的完整顺序。选「已搭边」可以保持近景测试抚摸，推回后会离开近景。手势判定复用 C++ 逻辑，动作记录显示模拟工作台的响应，不操作实际桌宠。手别分数只用于表示左右手分类质量。
- [勾手实验](VISION_TRIALS.md)可分左右手各做 20 次，或做连续 30 分钟负样本观察。点击「保存统计」导出本轮文字摘要。可用 `--native-dir` 指向单独的原生包以核对模型行为。
- 可选离线回放，在仓库根目录运行 `tools\vision_debug.cmd --replay "D:\path\trial.avi"`，在输入列表选择「本地录像」。回放按视频帧率重新推理，实际相机帧间隔可能不同。文件路径由本机启动参数指定，页面不提供文件上传或目录浏览。
- 调试服务仅绑定 `127.0.0.1`，通过回环接口向页面发送预览帧和关键点，不自动录像，不保存画面、轨迹或动作记录。退出服务后原始输入文件仍由使用者管理。该工具独立于桌宠，调试完成后可在桌宠菜单重新开启摄像头。

## 隐私和恢复

- 系统相机权限仍由 Windows 管理。程序不请求麦克风，不显示预览，不保存图像、手部轨迹或输入历史。采集线程只留最新待推理帧。推理使用本地 DirectML 或 MediaPipe Hand Landmarker VIDEO 模式。向独立管道写入时间戳、手别置信度、宽高比和每只手的 21 点，不发送像素。无手约 4 Hz，有手及丢手后 900 ms 内逐帧识别，最高约 30 Hz，推理跟不上时跳过旧帧；采集请求 640×480、30 FPS，以驱动实际支持为准。
- 工作进程受 Windows Job 管理。锁屏、会话断开、挂起、全屏避让隐藏、退出工作台、主进程退出或主动停止均释放视觉包，不自动重启。缺包、设备打开或读帧失败、推理异常、启动超过 15 秒或运行中超过 2.5 秒无新鲜结果时停止并提示。检查系统相机权限、占用、所选摄像头和模型，修复后手动重开。没有授权时不尝试其他摄像头。
- 停止后清除手势候选和注视目标，不再接受新手势；已开始的身体动作收稳后返回。鼠标点击和键盘模式仍可用。操作系统撤权到驱动实际中止送帧的行为需要实机确认。
- 授权确认框出现前即监听会话变化。如果确认期间锁屏、挂起或断开会话，本次确认失效。菜单或拖动期间暂停响应，结束后丢弃旧帧。重复时间戳、超龄或无效的样本不能延长工作进程的超时时限。

## 验证记录

Windows x64，LLVM-MinGW Release，`0d3174a` 加未提交工作区修改。`cmake --build build --config Release` 后运行 `ctest --test-dir build -C Release --output-on-failure`，19/19 通过。

- `gestures`：左右各 20 条不同尺度、横向位置和节奏的**合成关键点轨迹**各 20/20；27,000 个合成负样本（15 Hz 虚拟 30 分钟，手背朝镜头五指同时屈伸、单次勾动及丢失）误召回 0。另用 [HaGRID 照片提取的关节](../tests/data/hands.txt)检查静态姿势，并叠加勾指、挥动、推近、丢帧和手别跳变，仍不能代替真人动作。另测镜像、挥手、换手、置信度、取消、追踪、抚摸分区、击掌起中末打断，及 30/60/120/144/165/240 Hz 敲键至折返。`workbench` 逐步检查举爪时的网格与道具接触。
- `camera_win`：合成子进程检查启动失败、过期数据、重复开关、超时和异常退出；`desktop_win` 检查共享会话通知。另跑 `camera_win_test --model`，真实模型通过管道返回空白图无手；用缺失和错误模型分别运行 `--check`，均拒绝且未输出数据。没有打开用户摄像头。
- DirectML 在 Intel Iris Xe + RTX 3060 混合显卡上经进程显存计数器与 DXGI LUID 核对，使用 Iris Xe。两种后端均通过空白图管道测试和公开指尖图片短片回放。Intel UHD 620 和 AMD 核显尚未实测。
- 单次真人短录的离线复核中，初始检出阈值保留 0.65，手部存在阈值由 0.65 降至 0.40，以减轻勾手遮挡导致的丢失。相同片段的四种采样起点与时间组合均能触发勾手。抚摸阶段仍有丢点和掌心离开交互区。此复核不计入下方真人识别率和误触验收。
- `turntable --gestures`：1 秒勾手，7 秒开始追踪，8.5 秒开始击掌，10.1 秒收爪，10.25 秒抚摸，11.5 秒推回。用 Git Bash 或其他二进制安全管道复现 1,140 帧离线展示：

```sh
./build/turntable --gestures 100 0 0 | ffmpeg -f rawvideo -pixel_format rgb24 -video_size 400x340 -framerate 60 -i - -c:v libx264 -crf 15 -pix_fmt yuv420p -movflags +faststart gestures.mp4
```

## 待做的实机验收

1. 正常室内光下分左右手各 20 次，分轮使用设置窗口「通用」页的「开始帧间隔统计」与「停止并查看统计」，逐次核对实际动作，不把重复召唤算作独立成功；目标每侧 ≥18 次。另测背光、远近、遮挡、多人和快速移手。连续 30 分钟真实打字、喝水、摸脸，目标误召回 ≤1 次。**以上合成数字不能代替这些结果。**
2. 桌宠按动作分别统计识别和接收次数（追踪按采样计）。离散动作的「候选至确认」从首个符合条件的采样起算，含末帧采样到确认的时间。各动作合计另报最长末帧采样至确认，以及工作台已接收动作的最长确认至当帧 Present 返回时间。无相应事件时省略耗时。候选可早于实际手势开始，Present 返回也不能证明屏幕已显示反馈。另测手势起始至确认和确认至首个可见眼耳反馈（目标 <150 ms）。
3. 在断网环境验证首次拒绝、系统撤权、占用、拔出、工作进程退出、锁屏/断开、休眠唤醒、全屏避让、切换模式及反复启停。逐项核对设备指示灯、进程释放、不自动重开、无画面或轨迹文件及网络传输、键鼠独立恢复。检查呼噜声及静音。
4. 按[进程树采样步骤](VISION_RESOURCES.md)在 [UHD 620 验收机](PLAN.md#performance) 实测摄像头和键鼠交替。预热 1 分钟，10 分钟 × 3 轮，记录包含视觉子进程的 CPU、私有工作集、GPU、帧间隔和反馈延迟。目标 CPU ≤10%、内存 ≤250 MB、60 FPS。尚无此硬件数据，Python 及依赖内存需重点检查。
