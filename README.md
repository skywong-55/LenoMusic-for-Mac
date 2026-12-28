# LenoMusic for Mac

LenoMusic 的 macOS 非官方移植版，Intel 与 Apple Silicon 双架构，实测可用。

基于 [cheng8214/LenoMusic](https://github.com/cheng8214/LenoMusic) 与 [cheng8214/LenoLang](https://github.com/cheng8214/LenoLang)，Apache-2.0 许可，版权归原作者。

## 下载

到 Releases 下载对应架构的 DMG，打开后把 LenoMusic.app 拖进「应用程序」。第一次启动请右键点 app 选「打开」。

- Intel Mac：`LenoMusic-Intel.dmg`
- Apple Silicon（M 系列）：`LenoMusic-ARM.dmg`

## 功能

多音源搜索、边下边播、下载 flac/mp3 带歌词、勾选多选下载、行内单首下载、日夜双主题、原生红绿灯与分屏、高分屏清晰显示。

## 已知问题

- Apple Silicon 版双击标题栏放大无效（为保留绿钮悬停分屏菜单暂放，可用绿钮全屏/分屏）。
- 全屏后菜单栏不自动隐藏。

## 移植修复要点

- Darwin arm64 变参约定：curl_easy_setopt/getinfo、objc_msgSend 改原生固定签名包装。
- ffi.callback 在 ARM macOS 被 W^X 禁止：curl 改原生收集 perform，选目录改 NSOpenPanel 同步 runModal。
- 高分屏：原生 backingScaleFactor 读密度 + aa:2 超采样。
- 双标题栏：原生标题栏改全局符号查找 SDL3。

## 致谢

感谢伟鹏帮忙 Apple Silicon（M4 + 5K 显示器）真机测试。

## 说明

本工具只负责按你的要求取直链并保存到本地，不提供内容分发。下载内容的版权归各平台与权利人所有，请仅用于个人学习、试听与已购内容的备份，并遵守平台服务条款。
