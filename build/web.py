# -*- coding: utf-8 -*-
"""Web / WASM 平台构建脚本。

先检测本地 EMSDK；未检测到时询问是否自动从 GitHub 拉取并初始化；
随后调用 emcc 编译 WASM，产出单包 / 多包。
"""
import os
import sys
from typing import Any, Dict

from build.lib import cache, path_probe

PLATFORM_NAME = "web"
EMSDK_REPO = "https://github.com/emscripten-core/emsdk.git"


def describe() -> str:
    return "Web/WASM：Emscripten 工具链编译，产出 WebGL2 单包/多包。"


def probe() -> Dict[str, Any]:
    emsdk_root = os.environ.get("EMSDK") or cache.get("emsdk_root")
    if emsdk_root and os.path.isdir(emsdk_root):
        emcc = path_probe.which("emcc")
        return {"found": True, "root": emsdk_root, "emcc": emcc, "message": "已检测到 EMSDK"}
    return {"found": False, "root": None, "emcc": None, "message": "未检测到 EMSDK"}


def maybe_download_emsdk(interactive: bool = True) -> bool:
    """未安装时询问是否自动下载 EMSDK；返回是否可用。"""
    info = probe()
    if info["found"]:
        return True
    if interactive:
        ans = input("未检测到 EMSDK，是否从 GitHub 自动下载？[y/N] ").strip().lower()
        if ans != "y":
            return False
    # 接入点：git clone EMSDK → ./emsdk install latest → ./emsdk activate latest
    # 完成后把根目录写入 cache("emsdk_root")。
    print(f"[web] 接入点：克隆 {EMSDK_REPO} 并初始化工具链。")
    return False


def compile(target: str, pack_mode: str, options: Dict[str, Any]) -> bool:
    if not maybe_download_emsdk(interactive=bool(options.get("interactive", True))):
        print("[web] EMSDK 不可用，跳过 WASM 编译。")
        return False
    info = probe()
    # 编译接入点：emcc 命令组装，产出 .js + .wasm（单包/多包由 pack.py 组织）。
    print(f"[web] 目标={target} 打包={pack_mode} emcc={info.get('emcc')}")
    return True
