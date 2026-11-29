# -*- coding: utf-8 -*-
"""Linux 平台构建脚本：PATH 探测 g++/gcc，缓存路径。"""
import os
from typing import Any, Dict, Optional

from build.lib import cache, path_probe

PLATFORM_NAME = "linux"


def describe() -> str:
    return "Linux 桌面端：g++ 编译共享库/静态库，产出多包/单包。"


def probe() -> Dict[str, Any]:
    cached = cache.get("linux_cxx")
    if cached and os.path.exists(cached):
        return {"found": True, "path": cached, "version": "cached", "message": "使用缓存的 g++"}

    cxx = path_probe.which("g++") or path_probe.which("gcc")
    if cxx:
        cache.set("linux_cxx", cxx)
        return {"found": True, "path": cxx, "version": "", "message": "已定位编译器"}
    return {"found": False, "path": None, "version": "", "message": "未找到 g++/gcc，请安装 build-essential"}


def compile(target: str, pack_mode: str, options: Dict[str, Any]) -> bool:
    info = probe()
    if not info["found"]:
        print("[linux] 编译器不可用：" + info["message"])
        return False
    # 编译接入点：g++ 命令组装，产出 .so / .a。
    print(f"[linux] 目标={target} 打包={pack_mode} 编译器={info['path']}")
    return True
