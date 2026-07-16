# 工具插件开发说明

工程师工具箱 v0.4 使用 Qt 动态插件。主程序启动时扫描自身目录下的
`tool-plugins`，每个兼容 DLL 会注册一个工具并自动加入顶部分类菜单。

## 插件约束

- 实现 `src/sdk/IToolPlugin.h` 中的 `IToolPlugin` 接口。
- 插件类同时继承 `QObject`，并声明 `Q_OBJECT`、`Q_PLUGIN_METADATA` 和
  `Q_INTERFACES`。
- 一个 DLL 只导出一个工具插件类。
- `id()` 必须非空且在所有插件中唯一。
- `createWidget()` 返回的页面必须使用传入的 `parent`。
- 当前接口 IID 为 `local.engineertoolbox.IToolPlugin/1.0`。

插件通过 `QWidget` 跨越 DLL 边界，因此必须与主程序使用兼容的 Qt、编译器、
架构和构建类型。当前官方包使用 Qt 6.8.3、MSVC 2022、x64、Release。

## 最小示例

仓库提供了可单独编译的示例：

```text
examples/HelloToolPlugin/
```

在仓库根目录执行：

```powershell
$env:QTDIR = 'C:\Qt\6.8.3\msvc2022_64'

cmake `
  -S examples\HelloToolPlugin `
  -B build\hello-tool-plugin `
  -G 'Visual Studio 17 2022' -A x64 `
  -DCMAKE_PREFIX_PATH="$env:QTDIR"

cmake --build build\hello-tool-plugin --config Release
```

把生成的 `90_hello_tool.dll` 复制到发布目录的 `tool-plugins`，重新启动主程序，
顶部菜单会出现“示例 → Hello 插件”。

## 生命周期

宿主会一直保留 `QPluginLoader`，直到所有插件页面都销毁后才卸载 DLL。
v0.4 暂不支持运行中刷新插件；新增、替换或删除 DLL 后需要重启程序。

## 安全提示

插件 DLL 与普通本地程序拥有相同权限。只加载可信来源、与当前接口版本匹配的
插件，不要把来源不明的 DLL 放入 `tool-plugins`。
