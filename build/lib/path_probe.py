# -*- coding: utf-8 -*-
"""路径探测公共原语：PATH 查找、候选目录扫描、可执行校验。

Windows 与 Linux 的编译器探测思路相近，共用这里的原语；
平台特有的规则（如开始菜单找 VS）留在各自平台脚本内调用。
"""
import os
import shutil
from typing import List, Optional


def which(name: str) -> Optional[str]:
    """按 PATH 查找可执行文件，命中返回完整路径，否则 None。"""
    return shutil.which(name)


def scan_candidates(names: List[str], search_dirs: List[str]) -> List[str]:
    """在候选目录列表里按文件名匹配可执行文件，返回命中路径。"""
    hits: List[str] = []
    for directory in search_dirs:
        if not os.path.isdir(directory):
            continue
        for name in names:
            candidate = os.path.join(directory, name)
            if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
                hits.append(candidate)
    return hits


def first_existing(paths: List[str]) -> Optional[str]:
    for p in paths:
        if os.path.exists(p):
            return p
    return None


def looks_executable(path: str) -> bool:
    return os.path.isfile(path) and os.access(path, os.X_OK)
