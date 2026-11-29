# -*- coding: utf-8 -*-
"""UTF-8 输出初始化：修复 Python 在部分控制台中文乱码。"""
import sys
import io


def init_utf8() -> None:
    """把 stdout/stderr 切到 UTF-8；Windows 控制台额外切 UTF-8 代码页。"""
    for stream in (sys.stdout, sys.stderr):
        if isinstance(stream, io.TextIOWrapper):
            try:
                stream.reconfigure(encoding="utf-8", errors="replace")
            except Exception:
                pass

    if sys.platform.startswith("win"):
        try:
            import ctypes
            ctypes.windll.kernel32.SetConsoleOutputCP(65001)
            ctypes.windll.kernel32.SetConsoleCP(65001)
        except Exception:
            pass
