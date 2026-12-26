# Amp-Afterglow

Melancholy Dolphin · v0.1.0-r2 · Windows x64 · VST3 / Standalone

新实例的过采样默认 **Off**。打开已有工程会保留原来的过采样设置。

**[下载 Windows x64 安装包（v0.1.0-r2）](https://github.com/SadBigDolphin/Amp-Afterglow/releases/download/v0.1.0-r2/Amp-Afterglow-0.1.0-r2-Windows-x64.zip)**

为 Jazzmaster、Jaguar 和前置单块设计的立体声吉他箱头与箱体模拟。四个箱头、六个箱体和四种话筒均采用原创算法，内置声音没有使用第三方采样或硬件实测 IR。

![Amp-Afterglow 主面板](docs/Afterglow.png)

[话筒与箱体界面](docs/Mics.png) · [参数清单](effect_plugins/Afterglow/parameters.json) · [构建步骤](#build)

## 开始演奏

1. 下载并解压安装包。将整个 `Amp-Afterglow.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3`，在 FL Studio 重新扫描插件，加载到吉他 Mixer 轨道。也可以打开 `Amp-Afterglow.exe`，在音频设置中选择声卡，调低监听音量并确认输入路由后再解除静音。
2. 单把吉他接声卡的乐器输入。选择单声道输入或将同一 DI 送到左右两侧。用 INPUT 调到重拨峰值约 −12 dBFS，OUTPUT 控制最终音量。电源按钮切换延迟补偿旁通。请先用较低音量切换预设，失真通道的平均响度通常更高。
3. VOICING 默认 JM，稍微减弱低中频。Jaguar 可以先试 JG，增强琴身感、缓和拨片的高频。用双线圈、前置 Fuzz 或已经明显染色的单块时也可以试 Normal。GATE 默认关闭，向右抬高向下扩展的阈值。长混响和弱音段落建议先保持关闭。
4. 在顶部点预设名或左右箭头。预设会载入两台箱头、内置箱体和渐强两端的设置，保留输入、输出、Voicing、Gate、电源和已导入的 IR 文件。上下或左右拖动旋钮，双击恢复默认值。窗口支持等比缩放。

## 从这几组声音开始

| 预设 | 建议弹法 |
| --- | --- |
| 01 Strawberry Haze | Jazzmaster 开放和弦，BLOOM 托住拨弦，WALL 补失真底色。 |
| 04 Tokyo Rain | Jaguar 选 JG，给分解和弦加少量立体声合唱。 |
| 07 First Light | 从轻拨逐渐推到整段扫弦，自动化 Crescendo。 |
| 11 Cathedral of Sound | 大动态后摇。低频堆得太厚时先收 Mass，再抬 Clarity。 |
| 13 Winter Burial | ECLOSION 与 WALL 并联。轮拨发糊可提高 Clarity，偏刺耳可提高 Velvet。 |
| 19 Sea Glass | GLASS 双清音。适合放在 Black Cat、Lucid Dream Chorus 或 Pink Ocean Plate Reverb 后面。 |

前六个预设偏盯鞋，07–12 偏后摇，13–18 偏自赏黑，19–24 偏梦幻流行。如果需要合唱和长混响，请另外加载单块。插件本身提供短房间声。

## 双箱与渐强

AMP A / AMP B 选择当前编辑的箱头与箱体。HEAD 页选择 GLASS 高净空清音、BLOOM 边缘破音、WALL 大动态音墙或 ECLOSION 密集高增益。GAIN 推前级，CHIME 调高频泛音，BLOOM 控制后级压缩及恢复，MASTER 推动后级和扬声器，LEVEL 单独调整这一路的输出。MASS、DENSITY、VELVET、CLARITY 分别调整全局低频重量、饱和密度、高频柔化和拨弦清晰度。

- Single 只听 A，保留立体声输入。切换到 AMP B 只会编辑 B。
- Parallel 将立体声信号送入两台音箱，A / B 从左到右由 A 过渡至 B。
- Stereo 将左声道送入 A、右声道送入 B。A / B 居中时两侧均为原电平，偏向一侧会衰减另一侧。单声道轨道上按并联处理。ROOM 在双箱混合后加入空间反射。

点击山景下的 I 或 II 可以跳到对应端点并编辑。每一端独立保存 A、B 两路的 Gain 和 Master，以及 Amp Blend、Mass、Density、Velvet、Clarity、Room，共 10 个数值。其余参数两端共用。在中间位置，亮起的 I 或 II 表示正在编辑的端点，旋钮显示该端点的值。拖动星光滑杆或在宿主里自动化 Crescendo，实际听到的声音会在两个端点之间连续过渡。需要控制渐强后的响度时，同时自动化 Output。

## 箱体与话筒

面板下方选择当前一路的箱体。Crystal、Silver、Blue 是明亮到饱满的 2×12 取向，Velvet、Monolith、Glacier 分别偏向柔和、深沉、清晰的 4×12。MICS 页可分别选两支话筒。EDGE 向右移至音盆边缘，DIST 同时改变近讲低频和到达时间，MIC MIX 从第一支过渡到第二支。INV 2 反转第二支的极性。声音变薄时，检查两支话筒的距离差和极性。

CAB SOURCE 同时控制两路。Built-in 使用各自的箱体与双麦，Direct 跳过箱体和话筒。LOAD WAV 导入一个全局箱体响应，切至 User IR，替代内置箱体及话筒。支持单声道或立体声 WAV，8–192 kHz，最长 500 ms，最大 2 MiB。文件嵌入工程。没有载入有效响应时 User IR 沿用内置箱体。

## 试听与验证

`Afterglow.wav` 以 48 kHz、24 bit 依次播放 Sea Glass、Strawberry Haze、Cathedral of Sound、Winter Burial、First Light，每段 6 秒。最后一段将 Crescendo 从 0 推满。每段分别调整增益以便比较，原始素材 `Synthetic DI.wav` 为同一段双轨合成拨弦，未使用实录吉他或外部效果。

处理器支持单声道和立体声，顶栏 OS 可选 Off（默认）或 4×，同时控制 A、B 两路箱头，报告 61 个采样点延迟，48 kHz 时约 1.27 ms。使用 JUCE 测试宿主核对 VST3 的参数、状态、自动化和音频。未在 FL Studio 内实测，也未用实琴或外部硬件校准。

<a id="build"></a>
## 在 Windows 上从源码构建

安装 Visual Studio 2026 的 C++ 桌面开发工具和 CMake。在仓库根目录准备 JUCE 源码，本版使用 JUCE 9.0.7。可以将 JUCE 源码放在根目录的 JUCE 文件夹内，或在下方 CMake 配置命令末尾加上 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"` 指定已有源码目录。请按 [JUCE 许可条款](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md)使用该依赖。

在同一个 PowerShell 会话中运行以下命令。测试会生成界面预览、合成 DI 和五段对比试听。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DAFTERGLOW_TESTS=ON
cmake --build build --config Release --target Afterglow_VST3 Afterglow_Standalone AfterglowChecks AfterglowHost --parallel 1 -- /nr:false
& '.\build\effect_plugins\Afterglow\Release\AfterglowChecks.exe' effect_plugins/Afterglow/parameters.json build/effect_plugins/Afterglow/checks
& '.\build\effect_plugins\Afterglow\AfterglowHost_artefacts\Release\AfterglowHost.exe' build/effect_plugins/Afterglow/Afterglow_artefacts/Release/VST3/Amp-Afterglow.vst3 effect_plugins/Afterglow/parameters.json
```

在 `build/effect_plugins/Afterglow/Afterglow_artefacts/Release/` 下查找 VST3 和 Standalone。离线测试输出位于 `build/effect_plugins/Afterglow/checks/`。参数清单对应 APVTS 注册顺序。如需在更改定义后重新导出，给 AfterglowChecks 的命令追加 `--export`，再复查参数映射。
