# OrbitView · 卫星与天体追踪

Windows x64 原生桌面应用，界面使用 Qt Quick / QML，轨道计算与目标投影使用 C++17，地球由 MapNative 原生引擎绘制。仓库包含资源、卫星目录快照和测试，已包含 Windows 版 MapNativeQuick SDK，构建与运行均可独立于 MapNative 源码工作区，无需 Python。

## 界面与平台

[桌面总览](docs/glass.png) · [竖屏](docs/portrait.png) · [分屏详情](docs/split.png) · [Apple 构建与验证](docs/apple.md)

银河铺满窗口。视角切换、相机工具、时间轴、目录和详情面板共享清晰与模糊两层场景纹理。工具按钮支持悬停追光，图层开关和时间轴可横向拖动，按下时滑块会折射下方的轨道和刻度。iPadOS 26 和 macOS 26 的顶部视角切换提供原生 Liquid Glass 桥接代码。当前仅验证 Windows。Apple 构建需要对应平台的 MapNativeQuick SDK 和 Xcode。

## 打开与操作

在完整解压后的目录里双击 `OrbitView.exe`。保留同目录的动态库、插件和 QML 文件。需要完全离线时执行 `OrbitView.exe --offline`。

- 启动时显示「天体总览」。地月平均距离、1,000 万公里和 1 AU 三圈用于比对距地心的远近。点顶部「卫星近景」可放大地球，点「天体总览」可回到全景。点列表中的日月、彗星或小行星自动拉远，定位卫星或单看星链自动拉近。点击总览中的天体名称也可选择目标。
- 点「卫星分类」查看各类数量，右侧开关可叠加显示。点「全选此组」一次开启整组。「精选」显示空间站、导航、气象和科学探测类。「全选」「清空」仅调整星链以外的卫星，图层总开关保留上次组合。点分类名称进入清单，点卫星飞往目标，点左上角返回。点「仅此分类」会关闭其他卫星和星链，保留日月和小天体图层。按 Esc 可逐级返回。支持搜索名称、分类和 NORAD 编号。
- [卫星分类](docs/categories.png)按任务、导航、通信及用途未明分组。导航包括北斗、GPS、伽利略、格洛纳斯、区域导航。通信单列千帆、互联网低轨、OneWeb、Kuiper 和铱星。分类参考 [CelesTrak 目录](https://celestrak.org/NORAD/elements/)，根据 GP 名称推断，可能有误差。无法识别用途的卫星按轨道划分，远地点低于 2,000 公里归近地，周期与 1,436.07 分钟相差不到 15 分钟归地球同步，其余归入其余轨道。每颗卫星只计一次，数量随轨道数据刷新。
- 点「星链」定位首颗，返回目录后可浏览星链列表，右侧开关独立控制显隐。「只看星链」暂时关闭其他图层，点「恢复」返回之前的组合。搜索星链名称或 NORAD 编号可直接定位，不会改变其他卫星分类。双击同目录的 `Starlink.cmd` 或运行 `OrbitView.exe --starlink` 直接进入星链视图。
- 拖动旋转，快速松手后会顺着原方向逐渐减速。停住再放手可直接停止，重新按下会即时截停。双指捏合缩放，滚轮和加减按钮连续缩放，搜索、列表定位、跟随、视角复位、近景和总览切换使用 FlyTo 动画。单击目标显示旧版随动标签和详情，点「跟随」锁定，拖动解除。Esc 取消选择，Ctrl+F 搜索，空格播放或暂停。工具栏可重置视角、定位和切换卫星真实高度。地球会遮住背面的卫星。
- 时间轴覆盖从起点开始的一小时，拖动暂停。点击倍率切换 1、10、60 和 300 倍。选中卫星的青线表示未来一小时在地固坐标中的轨迹。
- 「小天体轨迹」默认开启。青绿色对应彗星，橙色对应小行星。虚线表示过去，实线表示未来，均由内置轨道根数推算。默认前后各 180 天。点右上角「±180 天」可依次切换到 365 天、60 天，再回到 180 天。选中目标时高亮对应轨迹。拖动时银河全景和三条黄道面参考圈一同转动。关闭全部目标仍可看到银河和地球。天体位于地球背面且被地球遮挡时不可直接点选，可通过左侧列表定位。
- 日月与小天体先按地心距离压缩，再通过 MapNative 的相机基向量做三维正交投影。地月平均距离以内用平方根压缩，至 1 AU 之间用对数压缩，更远处的三维半径逐渐趋于总览短边的 44.5%。转到视线方向时，投影会缩短。球体大小与距离为示意，详情中列出估算距离。卫星真实高度设置仅作用于卫星图层。AU 为天文单位，LD 取 384,400 km。
- 「近地掠过」显示 JPL 的独立事件表，包含日期、名义距离和相对速度。与总览里可点选的 24 颗小行星分开。该表使用 UTC，离线快照时间范围为 2026-12-24 至 2027-01-23。数据不可用时保留上次结果，请核对行内日期。

## 数据与限制

- [CelesTrak active GP CSV](https://celestrak.org/NORAD/elements/gp.php?GROUP=active&FORMAT=csv) 快照取于 2026-12-24。SGP4 使用 WGS72 和 UTC 近似 UT1，忽略极移，高度按 WGS84 估算。卫星位置是根数推演，不含实时遥测。中值历元偏离系统时刻超过三天时回到该历元并显示历史回放。剔除偏离起点超过三天或无法推演的卫星。
- 遵循 [CelesTrak 使用约定](https://celestrak.org/usage-policy.php)，卫星目录至少间隔两小时更新，使用共享记录、锁和失败退避。默认缓存位于 `%USERPROFILE%\AppData\LocalLow\MapboxGLNative\cache\gfs-025`。也可设置 `MAPNATIVE_CACHE_DB` 指向原应用的地图数据库路径，仅读写同目录下的 `gfs-025`。`MAPNATIVE_OFFLINE=1` 禁止网络请求。
- 太阳使用近似黄经与恒星时，月亮采用截断月球级数。日月均使用球面三角网格，月面使用 LROC 纹理并近似同步自转，按月球指向太阳的方向计算受光。详情卡的百分比是从地球所见的亮面，绕场景旋转时相机所见亮面会改变。隐藏太阳仍保留地球和月球的光照。太阳表面纹理由程序生成。银河背景按恒星时和观察方向投影，亮度、色调与缩放为显示效果调整，仅作视觉参考。经纬度对应地心方向，卫星详情使用星下点大地纬度。
- 24 颗彗星来自 [MPC CometEls](https://minorplanetcenter.net/iau/MPCORB/CometEls.txt)，24 颗小行星中 6 颗来自 [NASA/JPL SBDB](https://ssd-api.jpl.nasa.gov/doc/sbdb.html)，18 颗来自 [MPC NEA](https://minorplanetcenter.net/iau/MPCORB/NEA.txt)。2026-12-24 获取的轨道参数和历元见 `assets/bodies.json`。轨迹每 12 小时采样一次，消去各采样时刻的地球自转，再按当前相机和恒星时投影。以一小时时间轴的起点为中心缓存前后各 365 天的采样，拖动和切换时长复用缓存，当前位置单独更新。轨迹表示以地心为参考的近似运动，远距离目标在这段时间可能只移动几个像素。采用两体椭圆或双曲线近似，未考虑行星摄动、光行时和彗星喷气。彗尾只表示背向太阳的方向。适合展示，不能用于精密观测或风险评估。小天体轨道根数随版本更新。维护者可在干净构建目录下用 Python 3 和 curl 执行 `python tools/catalog.py` 重建。
- [JPL CAD](https://ssd-api.jpl.nasa.gov/doc/cad.html) 联网时查询未来 30 天内距地球不超过 0.05 AU 的近地天体，成功缓存后一天内复用。TDB 转 UTC 采用 2026 年附近的 69.184 秒近似。
- QML `MapItem` 使用 `libqmapnative.dll` 内的卫星专题地球与昼夜着色器。`QMapNativeOrbitalCamera` 调用引擎的 `OrbitalCamera` 做投影和背面遮挡，地表图集只在样式加载时安装，相机变化只更新 54 × 2 的参数图。卫星、天体、轨迹与旧版 QPainter 标签由 Qt Quick 批量合成。普通播放每 125 毫秒更新位置，加速播放每 16 毫秒更新位置。拖动独立于推演定时器。原专题的过境预报、星链热力图和模拟链路仍在 MapNative 原入口。

## 卫星详情

启动时不预选卫星。宽屏下目录和目标详情共用左侧位置。窗口宽度小于 1080 时从左上角打开目录，选中目标后显示简卡，点击「卫星详情」展开。小于 660 时点右上角信息按钮使用相机工具和轨迹设置。短窗口可折叠图层查看刷新按钮。滚轮在详情中滚动资料，在地球上缩放。点击地图标记保留当前视角，右侧定位按钮飞向所选目标。可搜索 `66113` 或 `25544` 查看星链和国际空间站。

- 飞行高度取 SGP4 位置相对 WGS84 椭球面的高度，速度为惯性系速度。近、远地点取 SGP4 历元平均轨道和 WGS72 赤道半径。周期取输入平均运动，轨道类型按平均高度范围与周期粗分。日照根据卫星所见日地视圆的分离角估计，分为阳光照射、地球半影和地球本影，忽略大气折射。轨道历元与相对时间均参照当前推演时刻。
- 发射资料由 [CelesTrak SATCAT](https://celestrak.org/pub/satcat.csv) 按 NORAD 编号提取，2026-12-25 本地生成，覆盖内置 GP 的 16,976 条记录。发射场按目录列出的基地或靶场显示，归属字段可能是国家、组织或待确认。卫星轨道在线刷新后新增的未匹配目标显示暂无资料。可用 `python tools/launch.py satcat.csv` 重建。参见[目录说明](https://celestrak.org/satcat/satcat-format.php)、[归属代码](https://celestrak.org/satcat/sources.php)和[发射场代码](https://celestrak.org/satcat/launchsites.php)。
- 国际空间站照片为 [NASA ISS066-E-081311](https://images-assets.nasa.gov/image/iss066e081311/iss066e081311~medium.jpg)。[合作机构](https://www.nasa.gov/international-space-station/space-station-facts-and-figures/)和[组装历史](https://www.nasa.gov/history/25-years-ago-nasa-partners-begin-space-station-assembly/)来自 NASA。国际空间站的发射日期和场地对应曙光号舱段。

## Windows 构建和回归

需要 CMake 3.24+、Ninja、Qt 6.11.1 MinGW x64 和 GCC 13.1.0，与随仓库提供的 SDK 保持一致。Qt 模块包括 Quick、Quick Controls、Quick Effects、Shader Tools (qsb)、OpenGL、Network、Concurrent、SVG 和 Test。`windows.cmd` 默认使用 D 盘 Qt，可覆盖 `QTDIR` 和 `QTTOOLS`。直接运行脚本会构建、测试并启动。`windows.cmd test` 仅构建与测试，`windows.cmd package` 部署到 `dist`。可用 `-DBUILD_TESTING=OFF` 单独构建。默认采用 MapNative OpenGL 与 Qt Quick OpenGL 共用帧缓冲。`QSG_RHI_BACKEND=vulkan` 使用 Vulkan 地图和 Vulkan 合成，`QSG_RHI_BACKEND=d3d11` 使用 Vulkan 地图和 D3D11 合成。Vulkan 在进程内编译共享 GLSL，无外置 SPIR-V 文件。

更新 SDK 时从 MapNative 源码根目录执行以下命令，按需调整构建和安装路径。正常构建无需此步骤。

```powershell
cmake --build build-qt6 --target mapnative-quick
cmake --install build-qt6 --component MapNativeQuick --prefix ../OrbitView/thirdparty/mapnative
```

`physics` 检查原项目的三组 SGP4 坐标、日月独立参考、彗星距离和交互状态。`input` 通过 Qt Test 对真实 QML 窗口发送鼠标键盘事件。`categories` 检查分类多选、整组选取、独显、列表定位、星链互不干扰和窄屏滚动。`adaptive` 检查六种尺寸、紧凑目录、详情卡、工具位置和模拟双指缩放。`starlink-only` 验证直达星链模式。`quick-opengl`、`quick-d3d11` 与 `quick-vulkan` 在固定 UTC 检查实际后端、拾取和截图。测试只用内置快照。

## Windows 连续拖动测试

在配置好 Qt 与 MinGW 的 PowerShell 里执行下列命令。窗口收到 `frameSwapped` 后旋转 5 个逻辑像素，预热 6 帧后统计帧间隔。默认暂停在快照时刻，分别测总览下隐藏卫星、隐藏卫星放大三倍、隐藏所有目标、精选，以及近景下仅星链和全部卫星。设置 `ORBITVIEW_TRAIL_DAYS=365` 可测试最长轨迹。设置 `ORBITVIEW_MAXIMIZE=1` 可最大化测试，`ORBITVIEW_PLAY=1` 或 `60` 可同时播放。结果反映窗口换帧速度，受显示器刷新率限制。

```powershell
$env:MAPNATIVE_OFFLINE = '1'
$env:ORBITVIEW_FIXTURES = '1'
$env:QT_QUICK_CONTROLS_STYLE = 'Basic'
$env:ORBITVIEW_BENCH = '150'
.\build\orbit-input.exe panBenchmark -o -,txt
```

## 署名

- 银河背景取自 NASA Scientific Visualization Studio 的 [Deep Star Maps 2020](https://svs.gsfc.nasa.gov/4851/)，可视化作者 Ernie Wright。使用赤道坐标版 `starmap_2020_8k.exr`，源数据包括 Hipparcos-2、Tycho-2、Gaia DR2 星表。`tools/galaxy.py` 将星光和银河亮带分别调色，重投影为带边界扩展的六面图集 `assets/galaxy.jpg`，随应用离线加载。

- 地表来自 NASA Earth Observatory 的 Blue Marble 2004 年 12 月与 Black Marble 2016 年合成图。海陆掩码来自 Natural Earth。月球纹理来自 NASA Scientific Visualization Studio、NASA/GSFC/Arizona State University 的 LROC。
- `vendor/SGP4.cpp` 和 `SGP4.h` 取自 python-sgp4 2.27 源码包内的 Vallado 实现。见 `vendor/LICENSE` 和 `vendor/MapNative-LICENSE.md`。Windows 包内分别为 `SGP4-LICENSE.txt` 和 `MapNative-LICENSE.md`。MapNative 许可见 `licenses/mapnative`。Qt 运行库由 windeployqt 动态部署。此包用于本地验证，未签名。
