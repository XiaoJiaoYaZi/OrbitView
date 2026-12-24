# OrbitView · 卫星与天体追踪

Windows x64 原生桌面应用，界面使用 Qt Quick / QML，轨道计算与绘制使用 C++17。仓库包含资源、卫星目录快照和测试，构建和运行均不依赖 MapNative 工作区或 Python。

## 打开与操作

在完整解压后的目录里双击 `OrbitView.exe`。保留同目录的动态库、插件和 QML 文件。需要完全离线时执行 `OrbitView.exe --offline`。

- 点左侧的图层名称可直接定位并展开相应列表。右侧开关控制该类目标的显隐。默认显示空间站、导航、气象和科学卫星，选「卫星分类 → 全部」可以查看整个有效目录。人造卫星快速定位列出 ISS、天宫核心舱和哈勃，其他目标可通过名称或 NORAD 编号搜索。分类按名称推断，可能有遗漏。
- 拖动旋转，滚轮缩放。单击目标显示旧版随动标签和详情，点「跟随」锁定，拖动解除。Esc 取消选择，Ctrl+F 搜索，空格播放或暂停。工具栏可重置视角、定位和切换卫星真实高度。地球会遮住背面的目标。
- 时间轴覆盖从起点开始的一小时，拖动暂停。点击倍率切换 1、10、60 和 300 倍。青线表示从当前画面时刻开始、未来一小时在地固坐标中的轨迹。日月和小天体的图标尺寸及径向距离经过压缩，详情中列出估算距离。AU 为天文单位，LD 取 384,400 km。
- 「近地掠过」显示 JPL 的独立事件表，包含日期、名义距离和相对速度。与地球上可点选的六颗小行星分开。该表使用 UTC，离线快照时间范围为 2026-12-24 至 2027-01-23。数据不可用时保留上次结果，请核对行内日期。

## 数据与限制

- [CelesTrak active GP CSV](https://celestrak.org/NORAD/elements/gp.php?GROUP=active&FORMAT=csv) 快照取于 2026-12-24。SGP4 使用 WGS72 和 UTC 近似 UT1，忽略极移，高度按 WGS84 估算。卫星位置是根数推演，不含实时遥测。中值历元偏离系统时刻超过三天时回到该历元并显示历史回放。剔除偏离起点超过三天或无法推演的卫星。
- 遵循 [CelesTrak 使用约定](https://celestrak.org/usage-policy.php)，卫星目录至少间隔两小时更新，使用共享记录、锁和失败退避。默认缓存位于 `%USERPROFILE%\AppData\LocalLow\MapboxGLNative\cache\gfs-025`。也可设置 `MAPNATIVE_CACHE_DB` 指向原应用的地图数据库路径，仅读写同目录下的 `gfs-025`。`MAPNATIVE_OFFLINE=1` 禁止网络请求。
- 太阳使用近似黄经与恒星时，月亮采用截断月球级数，月相图标示意受光比例。太阳控制地球昼夜，即使隐藏太阳图标也会继续计算。星空为背景图。经纬度对应地心方向，卫星详情使用星下点大地纬度。
- 六颗彗星来自 [MPC CometEls](https://minorplanetcenter.net/iau/MPCORB/CometEls.txt)，六颗小行星来自 [NASA/JPL SBDB](https://ssd-api.jpl.nasa.gov/doc/sbdb.html)。2026-12-24 获取的轨道参数和历元见 `assets/bodies.json`。两体椭圆轨道近似，未考虑行星摄动、光行时和彗星喷气。彗尾只表示背向太阳的方向。适合展示，不能用于精密观测或风险评估。小天体轨道根数随版本更新。维护者可在干净构建目录下用 Python 3 和 curl 执行 `python tools/catalog.py` 重建。
- [JPL CAD](https://ssd-api.jpl.nasa.gov/doc/cad.html) 联网时查询未来 30 天内距地球不超过 0.05 AU 的近地天体，成功缓存后一天内复用。TDB 转 UTC 采用 2026 年附近的 69.184 秒近似。
- 地图和标签移植自 MapNative `8c4b5ad` 的 `weather_constellations.cpp`、`weather_astro.cpp`、`solar_direction.hpp` 和 `OrbitalCamera`。沿用旧版 QPainter 标签。使用 Qt Quick 的 QQuickPaintedItem 进行正交球面投影和离屏绘制，Qt 场景图负责合成。未捆绑 MapNative 引擎、WebView 或外部 SPIR-V。原项目的过境预报、按国家过滤、星链热力图与模拟链路仍在原入口。

## Windows 构建和回归

需要 CMake 3.24+、Ninja、Qt 6.5+ 的 Quick、Quick Controls、Network、SVG、Test 和匹配的 C++ 编译器。`windows.cmd` 默认使用 D 盘的 Qt 6.11.1 和 MinGW 13.1，可覆盖 `QTDIR` 和 `QTTOOLS`。直接运行脚本会构建、测试并启动。`windows.cmd test` 只构建与测试，`windows.cmd package` 另用 windeployqt 在 `dist` 生成目录。测试机须支持 OpenGL 和 Vulkan，可用 `-DBUILD_TESTING=OFF` 单独构建应用。运行时默认由 Qt 选择后端，`QSG_RHI_BACKEND=opengl` 或 `vulkan` 可明确指定。

`physics` 检查原项目的三组 SGP4 坐标、日月独立参考、彗星距离和交互状态。`input` 通过 Qt Test 对真实 QML 窗口发送鼠标键盘事件。`quick-opengl` 与 `quick-vulkan` 在固定 UTC 检查实际后端、拾取和截图。测试只用内置快照。

## 署名

- 地表来自 NASA Earth Observatory 的 Blue Marble 2004 年 12 月与 Black Marble 2016 年合成图。海陆掩码来自 Natural Earth。月球纹理来自 NASA Scientific Visualization Studio、NASA/GSFC/Arizona State University 的 LROC，星空来自 Ernie Wright 的 NASA SVS Deep Star Maps 2020。
- `vendor/SGP4.cpp` 和 `SGP4.h` 取自 python-sgp4 2.27 源码包内的 Vallado 实现。见 `vendor/LICENSE` 和 `vendor/MapNative-LICENSE.md`。Windows 包内分别为 `SGP4-LICENSE.txt` 和 `MapNative-LICENSE.md`。Qt 运行库由 windeployqt 动态部署。此包用于本地验证，未签名。
