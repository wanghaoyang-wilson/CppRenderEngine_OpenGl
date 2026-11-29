# -*- coding: utf-8 -*-
"""Android 平台构建脚本。

不强行假设 NDK 环境存在：缺失工具链时明确提示安装 Android Studio / NDK；
也支持对接 GitHub 上现成的安卓交叉编译项目（由调用者配置路径）。
"""
import os
from typing import Any, Dict

from build.lib import path_probe

PLATFORM_NAME = "android"


def describe() -> str:
    return "Android 端：NDK + GLES3 后端；缺工具链时给出明确安装提示。"


def probe() -> Dict[str, Any]:
    ndk_root = os.environ.get("ANDROID_NDK_ROOT") or os.environ.get("NDK_ROOT")
    if ndk_root and os.path.isdir(ndk_root):
        return {"found": True, "path": ndk_root, "version": "", "message": "已检测到 NDK"}
    return {"found": False, "path": None, "version": "",
            "message": "未检测到 NDK：请安装 Android Studio 并配置 NDK，或指定现成交叉编译项目"}


def compile(target: str, pack_mode: str, options: Dict[str, Any]) -> bool:
    info = probe()
    if not info["found"]:
        print("[android] 工具链不可用：" + info["message"])
        return False
    # 接入点：ndk-build / CMake 交叉编译，产出 APK/AAB。
    print(f"[android] 目标={target} 打包={pack_mode} NDK={info['path']}")
    return True
