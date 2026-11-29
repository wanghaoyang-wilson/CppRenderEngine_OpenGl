# -*- coding: utf-8 -*-
"""清单解析：读取资源 / D11 导出表清单（JSON）。

构建脚本据此登记要打包的资源与导出符号；清单格式由引擎侧约定。
"""
import json
from typing import Any, Dict, List, Optional


def load_json(path: str) -> Optional[Dict[str, Any]]:
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return None


def sources_from_manifest(manifest: Optional[Dict[str, Any]]) -> List[str]:
    """从清单提取需要参与编译的源文件列表。"""
    if not manifest:
        return []
    srcs = manifest.get("sources", [])
    return list(srcs) if isinstance(srcs, list) else []


def exports_from_manifest(manifest: Optional[Dict[str, Any]]) -> List[str]:
    """从清单提取 D11 导出符号名列表。"""
    if not manifest:
        return []
    exps = manifest.get("exports", [])
    return list(exps) if isinstance(exps, list) else []
