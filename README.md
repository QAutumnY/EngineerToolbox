# Engineer Toolbox（工程师工具箱）

一个使用 Qt 6/C++ 开发的 Windows 原生工程调试工具箱。当前版本聚焦通信与报文处理，完全本地运行。

![工程师工具箱主界面](docs/images/main-window.png)

预编译的 Windows x64 绿色版可从 [GitHub Releases](https://github.com/QAutumnY/EngineerToolbox/releases) 下载。

## v0.4 功能

- HEX、UTF-8、十进制字节转换
- Modbus CRC16、CRC16-CCITT、CRC32、XOR8、Sum8
- JSON 校验、格式化与压缩
- 串口文本/HEX 收发、周期发送和记录导出
- TCP 客户端与服务端文本/HEX 收发、自动重连和记录导出
- UDP 本地端口绑定、文本/HEX 数据报收发和记录导出
- Modbus TCP/RTU 主站，支持线圈、离散输入、输入寄存器和保持寄存器读写
- Base64 严格编解码、正则表达式测试、批量 UUID v4 生成
- SQLite 表结构浏览、数据预览与 SQL 执行
- Ping 本地异步检测
- MQTT 3.1.1 连接、订阅、QoS 0 发布、QoS 0/1 消息接收与 Keep Alive
- HTTP/HTTPS GET、POST、PUT、PATCH、DELETE 调试
- 独立日志查看器，支持文本/正则筛选、原始行号和结果导出
- 顶部分类菜单、上次打开工具和窗口状态保存
- 15 个工具均为运行时加载的独立 DLL 插件

## 插件架构

主程序只包含窗口、菜单、注册表和插件加载器。内置工具实际位于：

```text
tool-plugins/
├── 10_data_converter.dll
├── 20_checksum.dll
├── 30_json_formatter.dll
├── 40_serial_terminal.dll
├── 50_tcp_client.dll
├── 60_udp.dll
├── 70_modbus.dll
├── 80_base64.dll
├── 90_regex.dll
├── 100_uuid.dll
├── 110_sqlite.dll
├── 120_ping.dll
├── 130_mqtt.dll
├── 140_http.dll
└── 150_log_viewer.dll
```

新增兼容 DLL 后，主程序重启时会自动将工具加入顶部菜单。插件接口、ABI 约束和
最小示例见 [插件开发说明](docs/PLUGIN_DEVELOPMENT.md)。

## 本机编译

环境：Qt 6.8.3 MSVC 2022 64-bit、Visual Studio 2022、CMake 3.30+。

```powershell
$env:QTDIR = 'C:\Qt\6.8.3\msvc2022_64'
cmake --preset msvc2022-qt683-debug
cmake --build --preset msvc2022-qt683-debug
ctest --preset msvc2022-qt683-debug
```

`QTDIR` 指向当前 Qt MSVC 套件目录。若 CMake 未加入 `PATH`，也可以在调用
`scripts/package.ps1` 时通过 `-CMakePath` 显式指定。

生成的调试程序位于：

```text
build/msvc2022-qt683-debug/Debug/EngineerToolbox.exe
```

生成可直接运行的绿色包：

```powershell
& '.\scripts\package.ps1' -Configuration Release
```

每次打包都会创建独立目录，结果位于 `dist/packages/EngineerToolbox-release-时间戳`。
旧包不会被递归清理，避免打包失败破坏上一份可用版本。

## 设计原则

- 工具通过版本化 `IToolPlugin/1.0` 接口独立加载，不编译进主程序 EXE。
- 退出时先销毁插件页面和注册信息，再卸载 DLL。
- 串口和网络均使用 Qt 事件驱动接口，不阻塞界面线程。
- HTTP 响应接收上限为 64 MiB，日志查看器单文件上限为 128 MiB。
- SQLite 查询结果会限制行、列、单元格和总字符量，避免大结果拖垮界面。
- AI、账号、云同步和付费能力不进入基础版本。
- 商业分发前应单独确认 Qt 与所有第三方依赖的许可证要求。

## 许可证

本项目源码使用 [MIT License](LICENSE)。预编译包动态链接 Qt 6，相关归属、
许可证与可替换动态库说明见 [第三方声明](THIRD_PARTY_NOTICES.md)。
