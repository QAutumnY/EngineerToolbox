cmake_minimum_required(VERSION 3.24)

project(EngineerToolbox
    VERSION 0.4.0
    DESCRIPTION "A native Windows toolbox for communication and data diagnostics"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Widgets
    Network
    SerialBus
    SerialPort
    Sql
    Test
)

qt_standard_project_setup()

function(engineer_toolbox_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /FS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

set(ENGINEER_TOOLBOX_HOST_SOURCES
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/sdk/IToolPlugin.h
    src/core/PluginManager.h
    src/core/PluginManager.cpp
    src/core/ToolRegistry.h
    src/core/ToolRegistry.cpp
    resources/resources.qrc
)

qt_add_executable(EngineerToolbox WIN32 ${ENGINEER_TOOLBOX_HOST_SOURCES})

target_include_directories(EngineerToolbox PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(EngineerToolbox PRIVATE
    Qt6::Core
    Qt6::Widgets
)

target_compile_definitions(EngineerToolbox PRIVATE
    ENGINEER_TOOLBOX_VERSION="${PROJECT_VERSION}"
)

engineer_toolbox_enable_warnings(EngineerToolbox)

add_library(EngineerToolboxPluginSdk INTERFACE)
target_include_directories(EngineerToolboxPluginSdk INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
)
target_link_libraries(EngineerToolboxPluginSdk INTERFACE
    Qt6::Core
    Qt6::Widgets
)

set(ENGINEER_TOOLBOX_PLUGIN_OUTPUT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/tool-plugins"
)

function(engineer_toolbox_configure_plugin target)
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${ENGINEER_TOOLBOX_PLUGIN_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${ENGINEER_TOOLBOX_PLUGIN_OUTPUT_DIR}"
    )
    engineer_toolbox_enable_warnings(${target})
endfunction()

qt_add_plugin(DataConverterPlugin SHARED
    OUTPUT_NAME "10_data_converter"
    src/plugins/DataConverterPlugin.h
    src/plugins/DataConverterPlugin.cpp
    src/tools/DataConverterTool.h
    src/tools/DataConverterTool.cpp
    src/utils/DataCodec.h
    src/utils/DataCodec.cpp
)
target_link_libraries(DataConverterPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(DataConverterPlugin)

qt_add_plugin(ChecksumPlugin SHARED
    OUTPUT_NAME "20_checksum"
    src/plugins/ChecksumPlugin.h
    src/plugins/ChecksumPlugin.cpp
    src/tools/ChecksumTool.h
    src/tools/ChecksumTool.cpp
    src/utils/DataCodec.h
    src/utils/DataCodec.cpp
    src/utils/Checksum.h
    src/utils/Checksum.cpp
)
target_link_libraries(ChecksumPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(ChecksumPlugin)

qt_add_plugin(JsonFormatterPlugin SHARED
    OUTPUT_NAME "30_json_formatter"
    src/plugins/JsonFormatterPlugin.h
    src/plugins/JsonFormatterPlugin.cpp
    src/tools/JsonFormatterTool.h
    src/tools/JsonFormatterTool.cpp
    src/utils/JsonFormatter.h
    src/utils/JsonFormatter.cpp
)
target_link_libraries(JsonFormatterPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(JsonFormatterPlugin)

qt_add_plugin(SerialTerminalPlugin SHARED
    OUTPUT_NAME "40_serial_terminal"
    src/plugins/SerialTerminalPlugin.h
    src/plugins/SerialTerminalPlugin.cpp
    src/tools/SerialTerminalTool.h
    src/tools/SerialTerminalTool.cpp
    src/widgets/TerminalWidget.h
    src/widgets/TerminalWidget.cpp
    src/utils/DataCodec.h
    src/utils/DataCodec.cpp
)
target_link_libraries(SerialTerminalPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::SerialPort
)
engineer_toolbox_configure_plugin(SerialTerminalPlugin)

qt_add_plugin(TcpClientPlugin SHARED
    OUTPUT_NAME "50_tcp_client"
    src/plugins/TcpClientPlugin.h
    src/plugins/TcpClientPlugin.cpp
    src/tools/TcpClientTool.h
    src/tools/TcpClientTool.cpp
    src/tools/TcpServerTool.h
    src/tools/TcpServerTool.cpp
    src/tools/TcpTool.h
    src/tools/TcpTool.cpp
    src/widgets/TerminalWidget.h
    src/widgets/TerminalWidget.cpp
    src/utils/DataCodec.h
    src/utils/DataCodec.cpp
)
target_link_libraries(TcpClientPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::Network
)
engineer_toolbox_configure_plugin(TcpClientPlugin)

qt_add_plugin(UdpPlugin SHARED
    OUTPUT_NAME "60_udp"
    src/plugins/UdpPlugin.h
    src/plugins/UdpPlugin.cpp
    src/tools/UdpTool.h
    src/tools/UdpTool.cpp
    src/widgets/TerminalWidget.h
    src/widgets/TerminalWidget.cpp
    src/utils/DataCodec.h
    src/utils/DataCodec.cpp
)
target_link_libraries(UdpPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::Network
)
engineer_toolbox_configure_plugin(UdpPlugin)

qt_add_plugin(ModbusPlugin SHARED
    OUTPUT_NAME "70_modbus"
    src/plugins/ModbusPlugin.h
    src/plugins/ModbusPlugin.cpp
    src/tools/ModbusTool.h
    src/tools/ModbusTool.cpp
)
target_link_libraries(ModbusPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::SerialBus Qt6::SerialPort
)
engineer_toolbox_configure_plugin(ModbusPlugin)

qt_add_plugin(Base64Plugin SHARED
    OUTPUT_NAME "80_base64"
    src/plugins/Base64Plugin.h
    src/plugins/Base64Plugin.cpp
    src/tools/Base64Tool.h
    src/tools/Base64Tool.cpp
)
target_link_libraries(Base64Plugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(Base64Plugin)

qt_add_plugin(RegexPlugin SHARED
    OUTPUT_NAME "90_regex"
    src/plugins/RegexPlugin.h
    src/plugins/RegexPlugin.cpp
    src/tools/RegexTool.h
    src/tools/RegexTool.cpp
)
target_link_libraries(RegexPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(RegexPlugin)

qt_add_plugin(UuidPlugin SHARED
    OUTPUT_NAME "100_uuid"
    src/plugins/UuidPlugin.h
    src/plugins/UuidPlugin.cpp
    src/tools/UuidTool.h
    src/tools/UuidTool.cpp
)
target_link_libraries(UuidPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(UuidPlugin)

qt_add_plugin(SqliteBrowserPlugin SHARED
    OUTPUT_NAME "110_sqlite"
    src/plugins/SqliteBrowserPlugin.h
    src/plugins/SqliteBrowserPlugin.cpp
    src/tools/SqliteBrowserTool.h
    src/tools/SqliteBrowserTool.cpp
)
target_link_libraries(SqliteBrowserPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::Sql
)
engineer_toolbox_configure_plugin(SqliteBrowserPlugin)

qt_add_plugin(PingPlugin SHARED
    OUTPUT_NAME "120_ping"
    src/plugins/PingPlugin.h
    src/plugins/PingPlugin.cpp
    src/tools/PingTool.h
    src/tools/PingTool.cpp
)
target_link_libraries(PingPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(PingPlugin)

qt_add_plugin(MqttClientPlugin SHARED
    OUTPUT_NAME "130_mqtt"
    src/plugins/MqttClientPlugin.h
    src/plugins/MqttClientPlugin.cpp
    src/tools/MqttClientTool.h
    src/tools/MqttClientTool.cpp
)
target_link_libraries(MqttClientPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::Network
)
engineer_toolbox_configure_plugin(MqttClientPlugin)

qt_add_plugin(HttpClientPlugin SHARED
    OUTPUT_NAME "140_http"
    src/plugins/HttpClientPlugin.h
    src/plugins/HttpClientPlugin.cpp
    src/tools/HttpClientTool.h
    src/tools/HttpClientTool.cpp
)
target_link_libraries(HttpClientPlugin PRIVATE
    EngineerToolboxPluginSdk Qt6::Network
)
engineer_toolbox_configure_plugin(HttpClientPlugin)

qt_add_plugin(LogViewerPlugin SHARED
    OUTPUT_NAME "150_log_viewer"
    src/plugins/LogViewerPlugin.h
    src/plugins/LogViewerPlugin.cpp
    src/tools/LogViewerTool.h
    src/tools/LogViewerTool.cpp
)
target_link_libraries(LogViewerPlugin PRIVATE EngineerToolboxPluginSdk)
engineer_toolbox_configure_plugin(LogViewerPlugin)

set(ENGINEER_TOOLBOX_PLUGIN_TARGETS
    DataConverterPlugin
    ChecksumPlugin
    JsonFormatterPlugin
    SerialTerminalPlugin
    TcpClientPlugin
    UdpPlugin
    ModbusPlugin
    Base64Plugin
    RegexPlugin
    UuidPlugin
    SqliteBrowserPlugin
    PingPlugin
    MqttClientPlugin
    HttpClientPlugin
    LogViewerPlugin
)
add_dependencies(EngineerToolbox ${ENGINEER_TOOLBOX_PLUGIN_TARGETS})

include(CTest)

if(BUILD_TESTING)
    qt_add_executable(EngineerToolboxTests
        tests/test_utils.cpp
        src/sdk/IToolPlugin.h
        src/core/PluginManager.h
        src/core/PluginManager.cpp
        src/core/ToolRegistry.h
        src/core/ToolRegistry.cpp
        src/utils/DataCodec.h
        src/utils/DataCodec.cpp
        src/utils/Checksum.h
        src/utils/Checksum.cpp
        src/utils/JsonFormatter.h
        src/utils/JsonFormatter.cpp
        src/tools/Base64Tool.h
        src/tools/Base64Tool.cpp
        src/tools/RegexTool.h
        src/tools/RegexTool.cpp
        src/tools/UuidTool.h
        src/tools/UuidTool.cpp
        src/tools/HttpClientTool.h
        src/tools/HttpClientTool.cpp
        src/tools/MqttClientTool.h
        src/tools/MqttClientTool.cpp
        src/tools/SqliteBrowserTool.h
        src/tools/SqliteBrowserTool.cpp
        src/tools/LogViewerTool.h
        src/tools/LogViewerTool.cpp
        src/tools/ModbusTool.h
        src/tools/ModbusTool.cpp
        src/tools/PingTool.h
        src/tools/PingTool.cpp
        src/widgets/TerminalWidget.h
        src/widgets/TerminalWidget.cpp
        src/tools/TcpClientTool.h
        src/tools/TcpClientTool.cpp
        src/tools/TcpServerTool.h
        src/tools/TcpServerTool.cpp
        src/tools/UdpTool.h
        src/tools/UdpTool.cpp
        src/tools/JsonFormatterTool.h
        src/tools/JsonFormatterTool.cpp
    )

    target_include_directories(EngineerToolboxTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_link_libraries(EngineerToolboxTests PRIVATE
        Qt6::Core
        Qt6::Test
        Qt6::Widgets
        Qt6::Network
        Qt6::SerialBus
        Qt6::SerialPort
        Qt6::Sql
    )

    engineer_toolbox_enable_warnings(EngineerToolboxTests)
    add_dependencies(EngineerToolboxTests ${ENGINEER_TOOLBOX_PLUGIN_TARGETS})

    add_test(NAME EngineerToolbox.UnitTests COMMAND EngineerToolboxTests)
    set_tests_properties(EngineerToolbox.UnitTests PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
endif()

install(TARGETS EngineerToolbox
    RUNTIME DESTINATION .
    BUNDLE DESTINATION .
)

install(TARGETS ${ENGINEER_TOOLBOX_PLUGIN_TARGETS}
    RUNTIME DESTINATION tool-plugins
    LIBRARY DESTINATION tool-plugins
)
