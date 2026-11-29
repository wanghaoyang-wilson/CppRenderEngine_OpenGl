# -*- coding: utf-8 -*-
"""产物打包：按多包 / 单包模式组织最终产物目录。"""
import os
import shutil
from typing import List


def prepare_output_dir(out_dir: str, mode: str) -> str:
    """准备产物目录；mode = 'single'（单包）或 'multi'（多包）。"""
    target = os.path.join(out_dir, mode + "-package")
    os.makedirs(target, exist_ok=True)
    return target


def copy_artifacts(src_files: List[str], dest_dir: str) -> List[str]:
    """把编译产物拷贝到产物目录，返回已拷贝路径。"""
    copied: List[str] = []
    for src in src_files:
        if os.path.isfile(src):
            shutil.copy2(src, dest_dir)
            copied.append(os.path.join(dest_dir, os.path.basename(src)))
    return copied


def write_manifest(out_dir: str, files: List[str], mode: str) -> str:
    """在产物目录写一份文件清单（多包断点续传 / 校验用）。"""
    import json
    manifest = {"mode": mode, "files": [os.path.basename(f) for f in files]}
    path = os.path.join(out_dir, "manifest.json")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=2)
    return path
