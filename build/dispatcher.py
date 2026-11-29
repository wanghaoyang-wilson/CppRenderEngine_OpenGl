# -*- coding: utf-8 -*-
"""构建调度器：关联当前仓库、发现平台脚本、按平台名分发编译。

平台脚本约定（见 windows/linux/android/web.py）：
  - PLATFORM_NAME：与文件名一致的平台名
  - describe()：返回该平台用途说明
  - probe()：探测工具链
  - compile(target, pack_mode, options)：执行编译
"""
import importlib
import os
from typing import Any, Dict, List, Optional

_PLATFORM_MODULES = [
    "build.windows",
    "build.linux",
    "build.android",
    "build.web",
]


def find_repo_root(start: Optional[str] = None) -> str:
    """向上查找仓库根目录（以 .git / CMakeLists.txt / pyproject.toml 为标记）。"""
    cur = os.path.abspath(start or os.getcwd())
    markers = {".git", "CMakeLists.txt", "pyproject.toml", "pr3d.root"}
    while True:
        if any(os.path.exists(os.path.join(cur, m)) for m in markers):
            return cur
        parent = os.path.dirname(cur)
        if parent == cur:
            return os.path.abspath(start or os.getcwd())
        cur = parent


def _load_module(name: str):
    return importlib.import_module(name)


def list_platforms() -> Dict[str, Any]:
    """返回 {平台名: 模块}，仅保留带 PLATFORM_NAME 的脚本。"""
    out: Dict[str, Any] = {}
    for mod_name in _PLATFORM_MODULES:
        try:
            mod = _load_module(mod_name)
            platform = getattr(mod, "PLATFORM_NAME", None)
            if platform:
                out[platform] = mod
        except Exception as exc:
            print(f"[dispatcher] 跳过 {mod_name}: {exc}")
    return out


def describe_platforms() -> List[str]:
    lines: List[str] = []
    for name, mod in list_platforms().items():
        desc = getattr(mod, "describe", lambda: "")()
        lines.append(f"  {name:8s} {desc}")
    return lines


def build(platform: str, target: str, pack_mode: str,
          options: Optional[Dict[str, Any]] = None) -> bool:
    """按平台名匹配脚本并执行编译；名字对不上则拒绝。"""
    options = options or {}
    platforms = list_platforms()
    mod = platforms.get(platform)
    if mod is None:
        print(f"[dispatcher] 未知平台 '{platform}'，可选：{', '.join(platforms.keys())}")
        return False
    probe = getattr(mod, "probe", None)
    if probe:
        info = probe()
        if not info.get("found"):
            print(f"[dispatcher] {platform} 工具链不可用：{info.get('message', '')}")
    return bool(mod.compile(target, pack_mode, options))
