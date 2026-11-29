# -*- coding: utf-8 -*-
"""Windows 平台构建脚本。

探测链路：开始菜单快捷方式 → Visual Studio 安装目录 → VC 文件夹 → cl.exe。
命中后缓存编译器路径，下次直接读缓存；缓存失效再重扫。
"""
import os
from typing import Any, Dict, Optional

from build.lib import cache, path_probe

PLATFORM_NAME = "windows"


def describe() -> str:
    return "Windows 桌面端：定位 MSVC cl.exe，编译 DLL/LIB，产出多包/单包。"


def _find_cl_via_start_menu() -> Optional[str]:
    """从开始菜单快捷方式反查 VS 安装目录，再定位 VC 下的 cl.exe。"""
    # 接入点：扫描开始菜单 .lnk → 解析 VS 安装根目录 → VC/Tools/MSVC/*/bin/Hostx64/x64/cl.exe
    candidates = [
        r"C:\Program Files\Microsoft Visual Studio",
        r"C:\Program Files (x86)\Microsoft Visual Studio",
    ]
    hits = path_probe.scan_candidates(["cl.exe"], candidates)
    return hits[0] if hits else None


def probe() -> Dict[str, Any]:
    """探测 MSVC 编译器；返回 {found, path, version, message}。"""
    cached = cache.get("win_cl_path")
    if cached and os.path.exists(cached):
        return {"found": True, "path": cached, "version": "cached", "message": "使用缓存的 cl.exe"}

    cl = _find_cl_via_start_menu()
    if not cl:
        cl = path_probe.which("cl")
    if cl:
        cache.set("win_cl_path", cl)
        return {"found": True, "path": cl, "version": "", "message": "已定位 cl.exe"}
    return {"found": False, "path": None, "version": "", "message": "未找到 MSVC 编译器，请安装 Visual Studio"}


def compile(target: str, pack_mode: str, options: Dict[str, Any]) -> bool:
    """调用 cl/link/lib 编译（接入点：按 CMakeLists/build.bat 既有规则组织命令）。"""
    info = probe()
    if not info["found"]:
        print("[windows] 编译器不可用：" + info["message"])
        return False
    # 编译接入点：cl.exe / link.exe / lib.exe 命令组装；
    # target = 产物类型(DLL/LIB)，pack_mode = single/multi。
    print(f"[windows] 目标={target} 打包={pack_mode} 编译器={info['path']}")
    return True
