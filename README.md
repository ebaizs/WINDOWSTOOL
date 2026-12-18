# WINDOWS助手｜项目说明与更新记录

> 本文档统一汇总项目说明、版本修改记录、构建部署说明和测试清单。旧版说明仅用于追溯；与当前源码或构建脚本冲突时，以当前源码和根目录当前脚本为准。

**整理日期：2026-12-18**  
**本次改造：截图标注界面、马赛克工具、交互布局及文档归档。**

## 目录

- [当前功能与界面说明](#当前功能与界面说明)
- [截图标注工具使用方法](#截图标注工具使用方法)
- [构建与部署](#构建与部署)
- [本次验收清单](#本次验收清单)
- [历史更新记录](#历史更新记录)
- [文档归档规则](#文档归档规则)

## 当前功能与界面说明

### 2026-12-18｜截图标注界面更新

1. **新增马赛克工具**：在图片上拖动鼠标框选矩形区域，松开后将选区像素化；可连续框选多个区域。
2. **马赛克块大小**：提供 8 px、12 px、18 px 三档，默认 12 px；选择值保存在用户设置中。
3. **撤销与重做**：马赛克会记录编辑前的底图和标记状态，可通过工具栏按钮或 Ctrl+Z / Ctrl+Y 撤销、重做；与裁切共用画布状态历史。
4. **参考图式双层工具栏**：底部第一排仅显示图标按钮，包含标注工具及操作；第二排位于其下方，根据当前工具显示对应属性。
5. **动态属性栏**：按工具显示颜色、线宽、线型、字号、文字输入或马赛克块大小；不适用的属性控件隐藏，属性组居中排列。
6. **扁平化美化**：图标按钮采用轻量圆角、浅色边界、悬停和选中反馈；保存使用主强调色，取消为低强调样式；工具名称通过悬停提示查看。
7. **补齐重做按钮**：主工具栏增加重做图标，与已有 Ctrl+Y 功能对应。

### 当前标注工具与操作

- 工具：选择/移动、裁切、画笔、矩形、椭圆、圆形、文字、自由涂鸦、箭头、长度标记、序号标记、马赛克。
- 操作：撤销、重做、删除选中标记、清空标记、滚动长截图、OCR、翻译、保存、取消。
- 颜色、线宽、线型、字号、文字内容和马赛克块大小按当前工具或选中标记动态显示。

### OCR 与翻译（按当前构建脚本核对）

- 当前 `build_manual.bat` 编译 `src/windows_ocr.cpp`，主程序调用 Windows 原生 `Windows.Media.Ocr`。
- 翻译由 `src/translator.cpp` 提供 Microsoft Translator Text Translation REST API v3 客户端，目标语言默认简体中文（`zh-Hans`）。
- 翻译密钥通过 Windows DPAPI 保护；翻译历史使用本地 SQLite 保存。旧版说明记录的历史记录上限为最近 300 条。
- Windows OCR 需要目标系统具有可用的 OCR 语言组件。普通 EXE 环境是否能在特定 Windows 版本上调用成功，应以目标系统实测为准。
- **PP-OCRv6/.NET 10 状态说明**：压缩包中包含 `ocr-worker`、`src/ocr_worker.cpp` 和 V2.2.0 相关说明，但当前 `build_manual.bat` 未将 `src/ocr_worker.cpp` 纳入主程序编译，`build_release.bat` 也未复制 worker 运行目录。因此该 worker 代码目前不能视为已集成进当前发布包，.NET 10 也不是当前根目录构建脚本的必需依赖。

## 截图标注工具使用方法

1. 打开图片记录并进入标注编辑器。
2. 在底部第一排选择图标；将鼠标停留在图标上可查看名称及操作提示。
3. 在图片上绘制标记，或拖动鼠标框选裁切/马赛克区域。裁切完成后自动回到选择工具；马赛克工具保持选中，方便连续处理多个区域。
4. 选择马赛克后，第二排显示 8/12/18 px 三档块大小。调整后对下一次框选立即生效。
5. 使用撤销/重做图标或 Ctrl+Z / Ctrl+Y 回退、恢复。
6. 点击保存图标提交编辑结果，点击取消图标关闭编辑器且不保存。

> 马赛克直接写入编辑底图，不是独立的矢量标记；撤销/重做通过底图快照恢复马赛克或裁切前后的状态。

## 构建与部署

### 当前本地构建

1. 在 Windows 10/11 x64 安装 Visual Studio 2022，选择“使用 C++ 的桌面开发”及 Windows 10/11 SDK。
2. 运行 `build_manual.bat`，脚本自动查找 VS2022 x64 MSVC 环境，编译后在根目录生成 `app.exe`。
3. 生成发布目录和安装程序时，再安装 NSIS 3.x，并确保 `makensis.exe` 位于 PATH。
4. 运行 `build_release.bat`，生成 `dist\WINDOWS助手.exe` 和 `dist\WINDOWS助手_Setup.exe`。
5. `build_msix.bat` 当前是兼容入口，内部转调 `build_release.bat`，不再执行旧 MSIX/CER 流程。

### 当前构建脚本依赖

- Visual Studio 2022 x64 MSVC，C++20。
- Windows 10/11 SDK（Win32、Windows OCR、资源编译）。
- NSIS 3.x（仅生成安装程序时需要）。
- 当前根目录构建脚本不调用 .NET SDK，也不部署 PP-OCRv6 worker 目录。

### 旧版构建流程提示

- V2.1.0–V2.1.2 的部分历史文档描述 MSIX、CER 证书和 OCR Bridge DLL；后续 V2.1.3 起已有直接 EXE 方案，当前以 `build_release.bat` 为准。
- `.github/workflows/main.yml` 仍保存旧 MSIX 工作流定义，与当前本地直接 EXE 构建脚本不一致。不能依据旧 workflow 名称推断其产物已切换为直接 EXE。
- `packaging/msix/` 中的资源、脚本和说明属于历史 MSIX 流程，供追溯使用。

## 本次验收清单

### 截图标注界面

- [ ] 打开截图记录，确认底部两排工具栏均正常显示，所有工具与操作按钮只有图标。
- [ ] 悬停图标，确认工具提示内容正确。
- [ ] 调整窗口尺寸，确认图标组、操作按钮与保存/取消无重叠；尤其检查最小窗口尺寸。
- [ ] 选择画笔、形状、文字、长度、序号及马赛克，确认属性栏只显示适用属性。
- [ ] 切换浅色/深色主题，检查背景、按钮、边框和文字对比度。

### 马赛克与历史记录

- [ ] 分别使用 8 px、12 px、18 px 框选区域，确认像素块粗细不同。
- [ ] 测试图片边缘、很窄的选区和透明 PNG。
- [ ] 连续处理多个区域，确认每次操作均生效。
- [ ] 使用工具栏撤销和 Ctrl+Z 撤销马赛克；使用工具栏重做和 Ctrl+Y 恢复。
- [ ] 交替执行裁切、马赛克、撤销和重做，确认底图与标记状态恢复正确。
- [ ] 保存后重新打开图片，确认马赛克结果已写入；取消后确认原记录未被覆盖。

### 原有功能回归

- [ ] 测试画笔、矩形、椭圆、圆形、文字、涂鸦、箭头、长度和序号工具。
- [ ] 测试删除、清空、长截图、OCR、翻译、保存、取消。
- [ ] 测试不同 DPI、屏幕分辨率和窗口尺寸变化。

> 本次运行环境不是 Windows，不能调用 MSVC/Windows SDK，也不能运行 Win32 桌面程序。因此这里只做源码静态检查和文档整理；以上 Windows 编译与实机验收仍需在目标 Windows 电脑上执行，不代表已通过。

## 历史更新记录

原始说明中部分条目没有公历日期，因此不补造具体日期；有版本号的记录按版本倒序排列，并在各版本下按功能分类。相同正文的重复文件合并显示一次。


### V2.2.0


#### OCR 与翻译


##### WINDOWS助手 V2.2.0 改造说明


**一、OCR 引擎**
1. 新增 PP-OCRv6 Tiny 本地 CPU OCR 工作进程，使用 Sdcb.SimdPaddleOCR 2.0.0 和 ChineseV6Tiny 模型包 1.0.1。
2. C++ 主程序通过命名管道与常驻 .NET 10 OCR worker 通信；worker 首次识别时加载模型，后续请求复用模型。
3. PP-OCRv6 不可用时自动回退 Windows.Media.Ocr。
4. OCR 结果返回全文、行框、字符框、字符文本起点/长度和原始图片尺寸。所有坐标以原始 PNG 像素为基准。

**二、图文联动**
1. 左侧显示原图，右侧显示纯文本。
2. 图片文字框绘制细线提示；左图拖选文字会同步选中右侧内容。
3. 右侧选中文本也会同步高亮左图对应字符区域。
4. Ctrl+A、Ctrl+C 和复制按钮支持全文/所选文字。
5. OCR 后台运行，避免模型首次加载阻塞 UI。

**三、翻译整合**
1. 继续使用 Microsoft Translator Text Translation REST API v3，目标语言默认 zh-Hans，源语言自动检测。
2. 按 OCR 行/段落批量发送数组请求，每次最多 25 段、最多 4,500 个 UTF-16 单元；长段自动分块，逐项映射响应，保留原图文字区域关系。
3. 翻译完成后在原图叠加译文，可显示/隐藏原位译文图层。
4. 右侧显示原文和译文，分别支持选择和复制；原文栏与左侧原图也支持双向选择。
5. DPAPI 密钥保护及 SQLite translations 历史沿用既有实现，最多保留最近 300 条；自动识别后先查完全匹配缓存，手动点击“重新翻译”强制联网。

**四、构建**
1. 新增 .NET 10 自包含 worker 发布步骤。
2. build_manual.bat 需要 Visual Studio 2022 x64 C++ 工具、Windows SDK 和 .NET 10 SDK。
3. build_release.bat 生成 dist\WINDOWS助手.exe、dist\ocr\ 运行目录及 NSIS 安装包。
4. 便携使用时主 EXE 必须与 ocr 子目录放在一起。

**五、尚需 Windows 实机验收**
当前环境不具备 Windows MSVC、.NET 10 SDK 和 Windows 桌面环境，因此本次不能声称已通过 Windows 编译或模型/接口实测。需重点验收：中文/英文混排坐标、双向选区、不同 DPI、透明 PNG、超长 OCR 行、Azure 凭据区域配置、Translator 批量响应映射、原位译文背景取样及 worker 关闭回收。


---


#### 测试与验收


##### WINDOWS助手 V2.2.0 Windows 实机验收清单


A. 构建与部署
[ ] 安装 Visual Studio 2022 x64 C++ 工具、Windows SDK、.NET 10 SDK 和 NSIS。
[ ] 运行 build_manual.bat，确认生成 app.exe 与 build\ocr\LinuoOcrWorker.exe。
[ ] 运行 build_release.bat，确认 dist\ocr 下包含 worker 自包含运行文件。
[ ] 单独复制 dist\WINDOWS助手.exe 到另一目录，确认 OCR 提示缺少 worker；复制整个 dist 目录后 OCR 可正常启动。
[ ] 安装 NSIS 安装包，确认 $INSTDIR\ocr 文件存在，卸载后工作进程退出且 OCR 目录清理。

B. OCR 引擎
[ ] 首次运行 PP-OCRv6 Tiny 成功加载；第二次识别确认复用 worker，不重新加载模型。
[ ] 中文、英文、数字、中英混排、标点、表格、双栏和竖排样本。
[ ] 小字号、细字体、浅色/深色背景、透明 PNG、裁切后的图片。
[ ] worker 不存在或模型加载失败时自动切换 Windows OCR。
[ ] Windows OCR 语言组件缺失时，界面显示可理解的备用引擎错误。

C. 图文联动
[ ] 左图鼠标拖选字符，右侧文字选区完全对应。
[ ] 右侧鼠标拖选、Shift+方向键、Ctrl+A，左图高亮对应字符。
[ ] 选择后 Ctrl+C 复制所选文字；无选区时复制全文。
[ ] 125%、150%、200% 缩放和多显示器不同 DPI 下坐标无明显偏移。
[ ] 切换窗口、滚动文本、关闭窗口时无崩溃或卡死。

D. 翻译
[ ] 配置 Azure Translator 单服务 Global 密钥（区域留空）和区域资源密钥（填写区域）。
[ ] 多行识别按数组批量发送；每批不超过 25 段和 4,500 个 UTF-16 单元，响应逐行返回，不错位。
[ ] 单行超过批次上限时自动分块翻译，不发生请求超限或段落错位。
[ ] 原文栏拖选与左侧图片双向联动；原文和译文分别支持选中复制。
[ ] 自动翻译时先命中相同原文/目标语言缓存；点击“重新翻译”应强制走 Translator API。
[ ] 显示/隐藏原位译文；对浅色、深色、图片背景测试遮盖色与文字可读性。
[ ] 网络断开时完全匹配 SQLite 历史缓存可回退；无缓存时显示真实失败原因。
[ ] 连续重新翻译后 SQLite 最多保留 300 条。
[ ] 关闭翻译窗口时后台请求完成后不会访问已销毁窗口。


---


### V2.1.6


#### 截图界面与交互


##### WINDOWS助手 V2.1.6 截图界面与防闪烁改造说明


本次基于 V2.1.5-MSIX 源码修改，保持 C++ / Win32 / GDI+ / MSVC 工程结构，不增加 .NET 运行依赖。

**一、截图选区闪烁优化**
1. 截图覆盖层新增持久化离屏双缓冲，不再直接在屏幕 DC 上逐步绘制整帧。
2. WM_PAINT 先在内存 DC 中完成绘制，再通过一次 BitBlt 提交到屏幕，减少中间绘制状态被用户看到的机会。
3. 鼠标拖动时只使旧选区和新选区（含尺寸标签及边缘留白）失效，不再每次都请求整个虚拟桌面重绘。
4. 内存位图按虚拟桌面尺寸创建并复用，避免每次 WM_PAINT 创建/销毁大尺寸位图。
5. 通过裁剪区限制离屏重绘范围，未变化的屏幕区域不重复绘制。
6. 覆盖层销毁时释放双缓冲 GDI 资源，避免反复截图造成 GDI 句柄累积。

**二、现有截图编辑器情况**
原项目编辑画布已经具备持久化 back buffer，并通过 BitBlt 一次提交画面；本次保留这一结构。标注工具、裁切撤销、OCR、翻译、长截图和历史记录均未删除或改写其业务逻辑。

**三、编译说明**
使用 Visual Studio 2022 / MSVC 按原项目 build_msix.bat 或 GitHub Actions 工作流构建。
本工作环境不具备 Windows SDK / MSVC，未在此处执行 Windows 原生编译和运行验证。请在 Windows 机器上编译后重点测试：多显示器、高 DPI、快速拖动选区、取消截图、连续截图以及编辑器缩放/标注。


---


### V2.1.5


#### OCR 与翻译


##### WINDOWS助手 V2.1.5 - Windows 原生印刷体 OCR（原图定位显示）


本版本参考 QuickClipboard 0.2.0 的 OCR 调用方式，在 WINDOWS助手 主程序中直接调用 Windows.Media.Ocr。OCR 实现已编译进 WINDOWS助手.exe，不再加载独立 LinuoOcrBridge.dll。

程序不使用 Tesseract、不附带第三方 OCR 模型，也不会把识别图片上传到网络。可以直接运行 dist\WINDOWS助手.exe，或运行 dist\WINDOWS助手_Setup.exe 安装。安装包不再需要 MSIX、CER 证书或单独 OCR DLL。

重要兼容性说明：微软当前文档将 Windows.Media.Ocr 标注为需要桌面 Package Identity 的 API。QuickClipboard 0.2.0 的公开源码采用在应用主进程直接调用 Windows.Media.Ocr 的方式。本版本按该方式尝试调用，并移除了此前“无 Package Identity 就直接阻止”的判断。由于微软文档仍有 Package Identity 限制，普通 EXE 能否调用成功必须在目标 Windows 版本上实测；如果系统拒绝，程序会显示实际 HRESULT，不会再把所有错误误报为 DLL 加载失败。

语言支持：默认优先简体中文（zh-CN），其次繁体中文（zh-TW）、系统用户语言，最后英文（en-US）。如果没有可用识别语言，请在 Windows 设置 → 时间和语言 → 语言和区域 → 对应语言 → 语言选项中安装“光学字符识别（OCR）”可选功能。无需下载独立模型。

识别质量优化：小图自动放大、轻度对比度增强、保留按行输出并清理中文字符间多余空格；图片标记界面可先裁切后识别。

构建：安装 Visual Studio 2022 x64 C++ 工具、Windows SDK 和 NSIS 3.x，然后运行 build_release.bat。build_msix.bat 现在保留为兼容入口，但不再构建 MSIX。


V2.1.5 识别结果显示：左侧显示原图，并在识别文字位置绘制细横线；右侧为固定宽度 360px 的纯文本栏，支持选中、Ctrl+A 和 Ctrl+C。翻译按钮内置 Microsoft Translator REST API v3 客户端，首次使用需配置自己的 Azure Translator 订阅密钥；密钥通过 DPAPI 加密保存在本机。翻译成功记录保存到 SQLite。


---


##### WINDOWS助手 V2.1.5 OCR 界面调整说明


本次仅调整图片文字识别结果的显示方式，保留 Windows.Media.Ocr 识别引擎和 Microsoft Translator 翻译流程。

1. OCR 结果由原来的“空白画布上逐行显示可选文本框”改为左右并排布局。
2. 左侧显示本次识别的原图，按图片原始宽高比缩放适配窗口。
3. 每行识别文字根据 Windows OCR 返回的原图坐标，在图片对应文字区域下沿绘制一条细横线，方便定位。
4. 右侧为固定 360px 宽度的纯文本栏，高度与左侧图片区域相同；识别内容集中显示在一个只读多行文本框中。
5. 右侧文本支持鼠标选择、Ctrl+A 全选和 Ctrl+C 复制，不再创建逐行浮动文本框。
6. OCR 窗口尺寸根据原图比例与当前显示器工作区自动适配；窗口可以正常调整大小，文本栏宽度保持 360px。
7. 翻译功能、Microsoft Translator 配置、SQLite 翻译历史及其他截图/标记功能均不变。

构建：运行 build_release.bat，或使用 GitHub Actions 的 Build WINDOWS助手 Direct EXE 工作流。


---


#### 构建部署与编译修复


##### WINDOWS助手 V2.1.5 直接 EXE 云端编译说明


1. 将本目录完整源码推送到 GitHub 仓库 main 分支。
2. 打开仓库 Actions。
3. 选择 “Build WINDOWS助手 Direct EXE (MSVC)”，点击 Run workflow。
4. 构建成功后，在该次运行页面底部 Artifacts 下载 WINDOWS助手-V2.1.5-原图定位OCR与内置翻译版。
5. 压缩包内有两个文件：
   - WINDOWS助手.exe：便携版，解压后可直接运行。
   - WINDOWS助手_Setup.exe：NSIS 单文件安装器，运行后安装到 Program Files 并创建开始菜单快捷方式。

本版本将 Windows.Media.Ocr 直接编译进主程序，不生成 OCR 桥接 DLL、MSIX 或 CER 证书，也不要求 Tesseract 或单独 OCR 模型。

重要说明：本版本参考 QuickClipboard 0.2.0 的 qcocr 调用方式，在普通 EXE 进程中直接调用 Windows.Media.Ocr。微软当前文档仍将此 API 标注为需要 Package Identity；因此请在目标 Windows 10/11 x64 机器上实测。若系统拒绝调用，程序会显示 HRESULT，不能保证所有 Windows 版本均可在无包身份时识别。


---


##### WINDOWS助手 V2.1.5 — 单 EXE + NSIS 安装包


主 EXE 内置 Windows 原生 OCR 调用，并集成 Microsoft Translator 官方 REST API v3 客户端。

构建产物：
- `dist/WINDOWS助手.exe`：便携版主程序。
- `dist/WINDOWS助手_Setup.exe`：NSIS 安装器，内部仅包含主程序 EXE。

OCR 不需要 Tesseract 或独立模型。翻译使用 Microsoft Translator 联网服务；用户首次使用时，在程序内输入自己的 Azure Translator 订阅密钥和资源区域。密钥通过 DPAPI 加密存储在本机，不包含在安装包中。

翻译历史写入本地 SQLite 数据库。联网失败时可对相同原文使用已有历史译文缓存；没有缓存时会明确提示联网翻译失败。

构建前需要 Visual Studio 2022 x64 C++ 工具、Windows 10/11 SDK 和 NSIS 3.x。


---


##### WINDOWS助手 V2.1.5 MSVC GDI+ 编译错误修复说明


本次修复针对 GitHub Actions 中 src/text_services.cpp 的 MSVC 编译错误：

1. 将 OCR 横线绘制坐标类型 REAL 改为 Gdiplus::REAL，明确使用 GDI+ 命名空间内的浮点类型。
2. 将 GDI+ DrawRectangle 的四个参数显式转换为 INT，明确匹配整数重载，避免 LONG 参数在 INT/REAL 重载间产生歧义。
3. 未修改 OCR 识别逻辑、文字坐标计算、右侧 360px 纯文本栏、翻译接口及 SQLite 历史记录功能。

验证：已对源码进行静态检查，确认相关声明及调用已修正。本次执行环境不包含 Windows SDK/MSVC，不能在此处替代 GitHub Actions 完成 Windows 原生编译；请重新运行原工作流验证。


---


### V2.1.4


#### OCR 与翻译


##### WINDOWS助手 V2.1.4 修改说明


**一、OCR 识别结果**
1. 移除识别结果窗口左侧原图预览。
2. Windows OCR 同时返回识别文本及位置；每行位置由该行所有 OcrWord.BoundingRect 合并计算。
3. Windows.Media.Ocr 的 OcrLine 本身没有 BoundingRect；程序遍历 OcrLine.Words()，合并每个 OcrWord 的 BoundingRect，再按比例映射回原始 PNG 像素。
4. 结果窗口使用无原图的位置画布，按原图相对坐标放置可选择的只读文本框；支持鼠标拖选、Ctrl+C 和复制全部。

**二、内置翻译**
1. 移除 LinuoTranslateFn 预留接口和“翻译接口预留”提示。
2. 翻译按钮先调用当前编辑画布的 Windows 原生 OCR，然后调用 Microsoft Translator Text Translation REST API v3。
3. 默认目标语言为中文（简体，zh-Hans），原文和译文并排显示。
4. 支持分别复制原文和译文。
5. Microsoft Translator 需要用户自己的 Azure Translator 订阅密钥；密钥和可选/必填区域由程序内翻译设置收集，并用 Windows DPAPI 按当前用户加密保存。密钥不嵌入程序。
6. 翻译结果保存到原有本地 SQLite 数据库的 translations 表，最多保留最近 300 条。联网失败时，只对完全匹配的原文和目标语言回退到历史缓存。
7. 主设置窗口中旧的“文字识别与翻译接口”预留状态区移除。

**三、构建**
1. build_manual.bat 新增 src/translator.cpp。
2. 新增链接库 winhttp.lib 和 crypt32.lib。
3. NSIS 安装器版本号更新为 2.1.4。
4. GitHub Actions 产物名称更新为 WINDOWS助手-V2.1.4-原生OCR与内置翻译版。

注意：联网翻译并非操作系统离线内置模型。程序内置的是微软官方 Translator API 客户端，实际翻译需要联网和有效密钥；SQLite 仅提供已有译文缓存。


---


#### 构建部署与编译修复


##### WINDOWS助手 V2.1.4 MSVC 构建错误修复说明


修复原因
Windows.Media.Ocr 的 OcrLine 类型没有 BoundingRect 属性。位置数据由 OcrLine.Words() 返回的 OcrWord 提供，每个 OcrWord 都有 BoundingRect。

本次修改
1. 删除对 line.BoundingRect() 的错误调用。
2. 遍历每一行的 Words() 集合，读取每个单词的 BoundingRect。
3. 将单词矩形合并为整行矩形（最小 X/Y 与最大 Right/Bottom），作为位置文本框的点击/选择区域。
4. 处理后坐标仍按 OCR 预处理图与原图的缩放比例映射回原图像素。
5. 即使某行意外没有有效单词坐标，仍保留该行到完整纯文本结果；仅不创建没有有效坐标的位置文本框。

涉及文件
src/windows_ocr.cpp

构建
仍使用原来的 build_manual.bat /nopause。GitHub Actions 编译失败发生在 C++ 编译阶段，与 MSIX 签名或证书步骤无关。

验证状态
已依据 Microsoft Windows.Media.Ocr API 定义核对 OcrLine.Words 与 OcrWord.BoundingRect 的成员关系，并检查修复后的源码及 ZIP 完整性。当前执行环境没有 Windows SDK/MSVC，未在此处完成 Windows 实际编译；请重新运行 GitHub Actions 验证。


---


### V2.1.3


#### OCR 与翻译


##### WINDOWS助手 V2.1.3 - 直接 EXE 原生 OCR 改造说明


参考对象：QuickClipboard 0.2.0（用户提供的安装程序；公开标签源码为 Apache-2.0）。参考其 src-tauri/Cargo.toml 中的 qcocr 依赖、commands/ocr.rs 对 recognize_from_bytes 的调用，以及 qcocr 对 Windows.Media.Ocr 的直接调用方式。

本次改造：
1. 新增 src/windows_ocr.cpp，将 Windows.Media.Ocr/C++ WinRT 实现编译进主程序 app.exe。
2. 移除 LoadLibraryW、LinuoOcrBridge.dll 和单独 DLL ABI。
3. 移除 OCR 调用前对 MSIX Package Identity 的人为硬拦截，直接调用 Windows OCR；失败时返回实际 HRESULT 和 Package Identity 诊断信息。
4. build_manual.bat 将 src/windows_ocr.cpp 纳入主程序并链接 windowsapp.lib。
5. 改用普通 NSIS 安装器：只封装 WINDOWS助手.exe，不再生成 MSIX、CER 或安装证书。
6. GitHub Actions 只构建并上传 WINDOWS助手.exe 与 WINDOWS助手_Setup.exe，不再要求 MSIX_PFX Secrets。
7. 保留原有图片标记、OCR 结果窗口、截图/剪贴板及其他功能。

重要边界：微软当前 Windows.Media.Ocr 文档仍说明此 API 仅支持具有 Package Identity 的桌面应用。QuickClipboard 0.2.0 的公开源码实际选择了直接调用模式，本版照此实现，但没有在当前 Linux 环境对 Windows OCR 作运行时验证。若目标 Windows 拒绝 API 调用，OCR 结果窗口会显示 HRESULT；这时需根据具体 HRESULT 决定是否仍须采用 Package Identity，而不能把“NSIS 单 EXE 安装器”误认为可以自动提供 Package Identity。

构建方式：Windows 10/11 x64，Visual Studio 2022 C++ x64、Windows SDK、NSIS 3.x。运行 build_release.bat；GitHub Actions 可运行 Build WINDOWS助手 Direct EXE (MSVC)。


---


#### 其他功能与修复


##### WINDOWS助手 V2.1.3 直接 EXE 版本说明


此版本已取代此前的 MSIX/CER 安装流程。

请将压缩包内全部源码更新到 GitHub 仓库，运行 Actions 中的 “Build WINDOWS助手 Direct EXE (MSVC)” 工作流。

构建产物：
- WINDOWS助手.exe：便携运行，不需要安装。
- WINDOWS助手_Setup.exe：单文件 NSIS 安装器。

本版本将 Windows.Media.Ocr 编译进主程序，不再单独提供或加载 LinuoOcrBridge.dll，不生成 MSIX，也不需要用户导入 CER 证书。

说明：此版本按 QuickClipboard 0.2.0 的直接 Windows.Media.Ocr 调用模式实现。微软当前文档仍将该 API 标注为需要 Package Identity；是否能在普通 EXE 下成功，需在目标系统实测。


---


### V2.1.2


#### 截图界面与交互


##### WINDOWS助手 V2.1.2 功能调整说明


1. 图片预览浮窗增加右键菜单：删除、收藏/取消收藏、保存、编辑、复制到剪切板。
2. 切换正在预览的图片记录时，当前记录在列表中亮显；列表自动滚动到当前记录，滚动条滑块同步移动。
3. 图片裁切纳入编辑器撤销/重做历史；Ctrl+Z 和工具栏“撤销”均可撤销裁切，Ctrl+Y 可恢复裁切。
4. OCR 结果窗口改为左侧显示识别图片、右侧显示识别文本，窗口宽度固定不超过 400px，并提供复制文本按钮。

本次不修改 OCR 识别引擎及识别算法。原有 Windows OCR 桥接、MSIX Package Identity 和证书签名流程保留。


---


#### OCR 与翻译


##### WINDOWS助手 V2.1.2 — OCR 桥接加载诊断修复


本次针对 OCR 窗口误报“当前运行的是普通 EXE 版”进行修复。

1. 原问题
旧版 src/text_services.cpp 只要 LoadLibraryW 加载 LinuoOcrBridge.dll 失败，就直接显示“普通 EXE 版”。该提示并没有实际检查 MSIX Package Identity，因此 DLL 缺失、路径错误、依赖项错误等情况也会被误报。

2. 本次修改
- 先通过 GetCurrentPackageFullName 检查当前进程是否具有 MSIX Package Identity。
- 优先通过 GetCurrentPackagePath 获取 MSIX 实际安装目录，再定位 LinuoOcrBridge.dll。
- 分别识别“没有 Package Identity”“包内缺少 DLL”“DLL 文件存在但 Windows 加载失败”三种情况。
- DLL 加载失败时显示 DLL 路径和 Windows 错误码。
- 使用 LoadLibraryExW，并从 DLL 所在目录和标准 Windows 系统目录查找依赖项。
- MSIX 打包前检查 app.exe 与 LinuoOcrBridge.dll；打包后实际解包 MSIX，再核对两者确实进入安装包。
- 安装脚本在 Add-AppxPackage 后检查已安装包目录内 app.exe 和 LinuoOcrBridge.dll 是否存在。

3. 更新方法
将本 ZIP 源码更新到 GitHub 仓库，运行 Build WINDOWS助手 Single EXE Installer (MSVC)，重新下载 WINDOWS助手_Setup.exe 并安装。安装完成后从 Windows 开始菜单启动 WINDOWS助手。建议移除旧版普通 EXE 的任务栏固定项，避免误启动旧程序。

4. 说明
本次在 Linux 环境完成源码修改和静态检查，尚未在 Windows/MSVC 环境实际编译运行。若仍然加载失败，新版程序会显示具体错误码与 DLL 路径，可据此继续定位。


---


#### 构建部署与编译修复


##### WINDOWS助手 V2.1.2 — Windows 原生 OCR MSIX + NSIS 安装器


本项目使用 Windows 自带的 `Windows.Media.Ocr` 进行印刷体识别。该 API 要求桌面应用具有 Package Identity，因此必须通过 MSIX 安装运行。

## 生成单 EXE 安装包

在 GitHub Actions 手动运行 `Build WINDOWS助手 Single EXE Installer (MSVC)`，构建成功后只需下载 `WINDOWS助手_Setup.exe`。该单文件安装器已经内嵌已签名 MSIX、公开 CER 证书和安装脚本，不需要另外下载或手动导入证书。本机开发环境也可安装 VS2022/MSVC、Windows SDK、项目要求的 MinGW-w64 以及 NSIS 3.x，然后运行根目录 `build_msix.bat`。

## 兼容性

- Windows 10 版本 1809（Build 17763）及以上。
- Windows 11。
- 当前 MSIX 架构为 x64。

## 原生 OCR

安装器把主程序、`LinuoOcrBridge.dll` 和 MSIX 一并封装。最终通过 `Add-AppxPackage` 注册 MSIX，不是直接解压运行，因此保留 `Linuo.WindowsAssistant` Package Identity。系统 OCR 仍由 `Windows.Media.Ocr` 实现。

## 证书

单文件安装器内部包含 MSIX 配套的公开 CER。运行安装器时会先校验 MSIX 签名与 CER 指纹，再将公开证书导入 `LocalMachine\TrustedPeople`，最后安装 MSIX。证书必须与 MSIX 签名匹配，且 Manifest Publisher 必须与证书 Subject 完全一致。正式发布应使用固定的受信任代码签名证书；GitHub Actions 可配置 `MSIX_PFX_BASE64` 和 `MSIX_PFX_PASSWORD` 两个 Secrets 复用 PFX，确保版本升级时签名身份不变。PFX 私钥不会打包进安装器。

## OCR 语言

OCR 引擎优先尝试简体中文（zh-CN），其次繁体中文（zh-TW），然后回退到当前 Windows 用户语言和英文（en-US）。建议在 Windows“设置 → 时间和语言 → 语言和区域 → 对应语言 → 语言选项”中安装“光学字符识别（OCR）”可选功能。对较小截图会自动放大，并进行轻度对比度增强；输出按 OCR 行结构整理，自动清除中文字符之间多余的空格，同时保留英文和数字之间的正常空格。


---


##### WINDOWS助手 V2.1.2 — MSIX 单文件安装包修复说明


本次修复目标：GitHub Actions 最终只生成并上传一个 WINDOWS助手_Setup.exe，MSIX 安装包和公开签名证书不再要求用户分别下载。

修改内容：
1. 更新 .github/workflows/main.yml：MSVC 编译主程序和 OCR 桥接 DLL 后，生成并签名 MSIX。
2. Actions 自动安装 NSIS，调用 packaging/nsis/WINDOWS助手_Setup.nsi。
3. NSIS 将已签名 MSIX、公开 CER 证书和安装/卸载脚本合并到 WINDOWS助手_Setup.exe。
4. Actions 只上传 dist/WINDOWS助手_Setup.exe 作为最终交付物。
5. 支持通过 GitHub Secrets MSIX_PFX_BASE64 与 MSIX_PFX_PASSWORD 使用固定签名证书；PFX 私钥只在临时构建环境中使用，不会进入最终安装器。
6. build_msix.bat 本地构建同步增加 NSIS UTF-8 输入编码参数。

GitHub Actions 使用方法：
1. 将本 ZIP 中的源码覆盖/更新到 WINDOWSTOOL 仓库。
2. 推送到 main 分支，或在 Actions 中手动运行：Build WINDOWS助手 Single EXE Installer (MSVC)。
3. 构建成功后，在 Artifacts 中下载 WINDOWS助手-V2.1.2-单文件安装包。
4. 解压 Artifact 后只运行 WINDOWS助手_Setup.exe。安装器会校验证书、导入公开证书并安装 MSIX。

说明：
- 最终安装器内部包含公开 CER，不包含 PFX 私钥。
- 未配置固定 PFX Secrets 时，构建流程会生成本次构建使用的自签名证书，并将对应公开 CER 一并打包；这种方式适合测试，重新构建可能使用不同证书。
- 正式持续发布建议配置固定、受信任的代码签名证书。
- 当前交付为完整源码包，Windows 安装 EXE 需由 GitHub Actions 在 Windows runner 上实际构建生成。


---


##### WINDOWS助手 V2.1.2 - MSVC 编译修复说明


本次针对 GitHub Actions / Visual Studio 2022 MSVC 编译日志中的错误进行修复。

1. src/main.cpp
   - 修复 EnsureRecordVisibleInList() 中 std::max(1, g_geo.list.bottom - g_geo.list.top) 的 LONG/int 类型不一致问题。
   - 对 RECT 坐标显式转换为 int，避免 MSVC 无法推导 std::max 模板参数。

2. src/text_services.cpp
   - 移除多余的匿名 namespace 开启，使文件末尾的 namespace 闭合与文件开头匹配。
   - 确保 OpenOcrTool() 和 OpenTranslateTool() 保持与头文件声明一致的外部链接。
   - OCR 结果窗口布局中先将 RECT 的 LONG 坐标转换为 int，再执行 std::max。
   - 将编辑框宽度、内容高度和复制按钮横坐标拆分计算，避免 std::max 类型冲突造成 MoveWindow 连锁报错。
   - 修复图片预览区域宽高计算中的 LONG/int 类型混用。

说明：
- 日志中的 C4996（swscanf、wcsncpy）和 C4312（HMENU 类型转换）属于警告，不是本次构建失败的直接原因，本次未改动其行为。
- 当前环境无法启动 Visual Studio 2022 / Windows SDK，因此本次完成源码级修复与结构检查，最终 MSVC / MSIX 构建仍需在 GitHub Actions 或 Windows 开发环境中验证。


---


### V2.1.1


#### OCR 与翻译


##### WINDOWS助手 V2.1.1（Windows 原生 OCR 优化）


本版本保留 V2.0 系列的主程序功能，并将印刷体 OCR 从 Tesseract 改为 Windows 自带的 Windows.Media.Ocr。

快速构建：
1. 确认 build_manual.bat 中 MINGW_BIN 指向本机 MinGW-w64 的 bin 目录。
2. 安装 Visual Studio 2022 C++ x64 Build Tools 和 Windows 10/11 SDK。
3. 双击项目根目录的 build_msix.bat。
4. 脚本会编译 app.exe、编译 LinuoOcrBridge.dll、生成签名 MSIX 并尝试安装。
5. 安装后从 Windows 开始菜单启动“WINDOWS助手”以使用 OCR。

重要区别：
- build_manual.bat 仍可单独生成普通 app.exe，原有剪切板、截图、图片标记等功能不受影响。
- Windows.Media.Ocr 官方要求桌面应用具有 Package Identity，因此 OCR 必须从 MSIX 安装版运行；普通绿色版不能保证调用。
- 本版本不再需要 Tesseract、tesseract.exe、DLL 运行库或独立的 traineddata 文件。
- OCR 引擎优先使用简体中文（zh-CN），其次为繁体中文（zh-TW），再回退到 Windows 用户语言和英文（en-US）。可运行 ocr\Install-WindowsOcr-Languages.ps1 自动尝试安装中文和英文 OCR 组件。
- 手写体识别暂未启用，接口继续保留，后续独立接入。

构建环境：
- MinGW-w64 x64（原程序构建工具）。
- Visual Studio 2022 x64 C++ Build Tools（OCR 桥接 DLL）。
- Windows 10/11 SDK（C++/WinRT、MakeAppx、SignTool）。
- Windows 10 1809 / Build 17763 或更高版本。

开发签名证书仅用于本机测试。向其他电脑分发时，请使用受信任的代码签名证书。
更多说明见 ocr\README.txt 和 packaging\msix\README.md。


---


##### WINDOWS助手 V2.1.1 — Windows 原生 OCR 识别优化


本版在 V2.1.0 基础上优化 Windows.Media.Ocr 桥接模块，不更换 OCR 引擎，也不增加网络识别服务。

主要改进：
1. OCR 语言优先级调整为简体中文（zh-CN）→ 繁体中文（zh-TW）→ Windows 用户配置语言 → 英文（en-US）。
2. 不再直接返回 OcrResult.Text，而是逐行读取 OcrResult.Lines，保留 OCR 返回的行结构。
3. 自动清除中文汉字之间多余的空格，同时保留英文单词、数字和日期中的正常空格。
4. 对较小的截图自动放大（最大不超过 Windows OCR 支持的尺寸），并进行轻度对比度增强，帮助识别较小的工具栏文字。
5. 无可用 OCR 语言组件时，提示安装中文 OCR 可选功能。
6. 保留 MSIX Package Identity、LinuoOcrBridge.dll 加载方式、签名流程和原有图片标记功能。

安装要求：
- 必须安装 MSIX 版并从 Windows 开始菜单启动，才能调用 Windows.Media.Ocr。
- 建议在 Windows 设置 → 时间和语言 → 语言和区域 → 中文（简体）→ 语言选项中安装“光学字符识别（OCR）”。
- 识别仍在本机完成，图片不会上传到网络。

说明：
OCR 的识别准确率还受原图清晰度、字体大小、缩放比例和 Windows 语言组件版本影响。本版改善语言选择、行整理和小图预处理，不承诺修正所有原始识别错误。


---


##### WINDOWS助手 V2.1.1 修改说明


**一、OCR 引擎调整**
1. 移除 Tesseract 作为主 OCR 引擎，不再调用 tesseract.exe。
2. 改为调用 Windows 自带的 Windows.Media.Ocr API。
3. 增加 LinuoOcrBridge.dll，负责将 PNG 图片数据交给 Windows OCR 并返回 UTF-16 文本。
4. 使用当前 Windows 用户配置的 OCR 语言识别器；无需单独下载 chi_sim、chi_tra、eng traineddata。
5. 没有安装 OCR 语言组件时，显示明确提示；普通 EXE 无包身份时，提示使用 MSIX 安装版。
6. OCR 结果继续使用原有可复制结果窗口。

**二、构建方式**
1. 原 build_manual.bat 仍然保留，用于生成普通 EXE，原有功能继续保留。
2. 新增 bridge/msvc/Build-OCRBridge.bat，使用 VS2022 + Windows SDK 编译原生 OCR 桥接 DLL。
3. 新增 build_msix.bat，自动编译主程序、桥接 DLL、打包并签名 MSIX，随后尝试安装。
4. Windows.Media.Ocr 需 MSIX Package Identity，因此 OCR 功能请从开始菜单启动 MSIX 安装版；普通绿色版 EXE 不启用原生 OCR。

**三、设置与界面**
1. 设置中的印刷体 OCR 引擎名称改为 Windows.Media.Ocr，状态显示“需 MSIX”。
2. 图片标记界面的 OCR 按钮提示更新为 Windows 系统原生 OCR。
3. 手写体 ICR 保留接口位置，暂不冒充支持手写体识别；后续单独接入。

**四、快捷键兼容**
移除读取配置时将文字工具快捷键 T 自动改成 Ctrl+T 的覆盖逻辑，用户保存的自定义文字工具快捷键可以保留。

**五、验证说明**
已完成源码结构、脚本和 ZIP 文件静态检查。当前构建环境不是 Windows，未能实际运行 MSVC/Windows SDK 编译、MSIX 签名安装和 Windows OCR 识别；需在 Windows 开发机按 build_msix.bat 实测。


---


#### 构建部署与编译修复


##### WINDOWS助手 V2.1.1 MSVC 编译修复：Windows min/max 宏冲突


请将压缩包中的文件分别覆盖 GitHub 仓库对应路径：
1. build_manual.bat           -> 仓库根目录/build_manual.bat
2. src/common.h               -> 仓库/src/common.h
3. src/dragout.h              -> 仓库/src/dragout.h

本次修复在 Windows 头文件包含前定义 NOMINMAX，并在 MSVC 编译命令中加入 /DNOMINMAX，避免 Windows SDK 的 min/max 宏破坏 std::min/std::max/std::clamp。

不需要修改 main.yml，不需要修改 SQLite 源码，不需要修改 OCR 桥接代码。
提交后重新运行 GitHub Actions。


---


##### WINDOWS助手 V2.1.1 OCR 桥接 DLL MSVC 编译修复


根据 GitHub Actions 的实际错误日志，修复以下问题：
1. OcrBridge.cpp 显式包含 windows.h、unknwn.h，确保 IUnknown、HRESULT、BYTE 等 COM 类型已定义。
2. IMemoryBufferByteAccess::GetBuffer 使用 STDMETHODCALLTYPE、BYTE**、UINT32*，与 COM ABI 签名保持一致。
3. 显式包含 winrt/Windows.Foundation.Collections.h，并使用 Size()/GetAt() 遍历 OCR Lines，避免 C++/WinRT IIterable begin/end 自动返回类型尚未定义的问题。
4. 在 OCR 构建命令中加入 /utf-8，正确解析中文宽字符字面量，消除 C4066 警告。
5. 定义 NOMINMAX 并加入 /DNOMINMAX，避免 Windows min/max 宏干扰 std::max/std::min/std::clamp。

修改文件：
- bridge/msvc/OcrBridge.cpp
- bridge/msvc/Build-OCRBridge.bat

请将本 ZIP 完整源码更新到 GitHub 仓库后重新运行 Actions。此环境没有 Windows SDK/MSVC，尚不能替代 GitHub Actions 做最终编译验证。


---


### V2.1.0


#### OCR 与翻译


##### WINDOWS助手 V2.1.0（Windows 原生 OCR）


本版本保留 V2.0 系列的主程序功能，并将印刷体 OCR 从 Tesseract 改为 Windows 自带的 Windows.Media.Ocr。

快速构建：
1. 确认 build_manual.bat 中 MINGW_BIN 指向本机 MinGW-w64 的 bin 目录。
2. 安装 Visual Studio 2022 C++ x64 Build Tools 和 Windows 10/11 SDK。
3. 双击项目根目录的 build_msix.bat。
4. 脚本会编译 app.exe、编译 LinuoOcrBridge.dll、生成签名 MSIX 并尝试安装。
5. 安装后从 Windows 开始菜单启动“WINDOWS助手”以使用 OCR。

重要区别：
- build_manual.bat 仍可单独生成普通 app.exe，原有剪切板、截图、图片标记等功能不受影响。
- Windows.Media.Ocr 官方要求桌面应用具有 Package Identity，因此 OCR 必须从 MSIX 安装版运行；普通绿色版不能保证调用。
- 本版本不再需要 Tesseract、tesseract.exe、DLL 运行库或独立的 traineddata 文件。
- Windows 需要安装相应语言的 OCR 可选组件；可运行 ocr\Install-WindowsOcr-Languages.ps1 自动尝试安装简体中文、繁体中文（台湾）和英文 OCR 组件。
- 手写体识别暂未启用，接口继续保留，后续独立接入。

构建环境：
- MinGW-w64 x64（原程序构建工具）。
- Visual Studio 2022 x64 C++ Build Tools（OCR 桥接 DLL）。
- Windows 10/11 SDK（C++/WinRT、MakeAppx、SignTool）。
- Windows 10 1809 / Build 17763 或更高版本。

开发签名证书仅用于本机测试。向其他电脑分发时，请使用受信任的代码签名证书。
更多说明见 ocr\README.txt 和 packaging\msix\README.md。


---


##### WINDOWS助手 V2.1.0 修改说明


**一、OCR 引擎调整**
1. 移除 Tesseract 作为主 OCR 引擎，不再调用 tesseract.exe。
2. 改为调用 Windows 自带的 Windows.Media.Ocr API。
3. 增加 LinuoOcrBridge.dll，负责将 PNG 图片数据交给 Windows OCR 并返回 UTF-16 文本。
4. 使用当前 Windows 用户配置的 OCR 语言识别器；无需单独下载 chi_sim、chi_tra、eng traineddata。
5. 没有安装 OCR 语言组件时，显示明确提示；普通 EXE 无包身份时，提示使用 MSIX 安装版。
6. OCR 结果继续使用原有可复制结果窗口。

**二、构建方式**
1. 原 build_manual.bat 仍然保留，用于生成普通 EXE，原有功能继续保留。
2. 新增 bridge/msvc/Build-OCRBridge.bat，使用 VS2022 + Windows SDK 编译原生 OCR 桥接 DLL。
3. 新增 build_msix.bat，自动编译主程序、桥接 DLL、打包并签名 MSIX，随后尝试安装。
4. Windows.Media.Ocr 需 MSIX Package Identity，因此 OCR 功能请从开始菜单启动 MSIX 安装版；普通绿色版 EXE 不启用原生 OCR。

**三、设置与界面**
1. 设置中的印刷体 OCR 引擎名称改为 Windows.Media.Ocr，状态显示“需 MSIX”。
2. 图片标记界面的 OCR 按钮提示更新为 Windows 系统原生 OCR。
3. 手写体 ICR 保留接口位置，暂不冒充支持手写体识别；后续单独接入。

**四、快捷键兼容**
移除读取配置时将文字工具快捷键 T 自动改成 Ctrl+T 的覆盖逻辑，用户保存的自定义文字工具快捷键可以保留。

**五、验证说明**
已完成源码结构、脚本和 ZIP 文件静态检查。当前构建环境不是 Windows，未能实际运行 MSVC/Windows SDK 编译、MSIX 签名安装和 Windows OCR 识别；需在 Windows 开发机按 build_msix.bat 实测。


---


#### 构建部署与编译修复


##### WINDOWS助手 V2.1.0 - GitHub Actions 云端编译


1. 将本项目目录中的全部文件和隐藏目录 .github 一并上传到 GitHub 仓库根目录。
2. 确认默认分支为 main。
3. 打开仓库 Actions 页面，选择 Build WINDOWS助手 MSIX，点击 Run workflow。
4. 构建成功后进入该次运行页面底部 Artifacts，下载 WINDOWS助手-V2.1.0-MSIX。
5. 解压后先将 WINDOWS助手_MSIX_开发证书.cer 安装到“受信任的人”证书存储，再安装 MSIX。

注意：此工作流会在 GitHub 托管的 Windows Server 2022 环境中编译，不要求本机安装 Visual Studio。
每次云端构建会生成新的临时签名证书，因此每次发布都需随 MSIX 一并安装对应 CER。
如需长期稳定升级签名，后续应改用固定 PFX 证书并存入 GitHub Actions Secrets。


---


##### WINDOWS助手 V2.1.0 MSVC 编译修复：Windows min/max 宏冲突


请将压缩包中的文件分别覆盖 GitHub 仓库对应路径：
1. build_manual.bat           -> 仓库根目录/build_manual.bat
2. src/common.h               -> 仓库/src/common.h
3. src/dragout.h              -> 仓库/src/dragout.h

本次修复在 Windows 头文件包含前定义 NOMINMAX，并在 MSVC 编译命令中加入 /DNOMINMAX，避免 Windows SDK 的 min/max 宏破坏 std::min/std::max/std::clamp。

不需要修改 main.yml，不需要修改 SQLite 源码，不需要修改 OCR 桥接代码。
提交后重新运行 GitHub Actions。


---


### V2.0.2


#### OCR 与翻译


##### WINDOWS助手 V2.0.2 - OCR 安装脚本修复


1. Install-OCR.bat 改为纯 ASCII 编码，避免 Windows CMD 将 UTF-8 中文误解析为命令。
2. 批处理改为检查 PowerShell 脚本是否存在，并记录安装日志到 ocr\Install-OCR.log。
3. 安装失败时自动用记事本打开日志，方便定位网络、权限或安装问题。
4. Install-OCR.ps1 改为 UTF-8 BOM，兼容 Windows PowerShell 5.1 对中文脚本的读取方式。
5. 为 GitHub 下载显式启用 TLS 1.2，并在结束时校验三个语言模型文件是否完整。

使用方法：解压完整压缩包后，双击 ocr\Install-OCR.bat。无需手动输入命令。


---


### V2.0.1


#### 截图界面与交互


##### WINDOWS助手 V2.0.1 快捷键修复说明


本次仅修复 V2.0 图片标记编辑器的快捷键分发和编译错误，V2.0 其它功能与文件保持不变。

**一、修复编译错误**
1. 修正 src/editor.cpp 的 TextEditBorderProc，将误写的未声明变量 w 改为正确的 wParam 输入来源。

**二、修复文字工具状态下不能切换其它工具**
1. 原因：文字标记弹窗编辑框和属性栏文字编辑框获得键盘焦点时，只处理了“文字工具”快捷键，其它工具快捷键被 EDIT 控件截获，没有传到画布。
2. 现在两个文字输入入口都会识别并分发当前快捷键设置中的工具切换命令，包括选取、裁切、直线、矩形、椭圆、圆形、文字、涂鸦和箭头工具。
3. 在文字输入框内，为避免 R、L、B 等单字母快捷键与正在输入的正文冲突，普通字母仍正常输入；切换工具时使用 Ctrl+原快捷键。例如矩形原快捷键为 R，在文字编辑框内按 Ctrl+R 切换；关闭文字编辑框后仍使用原来的 R。
4. 从标注文字弹窗切换工具前，会先保存当前标注内容，再切换工具，不丢失刚输入的文字。
5. 快捷键切换后键盘焦点转回画布，后续原快捷键可直接使用。

**三、涉及文件**
- src/editor.cpp

**四、验证说明**
1. 已检查修复位置不再引用未声明变量 w，并检查两个文字输入控件均接入工具快捷键分发。
2. 当前环境不具备 Windows MinGW/Windows SDK，无法完成 Windows GUI 实际编译。请在原 Windows 开发机重新运行 build_manual.bat 验证。


---


### V2.0


#### 截图界面与交互


##### WINDOWS助手 V2.0 修改说明


**一、图片标记越界时自动扩展保存尺寸**
1. 保存前计算原图与所有标记的完整边界。
2. 若文字、箭头、长度、序号、线条或涂鸦超出原图，自动扩展输出图片画布。
3. 根据扩展的上/左边界平移原图及所有标记，避免负坐标标记被裁切。
4. 新增区域使用白色背景；原图内部内容保持原位置与尺寸。
5. 对异常大的扩展范围进行保护，避免意外分配过多内存。

**二、文字工具状态下的快捷键切换**
1. 文字工具默认快捷键由 T 调整为 Ctrl+T，避免与输入文字时的字母 T 冲突；旧版设置中保存的默认 T 会自动迁移为 Ctrl+T。
2. 顶部属性文字编辑框和落点弹出编辑框均支持工具切换快捷键，不再只有文字工具快捷键有效。
3. 在文字输入框内，普通字母优先作为正文输入；切换其它工具时可使用 Ctrl+Shift+原快捷键，例如矩形原快捷键 R，在文字输入框内使用 Ctrl+Shift+R。关闭文字编辑框后，仍使用原来的单键快捷键。该方式避开 Ctrl+C 复制、Ctrl+X 剪切、Ctrl+A 全选等常用命令。
4. 从落点弹出编辑框切换工具前，会先保存当前标注文字，避免丢失输入内容。
5. 详见 V2.0.1_快捷键修复说明.txt。

**三、图片预览切换**
1. 图片预览显示时，鼠标滚轮向下切换下一张、向上切换上一张。
2. 键盘方向键：右/下切换下一张，左/上切换上一张。
3. 切换范围为当前记录列表中的图片类记录，不跳到文件及文本记录。
4. 切换后自动刷新预览窗口计时；原有预览自动隐藏设置保留。

**四、“全部”列表按类型排序**
1. 第一组：截图、图片等图片类记录。
2. 第二组：普通文件。
3. 第三组：文本、网址、命令、代码等文本类记录。
4. 每组内部仍保持数据库原有顺序。

**五、设置接口区域折叠**
1. “文字识别与翻译接口”改为可点击折叠标题。
2. 默认折叠，点击标题可展开查看接口状态。
3. 原设置项目及快捷键配置入口保留。

**六、OCR 印刷体识别**
1. 主程序接入 Tesseract OCR 5.x，优先使用程序目录 ocr\tesseract.exe。
2. 同时兼容系统安装路径及 PATH 中的 Tesseract。
3. 增加 ocr\Install-OCR.bat / Install-OCR.ps1 一键准备脚本：检查/安装 UB Mannheim Windows 版本，复制运行时 DLL，并下载 chi_tra、chi_sim、eng 三种 tessdata_fast 印刷体模型，同时保存上游许可证文本。
4. 支持简体中文、繁体中文、英文印刷体混合识别；OCR 在本机离线执行。
5. 保留 V1.6 Windows OCR 桥接 DLL 后备入口；手写体 ICR 与翻译仍维持原有预留接口，没有将其标记为已实现。
6. 为控制压缩包体积，本次源码包不直接塞入 Tesseract 二进制和语言模型；首次请在 Windows 电脑上双击 ocr\Install-OCR.bat 准备运行库。安装/下载脚本需要网络，完成后实际识别不需要联网。

**七、涉及文件**
- src/editor.cpp：输出图片边界扩展、文字快捷键路由、OCR 工具提示。
- src/shortcuts.cpp：文字工具快捷键默认值与旧配置迁移。
- src/main.cpp：图片预览导航、“全部”分组排序、接口区域折叠。
- src/text_services.cpp / src/text_services.h：Tesseract OCR 调用、Windows OCR 后备接口。
- ocr/Install-OCR.bat、ocr/Install-OCR.ps1、ocr/README.txt：OCR 本地运行库准备与说明。

**八、构建与验证说明**
1. 主程序仍使用原 build_manual.bat，不新增需要单独编译的 C++ 源文件。
2. OCR 运行时文件准备后，程序目录下会生成 ocr\tesseract.exe、相关 DLL 和 tessdata 模型文件。
3. 当前修改环境不具备 Windows MinGW/Windows SDK 运行环境，无法在此处完成 Windows GUI 实际编译与运行测试。请在原 Windows 开发机执行 build_manual.bat，并重点验证：标记越界保存、Ctrl+T、预览切换、OCR 简繁中文识别。
4. 原 V1.9 所有未涉及功能及数据结构均保留。


---


### V1.9


#### 其他功能与修复


##### WINDOWS助手 V1.9 修改说明


**一、集成“文件结构导出”功能**
1. 将原“文件结构导出.ps1”的核心功能改为 WINDOWS助手内置 C++ 功能，不再依赖外置 PowerShell 脚本。
2. 设置窗口新增“右键菜单：导出文件夹结构”开关；开启并保存后，右击文件夹本身或文件夹空白处均可导出。
3. 右击文件夹：导出该文件夹；右击文件夹空白处：导出当前文件夹。
4. 导出文件保存为所选文件夹根目录中的“文件夹结构.txt”，采用 UTF-8 BOM 编码，并自动将完整目录树复制到剪贴板。
5. 保留原脚本的目录树样式：文件夹排在文件前，名称排序；包含隐藏/系统项目；排除当前目录下生成的“文件夹结构.txt”；无法读取的子目录显示提示行。
6. 为避免联接目录或符号链接形成循环，导出时显示此类目录项，但不继续递归其目标目录。
7. 安装内置功能时会清理旧 PowerShell 脚本创建的三个“LinuoFolderTree”右键菜单，避免重复菜单；不会自动删除用户原来的 PS1 文件。
8. “全部安装”和“全部卸载”已同步纳入文件夹结构导出菜单。

**二、标记界面序号调整**
1. 序号标记从原来的 1–50 调整为最多 1–20。
2. 序号按顺序递增，9 之后显示 10、11……直至 20；达到 20 后阻止继续添加。
3. 两位数序号会自动扩大圆形标记尺寸，并同步调整选中命中范围，避免数字被圆圈挤压。
4. 工具提示同步改为“依次点击图片放置 1-20 序号”。

**三、修改文件**
- src/main.cpp：内置目录树遍历、UTF-8 文件写入、剪贴板复制、右键菜单安装/卸载、设置页开关及窗口布局。
- src/editor.cpp：序号上限、序号递增逻辑、两位数圆形标记尺寸和工具提示。

**四、编译**
使用项目原有 build_manual.bat 编译即可；脚本会重新编译 SQLite、资源文件和 src 目录全部 C++ 源码。


WINDOWS助手 V1.4—V1.8 修改说明汇总

说明：本文整合了此前的 V1.5、V1.6、V1.8 修改说明，以及本次新增的 V1.5 更新说明文本。内容按版本和功能模块归类，重复项目已合并；涉及同一功能的历史行为与后续调整时，以较新版本中明确提出的要求为当前规则。

============================================================
**一、V1.4 剪贴板记录拖拽**
============================================================

1. 在记录列表上按住某条记录并移动超过 Windows 系统拖动阈值，即进入拖拽状态，可直接拖到微信、QQ、记事本、Word 等应用的输入区域。
2. 如果被拖动的记录已勾选，且列表中还有其他勾选项，则一次拖出全部勾选记录；否则只拖动当前记录。
3. 图片记录以 PNG 临时文件形式拖出，使用 CF_HDROP 格式；可将一张或多张图片拖入微信等应用的输入区域。
4. 文本记录以 CF_UNICODETEXT 纯文本形式拖出；多条文本按列表顺序以换行拼接后一次性放入目标输入区域。
5. 图片与文本混合勾选时，同时向目标程序提供图片和文本两种格式。对于优先接收文件的程序（例如微信），通常会先接收图片；如需补充文本，可单独拖出文本或使用“复制”功能。
6. 拖拽采用标准 OLE 拖放，支持 ESC 取消和拖放光标反馈。
7. 临时图片保存在 %TEMP%\LinuoDrag 目录；下一次拖拽时自动清理超过 24 小时的旧文件。
8. 顶部增加“已选 N 条 · 可拖动”提示，显示当前勾选数量及拖拽能力。

============================================================
**二、V1.5 主界面、记录管理及系统集成**
============================================================

（一）拖拽与 OLE 兼容修复

1. 修复拖拽无响应：主界面线程使用 OleInitialize / OleUninitialize 初始化和释放 OLE，以满足 Windows DoDragDrop 的运行要求。
2. 文本拖出同时提供 CF_UNICODETEXT 与 CF_TEXT，优先保留中文 Unicode 内容，并兼容只读取 ANSI 文本格式的旧程序。
3. 剪贴板记录拖拽手势沿用 V1.4 的标准 OLE 拖放行为。

（二）托盘图标

1. 托盘使用独立的 src\tray.ico 小图标资源，资源 ID 为 102，不再直接缩放主窗口图标。
2. 程序退出时同步释放托盘图标句柄。
3. 编译时由 build_manual.bat 重新生成 resource.o，以包含新增托盘图标资源。

（三）记录导入、分类、保存与导出

1. 拖入图片按文件名去重；同名图片覆盖旧记录，仅保留最新记录。普通剪贴板图片记录不受此去重规则影响。
2. 支持拖入普通文件：非文本、非图片文件进入“文件”分类；TXT、MD、LOG、CSV、JSON、XML、INI 等文本类文件作为文本记录导入。
3. 新增“文件”分类及对应文件图标，其他既有分类和功能保留。
4. 截图、拖入图片及剪贴板图片保存为 JPEG；导出图片统一使用 JPG。
5. 右键保存时按记录类型自动选择扩展名；多选记录打包为 ZIP，压缩包内图片保存为 JPG、文本保存为 TXT、普通文件保留原扩展名。

（四）标记界面外观与布局

1. 标记界面视觉风格与主界面统一，采用扁平、简洁的浅色界面。
2. 画布底色由深色 RGB(37,43,53) 改为浅色 RGB(243,246,250)；截图四周增加 3px 淡投影和 1px 描边。
3. 统一使用强调蓝 RGB(58,113,246)、灰蓝描边 RGB(228,232,240)、正文 RGB(24,31,45)、次要文字 RGB(138,148,166) 等色彩；选中标记的虚线框改为强调蓝。
4. 删除左侧 100px 竖向属性栏，让画布铺满窗口，增加可用面积。
5. 属性区改为悬浮属性条：选中绘制类工具（直线、矩形、椭圆、圆形、文字、涂鸦、箭头）或选中已有标记时，在画布顶部水平居中显示白色圆角卡片；切换到选取、取消选中或使用裁切时自动收起。
6. 悬浮属性卡片内由左至右包含颜色 6 色、线宽 3 档、线型 3 档（实线/虚线/点线）、字号 3 档及文字输入框，各组之间使用 1px 细线分隔。
7. 文字输入框为无边框 180×40，边框由属性卡片绘制；获得焦点时显示强调蓝边框，未输入时以淡灰色显示提示文字。
8. 底部工具栏高度为 64px，采用白色扁平样式，顶部有 1px 灰蓝分割线；绘制类工具与操作类工具之间增加 1px 竖向分隔线。
9. 底部工具按钮采用“图标 + 文字”样式，图标使用矢量自绘；新增撤销、删除、清空、长屏等图标。常态白底，悬停浅灰，选中时使用浅蓝底和蓝色图标、文字。
10. 保存按钮为蓝色实心按钮，尺寸 96×34；取消按钮为白底描边按钮，尺寸 72×34。

（五）右键菜单集成管理

1. 设置中新增“右键菜单：管理员运行 CMD”开关。
2. 复制文件路径、显示/隐藏系统文件及扩展名、管理员运行 CMD 均由程序直接写入当前用户注册表；保存设置时根据勾选状态自动安装或卸载。
3. 设置页提供“全部安装”和“全部卸载”按钮；“全部卸载”统一清理程序管理的三个右键菜单。单独勾选后点击“保存”，可分别安装或卸载相应菜单。
4. 设置页“卸载”按钮统一卸载本程序管理的三个右键菜单，并清理此前版本遗留的相关菜单项。
5. 管理员 CMD 使用程序原生启动参数，通过 ShellExecuteEx 的 runas 动词触发 UAC，不依赖 BAT、VBS 或 PowerShell。
6. 显示/隐藏系统文件及扩展名后，使用异步系统设置通知，并通过 Windows Shell 的 IShellWindows / IWebBrowser2 接口刷新已打开的资源管理器窗口；不再等待 5 秒、不使用 Sleep，也不模拟 F5。
7. 除上述设置外，其他主界面、剪贴板记录、拖拽、托盘及截图功能保持原样。

（六）V1.5 原有功能保持

1. 保留选取与拖动标记、裁切、直线、矩形、椭圆、圆形、文字、涂鸦、箭头等编辑功能。
2. 保留撤销（Ctrl+Z）/ 重做（Ctrl+Y）、Delete 删除选中、空格切换选取，以及 L/C/R/B/T 等快捷键和 ESC 关闭行为。
3. 保留滚轮缩放、中键平移、长截图，以及保存时“覆盖 / 另存为 / 取消”的选择。
4. 编辑器与主程序之间的消息协议 WM_EDITOR_SAVE、WM_APP+25、WM_LONG_CAPTURE_STARTED 未改动。
5. V1.5 初期的文字标记流程为先在属性输入框输入，再在画布上放置；后续 V1.7 已调整为放置后再编辑，当前行为以 V1.7 规则为准。

============================================================
**三、V1.6 快捷键、OCR 与翻译接口改造**
============================================================

（一）纳入源码的功能

1. 设置页增加“标记工具及记录保存快捷键设置”入口。
2. 新增 src/shortcuts.cpp 和 src/shortcuts.h，集中配置标记工具快捷键、撤销/重做、删除/清空、保存/取消、OCR/翻译，以及主界面右键记录“保存到文件”的快捷键。
3. 快捷键保存到 %APPDATA%\LinuoClipboard\settings.ini 的 [AnnotationHotkeys] 分组。
4. 标记工具栏增加“识别”“翻译”两个图标加文字按钮。
5. 新增 src/text_services.cpp 和 src/text_services.h，提供 OCR 桥接和翻译扩展接口。
6. 新增 bridge/msvc/OcrBridge.cpp：Windows.Media.Ocr 原生 OCR 桥接 DLL 源码。
7. 新增 packaging/msix：MSIX 清单与打包说明。

（二）默认快捷键

动作                              默认快捷键
选取 / 裁切                       V / X
直线 / 矩形 / 椭圆 / 圆形          L / R / E / C
文字 / 涂鸦 / 箭头                 T / B / A
撤销 / 重做                       Ctrl+Z / Ctrl+Y
删除 / 清空                       Delete / Ctrl+Shift+Delete
保存 / 取消                       Enter / Esc
OCR / 翻译                        Ctrl+Shift+O / Ctrl+Shift+T
右键记录保存到文件                Ctrl+S

（三）重要技术说明

1. Windows.Media.Ocr 仅支持具有 package identity 的桌面应用。绿色版 EXE 不会获得该身份，因此不能直接调用该 API。
2. LinuoOcrBridge.dll 需使用 Visual Studio 2022、Windows SDK 和 C++/WinRT 单独编译，并与 MSIX 安装版一起打包。
3. Windows 原生 OCR 是印刷体 OCR；ICR（手写体智能识别）目前只预留 LinuoIcrRecognizeFn 接口，没有将 Windows.Media.Ocr 描述为已实现完整手写识别。
4. 翻译只预留 LinuoTranslateFn 接口；不调用腾讯云、百度或其他服务，不包含密钥。

（四）V1.6 二次调整

1. 修正 text_services.cpp 中 OCR 输出缓冲区的空字符初始化为 L'\0'，消除多字符字面量警告。此前日志中的 Build succeeded 表示构建成功，该信息属于编译警告而非失败。
2. 快捷键设置窗口改为与主设置页一致的浅色 / 深色圆角卡片风格，并根据显示器 DPI 调整尺寸。
3. 快捷键窗口按入口按钮坐标定位，弹出时与按钮垂直居中、靠按钮左侧显示；屏幕空间不足时自动限制在工作区内。
4. 主设置页增加“文字识别与翻译接口”状态区，显示 LinuoOcrRecognizeFn、LinuoIcrRecognizeFn、LinuoTranslateFn 三个接口及当前接入状态。
5. 主设置窗口高度从 500 调整为 610，以容纳接口状态区；其余原有设置功能不变。

============================================================
**四、V1.7 标记工具与交互优化**
============================================================

（一）标记工具交互

1. 文字标记和长度标记均先直接放置默认文字“请更改”，无需预先输入文本；放置完成后，在鼠标操作落点附近弹出文本编辑框，确认后更新标记内容。长度标记的编辑框锚定在线段绘制结束时的鼠标位置。
2. 长度标记的线宽和双箭头大小与文字字号联动；切换文字大小规格时同步调整，保持视觉比例。
3. 选择工具默认快捷键为空格键（Space）；快捷键设置读取默认值为 Space，用户可在快捷键设置中自行修改。
4. 长度标记支持点击尺寸线、两端箭头斜边或文字区域选中，不再局限于文字区域；选中后可拖动移动整个长度标记。

（二）文字输入与换行规则（按最新要求统一）

1. 普通文字标记允许多行显示。
2. 只有顶部共享属性输入框允许通过 Alt+Enter 插入换行；普通 Enter 继续执行保存操作。
3. 长度标记文字始终保持单行，不允许通过 Alt+Enter 换行；如输入内容包含换行，应在长度标记中转换为空格或以单行方式显示。
4. 放置文字标记或长度标记后弹出的落点编辑框保持单行，不提供 Alt+Enter 多行输入。
5. 顶部属性输入框编辑普通文字标记时，Alt+Enter 插入换行；编辑长度标记时，Alt+Enter 不插入换行。
6. 普通文字标记的绘制区域应按多行内容计算高度；长度标记的文字布局应限制为单行，避免自动换行。
7. Escape 的取消行为及其他既有编辑行为保持不变。

（三）标记尺寸与显示

1. 标记工具调整为连续模式：完成一次绘制后保持当前工具，可继续添加同类标记；手动切换工具后才结束当前工具。
2. 文字字号、线条粗细和箭头尺寸按原规格的 60% 显示，保留原有规格选择功能。
3. 长度标记文字下方增加白色半透明底衬，文字居中显示，避免尺寸线穿过文字并提升可读性。
4. 长度标记的文字字号变化时，箭头大小和线条粗细同步调整。

（四）标记文字编辑按键

顶部共享属性输入框：
- Enter：执行原有确认并保存行为。
- Alt+Enter：仅在编辑普通文字标记时插入换行。
- 编辑长度标记时：保持单行，Alt+Enter 不产生换行。

落点弹出编辑框：
- Enter：确认并保存当前标记文字。
- Esc：取消编辑。
- 保持单行输入。

============================================================
**五、涉及文件与模块**
============================================================

主界面、记录、资源与构建：
- build_manual.bat：编译入口；需在构建时重新生成 resource.o，以包含新增托盘图标资源。
- src\tray.ico：独立托盘图标资源，资源 ID 102。
- SQLite 数据库及原有工程资源：按对应版本要求保留。
- 记录导入、分类、拖拽、保存与导出相关源码：实现 OLE 拖放、图片/文本/普通文件导入及按类型导出。

V1.6：
- src/shortcuts.cpp、src/shortcuts.h：快捷键配置。
- src/text_services.cpp、src/text_services.h：OCR 与翻译扩展接口。
- bridge/msvc/OcrBridge.cpp：Windows 原生 OCR 桥接 DLL 源码。
- packaging/msix：MSIX 清单及打包说明。

V1.7：
- src/editor.cpp：标记工具、属性栏、文字编辑、长度标记绘制与命中选择等逻辑。
- src/shortcuts.cpp：选择工具默认 Space 配置（原有 Select=Space 设置保持不变）。

============================================================
**六、开发与构建环境、验证说明**
============================================================

1. 主程序在 Windows 环境中解压项目，确认 build_manual.bat 中 MINGW_BIN 路径正确后，双击 build_manual.bat 构建。
2. 主程序沿用项目既有 MinGW 构建脚本与配置；此前项目约定的主程序环境为 C++20、MinGW-w64 / GCC 与 G++ 15.2.0，工具链目录为 C:\mingw64，目标为 Windows x64，使用 Win32 API、GDI+ 和 SQLite 3 等组件。
3. OCR 桥接 DLL 需单独使用 Visual Studio 2022 + Windows SDK + C++/WinRT 编译，并按 MSIX 打包说明集成。
4. 原始修改说明注明：对应执行环境未提供 Windows MinGW 编译器或 Windows 目标环境，因此源码修改和静态检查不能替代目标 Windows 环境下的实际编译、运行验证。请在目标 Windows 开发机执行 build_manual.bat，并单独验证 OCR 桥接模块。

============================================================
**七、版本说明**
============================================================

本文用于集中记录 WINDOWS助手 V1.4—V1.7 的功能调整、拖拽与托盘、记录管理、系统右键菜单、界面布局、快捷键、OCR / 翻译接口、标记编辑规则、相关源码模块以及构建注意事项。后续新增修改建议继续追加版本号、修改文件、功能说明和实际编译验证结果，避免不同版本的说明分散。


---


### 未标版本


#### 构建部署与编译修复


##### WINDOWS助手 MSIX 证书修复版


将本目录中的两个文件分别覆盖到项目对应位置：

1. packaging/msix/Build-MSIX.ps1
2. .github/workflows/main.yml

本版本保留自签名证书生成、CER 导出、MSIX 签名和签名验证。
证书不再导入 Root，而是导入 LocalMachine\TrustedPeople。

GitHub Actions 完成后，会上传：
- app.exe
- build/ocr/LinuoOcrBridge.dll
- dist/WINDOWS助手_V2.1.0_MSIX.msix
- dist/WINDOWS助手_MSIX_开发证书.cer

注意：每次 GitHub 运行新建的临时自签名证书可能不同。安装 MSIX 的电脑需要先以管理员权限将本次构建生成的 CER 导入“本地计算机\受信任的人”，再安装对应 MSIX。


---


#### 其他功能与修复


##### packaging/


└── msix/
    ├── Assets/
    │   ├── Square150x150Logo.png
    │   ├── Square44x44Logo.png
    │   └── StoreLogo.png
    ├── AppxManifest.xml
    └── README.md


---


##### WINDOWSTOOL


## V2.1.5：原图定位 OCR + Microsoft Translator 内置翻译

- MSVC 构建修复：明确 GDI+ 浮点坐标为 `Gdiplus::REAL`，边框坐标显式转换为 `INT`，修复 `text_services.cpp` 中的类型错误及 `DrawRectangle` 重载歧义。

- OCR 识别窗口改为左右并排：左侧显示原图，右侧显示纯文本识别结果。
- 右侧文本栏固定宽度 360px，与左侧图片显示区域等高；文本可选择并通过 Ctrl+A、Ctrl+C 复制。
- 左侧原图按 OCR 每行文字的原图边界位置绘制细横线，便于快速定位识别内容。
- OCR 仍使用程序内编译的 Windows.Media.Ocr；翻译仍使用 Microsoft Translator 官方接口，原有 SQLite 历史缓存保持不变。

## V2.1.4：OCR 空间文字结果 + Microsoft Translator 内置翻译（历史版本）

- OCR 继续使用程序内编译的 Windows.Media.Ocr。
- 历史 V2.1.4 的 OCR 结果曾以逐行文本框叠放在空白位置画布上；V2.1.5 已改为左侧原图定位横线、右侧 360px 纯文本栏。
- 翻译按钮现在执行完整流程：对标记编辑器当前画布（包括已裁切区域）执行 Windows OCR，再调用 Microsoft Translator 官方 Text Translation REST API v3，将内容翻译为中文（简体，`zh-Hans`）。
- 翻译原文和译文并排显示，可分别复制；翻译成功后保存到本地 SQLite `translations` 表，最多保留最近 300 条。联网失败时，仅对完全相同的原文和目标语言使用本地历史缓存，不伪装成完整离线翻译引擎。
- Translator 密钥在程序内“翻译设置”中配置，并通过 Windows DPAPI 加密保存在当前 Windows 用户配置中；密钥不写入 EXE、源码、INI 或日志。单服务 Global 资源的区域字段可留空，区域/多服务资源需要填写资源区域。
- 主设置页原“文字识别与翻译接口”预留状态区已移除；翻译配置仅在翻译窗口中管理。
- 构建输出仍为 `dist\WINDOWS助手.exe`（便携版）和 `dist\WINDOWS助手_Setup.exe`（NSIS 单文件安装器），不生成 MSIX、CER 或单独 OCR DLL。

### 首次使用翻译

1. 在 Azure 创建 Microsoft Translator 资源，取得订阅密钥；区域/多服务资源同时取得资源区域。
2. 在标记界面点击“翻译”，首次使用会打开“翻译设置”，填入密钥和区域并保存。保存后会自动开始翻译。
3. 程序先识别图片文字，再联网翻译为简体中文；以后可点击“重新翻译”再次请求。

Microsoft Translator 是联网服务，需要网络和有效订阅密钥；程序将密钥保存在本机，但不会把 Azure 密钥打包到安装程序。SQLite 历史缓存只能复用以前翻译过的完全相同文本，不能替代新的离线翻译。

构建请运行 `build_release.bat`。需要 Visual Studio 2022 x64 C++ 工具、Windows 10/11 SDK 和 NSIS 3.x。


---



## 文档归档规则

- 本次从原始项目中识别到 40 份 Markdown/TXT 项目说明，按正文去重后归档 33 份；所有不重复的说明正文均合并到本文件。
- `ocr-worker/THIRD_PARTY_NOTICES.txt` 及 `ocr-worker/licenses/` 内的第三方版权声明和许可证不是项目说明，故保留原位，不作删除或改写。
- 原说明缺少日期的条目按版本号归档，不虚构日期。旧版说明仅用于历史追溯，不代表其中所有技术方案仍然启用。


## 2026-12-18 标记工具增强

- 新增荧光笔，复用标记颜色，提供 8/11/14 px 笔触与 30%/45%/60% 不透明度。
- 序号工具支持 A-Z 与 1-20，支持圆圈字、方框字、无框字。
- 双箭头长度标记可独立设置线宽与线型。
- 标记描边改为按原图像素宽度输出，改善保存后的清晰度。
- 马赛克工具图标简化为像素块图形；其它既有工具和保存流程保留。
