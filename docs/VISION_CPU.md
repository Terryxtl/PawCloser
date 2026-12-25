# Windows x64 视觉 CPU 包

原生进程加载原始 ONNX。固定 ONNX Runtime CPU 1.24.4、顺序执行、`ORT_ENABLE_EXTENDED`，关闭 intra/inter-op 空闲自旋。intra-op 分别设 1 和 2。导图显式设 inter-op 1，顺序模式的 worker 使用默认 inter-op。不要沿用默认的 ALL 优化。它可能引入布局相关内核，当前配置未覆盖。

## 构建和试用原生进程

在仓库根目录运行以下 PowerShell 命令。先把[官方 Windows x64 CPU SDK](https://github.com/microsoft/onnxruntime/releases/download/v1.24.4/onnxruntime-win-x64-1.24.4.zip) 解压到 `build/ort-sdk`。本次下载的 ZIP SHA-256 为 `d2319fddfb6ea4db99ccc4b60c85c517bcd855721f5daa6a06d40d7cb2ee2357`。两份模型沿用[模型下载步骤](VISION.md#可选核显推理)，原生运行只需要下表中的两个 ONNX 文件。示例使用独立构建目录，保留原有 Python 安装。

```powershell
$sdk = (Resolve-Path build/ort-sdk/onnxruntime-win-x64-1.24.4).Path
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release "-DPAW_ORT_ROOT=$sdk"
cmake --build build/native
$bin = "build/native"
Copy-Item build/vision/palm_detection_mediapipe_2023feb.onnx,build/vision/handpose_estimation_mediapipe_2023feb.onnx "$bin/vision"
$env:PAWCLOSER_VISION_THREADS = "1"
& "$bin/camera_win_test.exe" --model
```

最后一行只检查桌宠管道和空帧。实机试用时从同一终端运行 `& "$bin/PawCloser.exe"`，按[授权入口](VISION.md#开启和停止)手动开启。线程数可设 1 或 2，缺省为 2，单线程跟踪两只手达不到 30 FPS。用 `Remove-Item Env:PAWCLOSER_VISION_THREADS` 恢复默认。`vision` 目录里有 `vision_worker.exe` 就默认使用原生进程，`PAWCLOSER_VISION=native` 强制使用，其他值改用 Python 视觉包。原生进程异常时本次采集停止，不自动启用其他后端。未配置 `PAW_ORT_ROOT` 的常规构建不依赖 ORT。

原生进程先校验模型，再打开指定的视频设备，优先请求 640×480、30 FPS。采集线程只保留最新帧，有手及丢手后 900 ms 内的最小采样间隔为 20 ms，即 30 FPS 相机逐帧识别，空闲为 250 ms。识别到手后复用裁剪区，失去跟踪或画面尺寸变化后重新定位。真实设备协商、撤权、拔插、五项手势和网络行为仍需实测。

## 离线回放

开发测试使用现有 Python 视觉环境中的 NumPy、OpenCV、ONNX Runtime 和[公开指尖测试图](VISION.md#可选核显推理)。不枚举设备。运行下列命令时保留同目录构建的 `gesture_probe.exe`。

```powershell
& build/vision/Scripts/python.exe -B tests/vision_native.py "$bin/vision/vision_worker.exe" build/vision-test-pointing_up.jpg
```

Windows x64，`0d3174a` 加未提交改动。LLVM-MinGW Release 的有、无 SDK 两组 CTest 各通过 21/21。MSVC 2022 x64 Release 的 `vision_tracker`、`vision_capture_win`、`camera_win` 通过 3/3。两个工具链都通过原生空帧管道和公开图测试。原图、镜像、旋转各使用空帧、三次有手、空帧，共 15 帧。单、双线程均得到 9 次追踪反馈，和 Python 同模型 CPU 对照的最大归一化 XY 误差分别为 0.000948 和 0.000940。缺失与被改动的模型、截断输入和非法线程数都在无输出时退出。该回放只覆盖指尖追踪。

### 动作与性能对照

更新后的 Windows x64 LLVM-MinGW Release 工作区通过 CTest 22/22。配置时若能找到 Python 3.8+，会加入 `vision_gestures`，用两只手的合成关键点检查五项动作、工作台是否接受、丢手和无手。该测试只依赖标准库和 `gesture_probe`，不经过模型，也不开摄像头。

完整 CPU 版单、双线程另通过 6 帧同分辨率丢手重检（各接受 4 次追踪）和 10 帧无手检查（均无动作）。可在 `tests/vision_native.py` 或下方带 `--replay-image` 的打包命令后重复追加 `--case 动作名 目录`，对比同一帧上识别的动作与工作台是否接受。动作名为 `beckon`、`track`、`five`、`pet`、`push`，另有 `loss`、`no-hand`。每个目录放一段已获授权的本地图像序列，按文件名排序，每帧间隔 67 ms，建议用补零序号的 JPG 或 PNG。抚摸与推回从近景起步。未提供的外部试次会跳过。

```powershell
& build/vision/Scripts/python.exe -B tests/vision_benchmark.py build/native/vision/vision_worker.exe build/vision-test-pointing_up.jpg
```

末尾可追加第二个 worker 路径。每包各用 1、2 线程，默认预热 5 轮再测 100 轮，每轮依次输入空帧、三帧指尖图、空帧。JSON 分列空帧、定位、跟踪、丢失的检测 P50/P95/P99。进程 CPU 时间包含管道开销，峰值工作集含启动和预热。已用官方完整 SDK 跑通 `--warmup 2 --cycles 10` 短测，每档计入 50 帧。连续离线回放无法验证实机空闲负载、采集延迟或核显预算。

## 在仓库根目录重新生成

准备 x64 MinGW g++、官方 CPU SDK 解压目录和已有模型。脚本只读取 SDK 和模型。用独立 Python 3.12 环境解析图，推理由 SDK 的 DLL 完成。

```powershell
uv venv --python 3.12 build/vision-reduce/env
$py = "build/vision-reduce/env/Scripts/python.exe"
uv pip install --python $py onnx==1.20.1 numpy==2.2.6
& $py tools/vision_reduce.py generate --check
& $py -B tests/vision_reduce.py
```

默认 SDK 为 `build/ort-sdk/onnxruntime-win-x64-1.24.4`，可用 `--sdk` 改路径。默认模型目录为 `build/vision`，可用 `--models` 改路径。SHA-256 如下。

|文件|SHA-256|
|---|---|
|palm_detection_mediapipe_2023feb.onnx|78ff51c38496b7fc8b8ebdb6cc8c1abb02fa6c38427c6848254cdaba57fcce7c|
|handpose_estimation_mediapipe_2023feb.onnx|db0898ae717b76b075d9bf563af315b29562e11f8df5027a1ef07b02bef6d81c|
|官方 onnxruntime.dll（本次参考值）|b95efb2113b603bbbf3f191061c5516a871ed546893c820e4f3b7b6c358dbf2a|

脚本校验模型摘要和 SDK 运行时版本，打印 DLL 摘要供核对。临时 C++ 程序分别导出四份优化图。按域和 opset 合并原图与优化图，得到 ai.onnx 13 的 14 个算子和 com.microsoft 1 的 FusedConv、FusedGemm。后两项均来自关键点模型。输出为 `build/vision-reduce/required_operators.config`，加 `--check` 会与仓库配置比较。升级时同步修改版本、哈希和 worker 选项，重新生成并审查差异，再更新配置和复测。图清单无法证明所有运行时路径均有内核。

## 从源码构建两份 DLL

在 `build/ort-pair/ort` 放置干净的 [ONNX Runtime v1.24.4 源码](https://github.com/microsoft/onnxruntime/tree/2d924974ef147392ced8409d36bd6d2e7fcc8a74)。使用 PowerShell 7、Python x64、Git、CMake、Ninja、VS 2022 x64 工具集 14.44.35207 和 Windows SDK 10.0.26100.0。常规构建还需 Git 的 `patch.exe` 在 PATH 中，CMake 按 `cmake/deps.txt` 获取依赖。可按相同下载路径预填 `build/ort-pair/mirror`。若已有同版本成功配置并应用了补丁的依赖目录，可追加 `-PreparedDeps build/ort-pair/reduced/Release/_deps` 复用本地源码，避免重新下载和打补丁。仅使用已核对来源的目录，此模式跳过下载时的摘要校验。

[构建脚本](../tools/vision_cpu/build_pair.ps1)固定源码提交、工具集及 Release 选项，保留 ONNX 加载和 contrib 算子，两套独立目录只在精简版配置时增加 [`--include_ops_by_config`](https://github.com/microsoft/onnxruntime/blob/v1.24.4/docs/Reduced_Operator_Kernel_build.md)。不启用 minimal build 或类型裁剪。用 Ninja 控制并行度，首次尝试可将 `-Jobs` 设为 2。下例中的开发者 Shell 路径按 VS 安装位置调整，在已就绪的 x64 开发环境可省略 `-DevShell`。

```powershell
$dev = 'C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/Tools/Launch-VsDevShell.ps1'
pwsh -NoProfile -File tools/vision_cpu/build_pair.ps1 -DevShell $dev -Jobs 8
if ($LASTEXITCODE) { throw '请检查 build/ort-pair/cpu/logs 中的构建日志' }
$out = (Resolve-Path build/ort-pair/cpu).Path
```

## 验收

将 `--stage` 指向只含 worker、两份模型和可选 DLL 的 vision 目录。工具只把 worker、两份模型和待测 DLL 复制到临时目录。传入可信的 1.24.4 x64 CPU DLL，compare 记录摘要，worker 核对版本。使用装有回放依赖的 Python，保留 `--stage` 上一级的 `gesture_probe.exe`。

```powershell
& build/vision/Scripts/python.exe -B tools/vision_reduce.py compare --stage build/native/vision --full "$out/full/Release/onnxruntime.dll" --reduced "$out/reduced/Release/onnxruntime.dll" --replay-image build/vision-test-pointing_up.jpg --benchmark --output build/vision-reduce/pair
```

省略 `--reduced` 可单测完整包。每版分别用 1、2 个线程运行 `worker --check`，要求按时成功退出，且标准输出只有一个 268 字节的 640×480 空帧包，手部得分与关键点均为零。两份 DLL 摘要相同会拒绝对照。

下面是官方 SDK 基线命令。用不同输出目录保留每次对照的成对结果。

```powershell
& build/vision/Scripts/python.exe -B tools/vision_reduce.py compare --stage build/native/vision --full build/ort-sdk/onnxruntime-win-x64-1.24.4/lib/onnxruntime.dll --replay-image build/vision-test-pointing_up.jpg --output build/vision-reduce/sdk
```

回放使用本次暂存的 worker 和 DLL，检查结果写入标准错误，标准输出为 JSON。可选 `--benchmark` 需配合 `--replay-image`，用上方同一公开图和默认轮数测量每包两档线程，核对 DLL 与 worker 摘要后写入 `offline_benchmark`。所有所选检查通过后才替换输出目录（缺省为 `build/vision-reduce`）下对应的 `full.zip`、`reduced.zip`，探针不入包。失败时可能留有上次的包，请按本次成功报告中的 SHA-256 核对。报告列出 DLL、固定时间戳的 Deflate 9 ZIP 和解压文件的字节数及差值。实际下载量取最终发布归档大小，磁盘分配空间另测。

<a id="pack"></a>

## 放进安装包

```powershell
cmake -S . -B build "-DPAW_ORT_ROOT=$sdk" "-DPAW_ORT_DLL=$out/reduced/Release/onnxruntime.dll"
cmake --build build --target installer
```

`PAW_ORT_DLL` 缺省为官方完整 DLL。模型取自 `build/vision`，可用 `PAW_VISION_MODELS` 改路径。`vision_pack` 目标把 worker、DLL、两份模型、许可文本和 VC++ 运行库收进 `build/vision-pack`，再用空白图运行一次，失败则不生成安装包。两份 DLL 都依赖 VC++ 运行库，未装过它的电脑需要这些文件。CMake 从 Visual Studio 2022 的 Redist 目录查找，也可用 `PAW_CRT_DIR` 指定。运行库版本不得低于编译 DLL 的工具集。

2026-12-23 的精简版安装包为 7,479,541 字节，`build/vision-pack` 为 20,297,843 字节。包内 worker 通过单、双线程公开图回放和双手空帧检查，运行库均从包内加载。真实摄像头和未装 VC++ 运行库的干净系统尚未测试。

## 本机对照记录

2026-12-21，Windows x64，PawCloser `0d3174a` 加未提交修改。LLVM-MinGW Release worker 1,760,768 字节，SHA-256 为 `fbc823639e0479c69f8241284ad6718c20344f64ad5154dc532cd233072f142d`。两份模型沿用上方摘要。下列 ZIP 均只含这三个文件和 DLL，未计入发布材料。

官方 SDK 基线使用 14,203,464 字节的 DLL，ZIP 10,320,706 字节，解压 23,969,587 字节。其与本机精简版的单、双线程空帧、公开指尖图、丢手重检和无手回放均通过。公开图共 15 帧，各接受 9 次追踪，对 Python ONNX 的最大归一化 XY 差在单、双线程分别为 0.000948、0.000940。6 帧重检各接受 4 次追踪，10 帧无手均无动作。五项手势只经合成关键点送入探针，没有真人帧序列。

### 同工具链完整与精简版

[本机 JSON 报告](vision-cpu-pair.json)包含 DLL、worker 和 ZIP 的 SHA-256 及分项耗时。两份 DLL 均由 ONNX Runtime 1.24.4（`2d924974ef147392ced8409d36bd6d2e7fcc8a74`）在 Windows x64、MSVC 19.44.35228、CMake 4.2.3、Ninja、Release 下构建。使用已打补丁的同一批依赖源码，按上方脚本所列参数直接调用 build.py 和 CMake。精简配置 SHA-256 为 `1f98671b2122c4d21156120be81c01eab597a80b4b4389b21e1d2c2d08c6d731`。两份包的单、双线程均通过空帧和上述三组回放，追踪次数、丢手帧和 XY 误差与官方 SDK 对照相同。

| 体积（字节） | 完整版 A | 精简版 B | 减少 |
| --- | ---: | ---: | ---: |
| DLL | 15,393,280 | 9,418,752 | 38.8% |
| 四文件 ZIP | 10,603,922 | 8,611,167 | 18.8% |
| 解压总计 | 25,159,403 | 19,184,875 | 23.7% |

Intel Core i7-12700H，按 A1、A2、B1、B2 顺序分别预热 25 帧，测量 500 帧。每档有 100 帧定位、200 帧跟踪、100 帧丢失和 100 帧无手。每档仅跑一轮，未连接真实摄像头。

| 包与线程 | 定位 P95（ms） | 跟踪 P95（ms） | CPU 时间（ms/帧） | 进程工作集峰值（MB） |
| --- | ---: | ---: | ---: | ---: |
| A · 1 | 92.06 | 40.97 | 57.09 | 58.10 |
| A · 2 | 72.69 | 36.15 | 59.56 | 59.30 |
| B · 1 | 90.80 | 40.16 | 58.50 | 55.24 |
| B · 2 | 76.93 | 37.61 | 59.50 | 56.50 |

体积缩减明确。精简版的单线程 P95 略低，双线程 P95 略高，本轮无法确定稳定的速度收益。峰值为 worker 总工作集，不能替代进程树私有工作集。默认后端仍保留原设置。下一步按[真人试次](VISION_TRIALS.md)和[资源采样](VISION_RESOURCES.md)分别验收真实五项动作、设备、闲置负载及 Intel UHD 620 和 AMD 低功耗机器。
