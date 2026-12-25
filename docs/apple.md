# OrbitView 在 iPad 和 Mac 上的界面

## 当前验证范围

Windows 版已经用 Qt Quick 实窗验证横屏、竖屏、窄窗口和合成双指输入。`src/Glass.qml` 从同一份降采样场景生成模糊背景，用圆角遮罩和渐变控制对比度。主场景、随动标签和文字保持原始分辨率。可参考[桌面](glass.png)、[竖屏](portrait.png)和[窄窗口](split.png)的 Windows 截图。

Apple 端尚未编译或运行。当前仓库内的 `thirdparty/mapnative` 只含 Windows x64、Qt 6.11.1、MinGW 13.1 的 MapNativeQuick 二进制包。Apple 平台需要相应架构、Qt 版本与目标 SDK 匹配的 `MapNative::mapnative-quick`，包括 `MapItem`、`QMapNativeOrbitalCamera` 以及支持离屏 Vulkan 渲染的引擎。MapNative 的 iOS NativeMap 库本身不提供这个 Qt Quick 接口。Apple 入口请求 MapNative 离屏渲染，由 Qt Quick 通过 Metal 合成。需在设备上验证 MoltenVK、纹理传递开销和帧率。

## Liquid Glass 范围

- 顶部视角切换由 `Main.qml` 的 `viewModes` 定位。`src/appleglass.mm` 在 iPadOS 26 及以上通过 [UIGlassEffect](https://developer.apple.com/documentation/uikit/uiglasseffect) 和 UISegmentedControl 显示，在 macOS 26 及以上通过 [NSGlassEffectView](https://developer.apple.com/documentation/appkit/nsglasseffectview) 和 NSSegmentedControl 显示。原生按钮调用同一个 `Globe::flyView`，缩放状态同步回选中段。
- 工具链或操作系统版本较早时保留 QML 视角控件。目录、详情、工具栏和时间轴都用 QML 实现。系统玻璃效果只用于原生视角控件，见 [Apple 设计说明](https://developer.apple.com/documentation/technologyoverviews/adopting-liquid-glass)。
- 视角控件的原生视图在 Qt Quick 场景上方。`--test` 关闭原生桥接，便于比较 QML 帧。检查原生材质需要正常启动应用并通过系统截屏。

## 构建入口

准备 Xcode 26 或更高版本、Qt 6.10 或更高版本的目标平台套件，以及上述 Apple MapNativeQuick 包。将 `QT_MAC`、`QT_IOS` 设为对应的 Qt 套件根目录，`MAPNATIVE_MAC` 和 `MAPNATIVE_IOS` 指向各自 `MapNativeQuickConfig.cmake` 所在的目录。以下命令留给 Apple 构建环境验证。

```sh
"$QT_MAC/bin/qt-cmake" -S . -B build-mac -DBUILD_TESTING=OFF -DMapNativeQuick_DIR="$MAPNATIVE_MAC"
cmake --build build-mac --config Release
"$QT_IOS/bin/qt-cmake" -S . -B build-ipad -G Xcode -DBUILD_TESTING=OFF -DMapNativeQuick_DIR="$MAPNATIVE_IOS"
```

在 Xcode 中配置签名和应用标识。确认 Qt Quick Controls、Effects、SVG 与 MapNative 所需依赖都已进入应用包。相关工具链说明见 [Qt for iOS](https://doc.qt.io/qt-6/ios-platform-notes.html)。

## 实机验收

1. 正常启动后确认视角切换只有一套控件，点按时有系统玻璃效果。切换近景、返回总览和手势缩放后，分段高亮与相机状态一致。
2. iPad 横竖屏旋转、分屏和打开键盘后，检查安全区、返回目录、搜索焦点、卡片滚动及时间轴。双指松开后不应误选卫星。
3. Mac 检查窗口缩放、触控板、鼠标滚轮、⌘F、空格和 Esc。检查系统浅色和深色外观、降低透明度、增大对比度及 VoiceOver。
4. 对比无目标、全部卫星和仅星链的帧间隔、耗电和内存。检查昼夜分界、标签和背面遮挡随地球同步变化。
