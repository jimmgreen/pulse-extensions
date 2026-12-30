# 路径格式 1.0.1

[原作者 SayaGoodBye](https://github.com/SayaGoodBye/pulse-pathformats/tree/754e26b8e9f48f04855af04149fbdab5abf68a08) · [MIT 许可证](LICENSE) · [安装包与签名](https://github.com/jimmgreen/pulse-extensions/releases/tag/pulse.pathformats-1.0.1)

这是 Pulse 维护并签名的独立兼容版，插件 ID 为 pulse.pathformats。适用于 Windows x64 上的 Pulse 1.0.64 及兼容的新版本。如已手动安装原作者的版本，请先停用原版，以免菜单重复。

在插件中心安装并启用，按提示重启。选中文件或文件夹后右键打开「路径格式」，可选择正斜杠、双反斜杠、带引号、Git Bash、WSL、Windows 原样或仅文件名。多选时每行一条。在空白处使用当前目录。在插件设置中可切换显示并调整顺序，修改顺序后重启生效。

此版本使用 Pulse v1.0.64 的公开 SDK 头文件，构建时检查 Preview 3。剪贴板写入在文本准备好后使用独立消息窗口。插件声明 context.read 和 settings.own，只有用户选择命令时才写剪贴板。

## 构建和测试

在 MSVC x64 开发者命令行中，指定 [v1.0.64 头文件](https://github.com/jimmgreen/pulse/tree/9fc5bbbd296ab6349e6faf5703bda07ed693d834/sdk/native/include) 的位置。需要 CMake 3.25+ 和 Ninja。

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DPULSE_SDK_INCLUDE=$env:PULSE_SDK_INCLUDE"
    cmake --build build
    ctest --test-dir build --output-on-failure

测试覆盖路径转换逻辑，不访问系统剪贴板。
