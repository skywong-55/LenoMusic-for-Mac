# ARM 打包与移植笔记

记录 LenoMusic 移植 macOS（Intel + Apple Silicon）过程中遇到的底层问题与解法。

## 打包与签名

1. onefile 单文件尾部追加数据在 ARM 严格签名校验下会被杀
   （SIGKILL, Code Signature Invalid），反复 codesign 也修不好。
   解法是分体式 bundle：VM 与 dylib 放 `Contents/MacOS`，
   字节码与图片放 `Contents/Resources`，启动时切到 Resources。
   MacOS 目录里放 png/lenb 会让 codesign 报 not signed at all。
2. 打包后逐项验证：`codesign --verify --deep --strict` 通过、
   `nm` 确认新函数进了 dylib、产物时间戳是当前时间。
   构建输出不要用 tail/grep 截断，错误会被藏住。
3. 改源码后先清 `*.lenb` 缓存再编译，否则可能跑的是旧字节码。
4. 签名顺序：先逐个签全部 dylib，再签整个 app。

## ARM64 FFI

5. ARM64 变参调用约定：变参参数走栈不走寄存器。把
   `curl_easy_setopt/getinfo`、`objc_msgSend` 声明成变参经 FFI 调用，
   会传垃圾值（启动崩溃、搜索卡死）。解法：原生层固定签名包装。
6. ARM FFI 传 float/double 混合参数会崩（字体打开、mask9、
   RenderLine 等）。原生层一律整数参数或指针打包数组，不直传浮点。
7. `ffi.callback` 跳板在 ARM macOS 被 W^X 禁止：curl 回调、
   选目录回调都会卡死或闪退。解法：原生层收集结果
   （body/headers），选目录用 NSOpenPanel 同步 runModal。

## 窗口与显示

8. 红绿灯不要自绘：用原生方案（fullSizeContentView + 透明标题栏 +
   隐藏自绘按钮 + 标题 inset），原生菜单与分屏才正常。
   `setMovableByWindowBackground` 会害拖动选字，不要加。
9. 双标题栏根源有二：一是原生标题栏代码 dlopen 裸文件名找不到
   SDL3、静默失败，改全局符号查找；二是建窗后改 styleMask 时
   contentView frame 未跟随，改 mask 后须按内容矩形重设 frame。
   全屏退出后要重申标题栏样式。
10. 高分屏模糊：密度读数不可靠时，改原生 backingScaleFactor 读取，
    主窗口开启 aa:2 超采样后清晰。

## 补丁纪律

11. 打补丁前先核是否已打上（grep 计数），重复 append 会重定义；
    删诊断行不能用宽泛正则，会误删加载行。
12. 已知未治好：ARM 版双击标题栏放大无反应（为保留绿钮悬停
    分屏菜单暂放）。
