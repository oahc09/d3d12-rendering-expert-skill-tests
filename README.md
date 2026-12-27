# Independent D3D12 skill acceptance

Python 3.9+, no external dependencies or GUI. Run `python tests/accept.py ../d3d12-rendering-expert-skill`. The suite invokes the public CLI, not its internals. Windows/WARP and hardware results must be recorded separately; a portable test run is not release acceptance. No private blind fixtures.

Windows（单独验证）：运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`，再运行 `out/build/windows-x64/Release/d3d12_queue_probe.exe`。程序只测试一个空 Direct 列表与一次有界 Fence 等待，不创建窗口、不验证图像。`--warp` 显式启用软件适配器，不能替代物理 GPU 结果。

HLSL（不运行 GPU）：`python tests/compile_shaders.py --dxc /path/to/dxc`；编译 VS/PS/CS，读取实际 DXIL 的反射信息，并验证错误入口被拒绝。不下载编译器，不向设备提交着色器。

`d3d12_window_clear.exe [--warp]` 是另一个显式入口：双缓冲蓝色清屏、调整尺寸、最小化暂停、遮挡后探测恢复、逐槽 Fence 回收。目标 120 次实际呈现；提前关闭或 60 秒内不足计数退出 3，不冒充通过。本仓暂无 Windows 构建或运行回执。

`d3d12_queue_probe.exe --profile [--warp]` 导出不含设备标识符的功能报告，可交给技能的 `advise`；SDK 拒绝某个查询与设备明确不支持严格区分。Linux 交叉构建成功只说明能生成 Windows x64 PE 和链接系统 DLL，不能代替 MSVC/真机运行。
