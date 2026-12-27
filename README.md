# Independent D3D12 skill acceptance

Python 3.9+, no external dependencies or GUI. Run `python tests/accept.py ../d3d12-rendering-expert-skill`. The suite invokes the public CLI, not its internals. Windows/WARP and hardware results must be recorded separately; a portable test run is not release acceptance. No private blind fixtures.

Windows（单独验证）：运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`，再运行 `out/build/windows-x64/Release/d3d12_queue_probe.exe`。程序只测试一个空 Direct 列表与一次有界 Fence 等待，不创建窗口、不验证图像。`--warp` 显式启用软件适配器，不能替代物理 GPU 结果。
