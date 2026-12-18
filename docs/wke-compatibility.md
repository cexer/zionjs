# WKE 前端兼容性与回归

适用范围为 ZTrayIt 的 wke 分支。以下现象来自仓库随附的 x64 WKE，核对日期为 2026-12-16。换内核后重新跑用例。旧 WebKit 的 CSS 解析结果、实际绘制和局部重绘可能互不一致。

## 从哪里改

| 文件 | 职责 |
| --- | --- |
| `ui/app.xml` | 唯一业务界面声明，页面、分组、布局参数、字段、动作、菜单 |
| `zionjs/components/*.zut` | 控件结构、主控件、属性转发和重复内容 |
| `zionjs/compiler.lua`、`controls.js` | LuaJIT 渲染和 ES5 实例化、交互 |
| `zionjs/layout.js` | 读取声明、测量及排版 |
| `zionjs/ui.css`、`themes/default.css`、`themes/win98.css` | 通用结构、普通主题、Win98 主题 |
| `ui/view.js`、`app.js`、`style.css` | 业务绑定、领域操作、业务状态色 |

`window.zut` 输出一份完整 HTML。宿主读取固定本地资源，向 WKE 提交内存文档。改 XML、ZUT 或 Lua 后重启，检查日志中的 `ZionJS app.xml cache=written`。重复启动应为 `hit`。缓存 `ui/app.html` 由程序生成，CSS 和 JS 在加载时内联，单改它们无需清缓存。双击 HTML 不能验证原生桥。

脚本使用 ES5。旧 WebKit 不提供现代 HTMLTemplateElement 的实例化路径，本项目用脱离活动文档的原型节点和 cloneNode。表格行在 tbody 里生成，选项在 select 里生成。避免把业务数据拼入 HTML 或脚本。

## 窗口、容器和布局的分工

- 每份窗口文档由 `zui-window` 自动包含一次内部模板 `zui-titlebar`。标题取自窗口的 `title`，业务层只提供版本、图标和当前语言。系统按钮由 `controls.js` 绑定。不要在业务 XML 中再放一个标题栏。
- `zui-panel` 提供普通内容区，可设置外观、padding 和滚动。它的 width、height、inset 是外层布局读取的声明。没有内部布局时，普通子元素保留文档流。不要给 panel 指定 axis、spacing、distribute 或 flow。
- 布局引擎会穿过普通容器查找布局根。横排、竖排和 AutoLayout 在容器内默认使用可用宽高，嵌套布局交由上级布局计算。要让内容撑高并由外层容器滚动，可以像配置编辑器一样用 `<zui-panel scroll="auto">` 包住 `<zui-vlayout height="auto" spacing="8">`，由内容组声明 `height="auto"`。各页顶部和底部的 8px 间距来自主面板的内容区内边距。

## 已复现的绘制问题

### 圆角分组里的白块、滑块上方的白线

表现为快速掠过多个复选框后，文字后方出现白色矩形，移开后仍残留。拖动透明度滑块也可能在轨道上方留下白线。

- 复现时连续向不同复选框发送两次鼠标移动，再调用一次 wkePaint2。每次移动后立即全量重绘容易漏掉问题。
- 本版 [WKE](https://github.com/cexer/wke) 的 CWebView::tick 会裁剪至 dirtyArea_。对照实验在相同内容下将 7px 圆角和 groove 边框组合改为 7px 圆角加单色实线，残影消失。单给 label 或内容层补底色无法覆盖行间缝隙。
- Win98 用 1px 灰色实线和内外各 1px 白色高光模拟凹边，保留 7px 圆角。避免在组内逐控件补背景或鼠标移动时强制整窗重绘。
- 比较悬停中的文字和背景区域，允许复选框图形本身响应悬停。移开后比较整个客户区。滑块另测按下、拖动和松开，检查轨道上方两行像素。

### 滑块的凹槽和抓手

直接沿用主分支的 `::-webkit-slider-runnable-track` 写法时，声明 4px 的凹槽实测出现 16px 高的边界。Win98 改由 input 背景绘制居中的 4px 渐变条，保留 18px 原生命中区。抓手用 `::-webkit-slider-thumb` 和内阴影画 10×16px 斜边。常态及悬停为 #c0c0c0，按住为 #a9a9a9，松开恢复。旧引擎拖动后不一定给 input 焦点，松开主键后显式聚焦，再用方向键验证值及输出同步。

### 复选框与同排控件不居中

原 Win98 规则将整个 label 顶对齐，内部 input 又按文字基线排版。活动窗口页修前的文字墨迹中心为 y65.5，按钮和输入框中心均为 y69.5。只改行高不足以消掉两层偏移。

label 参与同排控件的 middle 对齐。文字用块盒自然换行，13px 复选框相对整个 label 的中线定位。旧内核的奇数像素取整需实际测量。用 getBoundingClientRect 量控件中心，加上截图中的文字首末墨迹行检查。当前中文 Win98 样本覆盖选项 15 项、配置 25 项、查找器及日志自动刷新共 42 项，最大偏差 0.5px。字体、语言和 DPI 改变后需复测。

### 悬停提示与标题栏

- 旧 WKE 的窗口提交路径使用 wkePaint2，单独设置 title 未能显示提示。窗口模板挂载一份 zui-tooltip，前端统一处理 450ms 悬停、文案、避让边缘以及移出、滚动和切页时隐藏。可在 XML 声明 tooltip 翻译键，动态内容使用 textContent。验证时观察真实像素和移出后的隐藏状态。
- 对照 Win98 在线示例，普通窗口顶边占 3px，蓝色标题栏占 18px，按钮高 14px、上下各 2px。页签起点 y29。标题栏和页签之间保留灰色间隔，避免页签进入 Win32 标题拖动区。
- WKE 测试桥回读 JS 数字时使用 jsIsNumber 和 jsToDouble。在同一进程内曾遇到数字 5 经 jsToString 返回 540，而 JSON 数组读回仍为 5。不要将这种读数当作列表内容异常。

### 标题栏按钮悬停

关闭按钮和其他系统按钮共用同一条悬停规则。默认主题的属性选择器若优先级过高，会穿透 Win98 的常态背景。对照静止、悬停、按下、移出四帧，检查按钮尺寸不变及移出后完整恢复。

从按钮移到标题拖动区后，Win32 命中类型会变为 HTCAPTION，客户区不一定再收到 WM_MOUSEMOVE。宿主通过 TrackMouseEvent 订阅 WM_MOUSELEAVE 并转发给 WKE。用真实鼠标移到按钮中心再移回标题栏测试。单独投递 WM_MOUSEMOVE 不能模拟系统对真实指针位置的跟踪。

### 窗口外框

参考 [Win98 在线示例](https://wieslawsoltes.github.io/Win98/) 的 Display Properties → Appearance。核对运行中元素的计算样式和原图，不要只看基础样式表。窗口和页签面板有各自的边缘。

- [窗口样式](https://wieslawsoltes.github.io/Win98/styles/classic.css) 的 .window 用 3px 退距和四层内阴影。在本项目中上、左外沿采用 #adadad，白色桌面与内侧白高光间仍可区分。右、下沿从外到内是 #000、#808080、#c0c0c0。
- [系统窗口样式](https://wieslawsoltes.github.io/Win98/packages/system/styles.css) 的 .sys-panels 在外部容器上画连续边缘，内部 .sys-property-panel 不再画框。内容退距为上 14px、左右 15px、下 12px。实测从面板内部跨过右边或底边的连续四个像素灰度为 192、128、0、192。黑色外沿只占 1px。ZTrayIt 的 .zui-frame 负责绘制，app.xml 中 main-panel 声明的实际内容退距为四边各 8px，五个页签共用。列表、配置页按钮组不再额外叠加底部退距。
- tests/wke-smoke.py 在 WKE 内放置白色背景测试，输出 tmp/wke-smoke/frame-white.png。检查窗口四边和面板右下角两条阴影的交会处。若改变外框尺寸，另查 Win32 标题与缩放命中。

- 只声明实际需要的布局。横排、竖排和流式行默认填充剩余空间，省略默认宽高；需自然宽度的工具栏项显式写 width="auto"。AutoLayout 的间距只写在 VFL 中，不能再写 spacing 或 fallback。声明了 AutoLayout 却没有求解器或有效约束时必须直接报错。

## “借用”原生属性保存框架值的风险

ZUI 会“借用” HTML 原生属性存放由框架解释的值。WKE 可能在 JS 读到之前改写属性，或保留原文但先按原生语义参与排版。换内核、换元素类型或出现异常尺寸时，先检查这一点。

- 在 `app.xml` 里，父横排读取直接子项的 `width`，父竖排读取 `height`。嵌套时按父容器选轴，例如竖排中的横排自身写 `height="24"`，它的子项需要填满时省略 width。裸数 `32` 和 `32px` 表示 32 CSS 像素，只有 `32%` 表示百分比。保留 `auto` 和 `fill`。表格列的数字也遵守此规则，列声明放在 col 的 `column-width` 上，避免 WKE 直接解释原生 width。分隔条自身的 width 与左栏的 min-width、max-width、initial-width 分开。
- 排查时依次核对 XML、生成的 HTML、`getAttribute("width")`、`style.width`、`getComputedStyle` 和 `getBoundingClientRect()`，高度同理。分别在首挂、自然测量、布局后、窗口缩放后取值。布局只写内联样式，不能把算出的像素写回声明，否则下一轮就丢了百分比或 fill。
- 本机旧 WKE 的 select 会把 `size="fill"` 改写成 `"0"`，`size="32%"` 改成 `"32"`（WKE 的 HTMLSelectElement.cpp）。width/height 在这轮测过的元素上保留了原文。但 img、表格和图片按钮会用这些值排版。例如父宽 500 时 img 的 width="32%" 是 160px，写 style.width="123px" 后是 123px；父宽改为 800 并清掉内联宽度后会恢复为 256px。尤其要检查 auto 测量和 align 分支清空内联尺寸的时刻。
- 内联样式也不一定等于最终矩形。本机独立探测中，select 设置 16px 或 45px 高时实际均为 20px；canvas 的显示尺寸和绘图缓冲区也可能不同。先排除主题、边框、最小尺寸和滚动条，再考虑由外层盒承担布局尺寸、内层控件保留原生尺寸。不要给所有控件统一增加包装层。

## ZUT 输出约定

业务 XML 保留 command 和 label。生成 HTML 时使用 invoke、i18n、field、fragment 等属性，placeholder 在页面实例化时保存原键再翻译。查询选择器与生成属性需一同维护。框架属性没有统一前缀。

- `invoke="${command}"` 只在整个带引号的属性值为该表达式时生效。LuaJIT 求值一次，nil 或 false 省略整个属性，其余值转义后输出。0、空字符串和字符串 "false" 在 Lua 中都是真值。未定义变量、未提供的 null 和 undefined 为 nil。
- `<span if="#{title}" i18n="{{title}}"></span>` 先算条件，假时跳过整个元素及内部 Lua，真时不输出 if。非空元素需显式配对，支持嵌套、HTML 空元素及自闭合。只处理模板源码中的标签，不扫描输出数据或 script/style 正文中的伪标签。普通 `{{…}}` 与 `{%…%}` 继续按原语义执行。

## 宽度与滚动条

`zui-tilelayout` 读取最终内容区 clientWidth，按 `max(1, floor((可用宽度 + 列距) / (列宽 + 列距)))` 计算列数。应用声明 column-width="140"、column-gap="8"、row-gap="6"，四列需要 584px，五列需要 732px。窗口总宽度还包含列表、分隔条、边框、内边距和滚动条，不能直接代入。

优先分配父容器宽度，再测行高。旧 WebKit 可能沿用缩小前的横向溢出状态，暂时预留 17px 滚动条。业务页只允许纵向滚动，恢复滚动条后若实际宽度变化则重新排版。测放大、缩回、切页、拖分隔条和英文换行。本次模拟数据下配置组宽 496、612、792px 分别排 3、4、5 列；相同 980px 窗宽下左栏从 300 拖到 340px，右侧从 4 列回到 3 列。

## Win98 滚动条与列表

旧 WKE 会在滚动条两端各生成两枚按钮。先隐藏所有 scrollbar-button，再只显示 start:decrement 和 end:increment。使用嵌入的 2×2 灰白棋盘图案和四个像素箭头，避免依赖 conic-gradient。实测纵横四个方向都要能点动，检查滚动偏移。表头由 zui-grid 的 Win98 主题规则统一绘制，不复用按钮的黑色双层斜边。为表头设 16px 行高和上下 4px 内边距即可得到 24px 实测高度；同时写 24px height 在旧 WKE 会算成 32px。行间细线为 1px。

旧内核的固定布局表格不一定执行 min-width。内容溢出时设置实际表宽，空间有余时用 100% 宽度让最后一列填满。表格单元格可能覆盖滚动容器的内阴影，导致行线左端穿边、悬停后局部变黑。Win98 的表格和列表使用实占两像素的 inset 边框。检查悬停前后、滚动后和拖动列宽时的左侧像素。对照 Win98 在线示例的 Task Manager，右侧 2px 白线属于滚动容器的外框。末列表头自身只保留 1px 灰色斜边。出现纵向滚动条时，表头紧接箭头按钮，白线留在滚动条外侧。若把白边画在末列内部，未溢出时看似相同，溢出时会多出 2px 间隙。

## 从仓库根目录验证

```powershell
.\build.bat r
npm run test:all
$sha = (Get-FileHash bin/ztrayit.exe).Hash
python tests/wke-native.py --sha $sha
```

- npm test 包含领域测试和 tests/wke-smoke.py。后者加载 bin/wke.dll、真实 LuaJIT 模板和 CSS，业务数据由模拟桥提供。截图在 tmp/wke-smoke，可对比 profiles-four.png、activewin.png、logs.png 和 slider-*.png。
- tests/wke-native.py 直接启动 bin/ztrayit.exe，使用当前 bin/ui、bin/settings 和 bin/log。会实际切换并切回选项、往返缩放、验证菜单和托盘重开。测试前确认没有其他实例。只操作自己启动的 PID，正常退出并检查托盘清理日志。脚本只为测试子进程设置 ZTRAYIT_PERF_TRACE=1，在 Release 进程采集控件探针。报告与截图分别复用 tmp/wke-native 和 tmp/wke-native-auto。
- 六个 DLL 和 EXE 位于同一目录。核对 result.json 的 runtime、hoverDiff、interaction、shutdown 和 exit。hoverDiff 为 null 表示两张客户区截图逐像素一致。模拟数据下的列数和墨迹测量与真实窗口输入证据分别报告。
