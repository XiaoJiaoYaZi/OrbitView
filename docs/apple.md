# OrbitView 在 Apple 平台上的构建与验证

Apple 端链接 `thirdparty/mapnative/{macos,iphoneos,iphonesimulator}/lib/libmapnative-orbit.a`。这是 MapNative 的离线轨道子集，包含 `dynamic_marker.cpp`、`QMapNativeOrbitalCamera`、地球图集和从 `cloud_shaders.hpp` 生成的 Qt Quick Metal 着色器。与 Windows 共用投影、遮挡、图集和帧头。Apple 通过专用 QSG 节点合成地球，星空与标记由 OrbitView 绘制。此库不提供 HistoryView 的完整地图、道路或瓦片接口。轨道推演继续使用 SGP4。

## 工具与命令

本地使用 Xcode 27.3、CMake 3.31、Ninja、Qt 6.8.3。Qt 主机套件需要 Shader Tools 中的 `qsb`，目标套件需要 Qt Quick、Effects、Controls、Layouts、Concurrent、SVG 和 JPEG。`QT_MAC` 指向 macOS 主机套件，`QT_IOS` 指向目标 SDK 对应的 Qt 套件。模拟器和真机请分别使用匹配的 arm64 库和插件。

```bash
export PATH="$QT_MAC/bin:$PATH"
cmake -S . -B build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$QT_MAC" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0
cmake --build build-mac --parallel 6
ctest --test-dir build-mac --output-on-failure

sdk=iphoneos  # 模拟器改用 iphonesimulator，并切换 QT_IOS
"$QT_IOS/bin/qt-cmake" -S . -B "build-$sdk" -G Xcode \
  -DCMAKE_OSX_SYSROOT="$sdk" -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DQT_HOST_PATH="$QT_MAC" -DBUILD_TESTING=OFF
cmake --build "build-$sdk" --config Release --target OrbitView -- \
  -sdk "$sdk" CODE_SIGNING_ALLOWED=NO
```

`ORBIT_ID` 和 `ORBIT_BUILD` 是 CMake 缓存参数。正式归档时使用自己的团队签名。Mac 分发时需部署 Qt、Basic 样式、QML、图片插件，签名使用 `apple/OrbitView.entitlements`，仅启用 App Sandbox，不授予网络客户端或服务器权限。不需要部署 TLS 插件。Qt Quick 仍可能间接依赖 QtNetwork。测试固定时刻可使用 `ORBITVIEW_FIXTURES=1`。

## 验收

在 Apple Silicon Mac 和 iPhone、iPad 模拟器验证启动及显示。Mac 自适应测试的最高窗口尺寸受当前显示器可用区域限制。正常启动和 `--test` 都使用 LiquidModes 进行视角切换。

发布前在真机确认竖屏、横屏、分屏、键盘搜索、双指缩放、视角切换与离线回放。使用 25544 检查空间站详情和跟随，使用卫星分类检查导航卫星和星链筛选。验证断网启动和升级后不使用旧缓存。模拟器无法替代真机性能、温升和能耗测试。

## 商店资料

目录顶部的「隐私」按钮在本机展示政策，无需浏览器。1.1 起移除目录更新、联网缓存与外部跳转。旧版本的隐私说明仍需保留。

## 重新生成 Apple 轨道 SDK

默认直接链接随项目提供的 arm64 静态库。更新时在 OrbitView 根目录设置 `QT_MAC`、`QT_IOS`（真机套件）和 `QT_SIM`（模拟器套件）后，对每个目标执行 `bash apple/build-orbit-sdk.sh macos`、`bash apple/build-orbit-sdk.sh iphoneos`、`bash apple/build-orbit-sdk.sh iphonesimulator`。源码默认取同级 MapNative 的 `platform/qt/apple-orbit`，可用 `MAPNATIVE_SOURCE_DIR` 覆盖。依赖 Python 3、Ninja 和 Qt 6.8.3。SDK 必须与应用的 Qt 套件和目标平台一致。
