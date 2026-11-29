# -*- coding: utf-8 -*-
"""构建缓存：记录编译器路径、版本、工具链根目录，失效再重扫。"""
import json
import os
from typing import Any, Dict, Optional

_CACHE_DIR = os.path.join(os.path.expanduser("~"), ".pyrect3d")
_CACHE_FILE = os.path.join(_CACHE_DIR, "build_cache.json")


def _load() -> Dict[str, Any]:
    if not os.path.exists(_CACHE_FILE):
        return {}
    try:
        with open(_CACHE_FILE, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return {}


def _save(data: Dict[str, Any]) -> None:
    os.makedirs(_CACHE_DIR, exist_ok=True)
    with open(_CACHE_FILE, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)


def get(key: str) -> Optional[Any]:
    return _load().get(key)


def set(key: str, value: Any) -> None:
    data = _load()
    data[key] = value
    _save(data)


def valid(key: str, expected_path: Optional[str] = None) -> bool:
    """缓存是否仍有效：存在且（可选）路径仍在。"""
    entry = get(key)
    if not entry:
        return False
    if expected_path and not os.path.exists(expected_path):
        return False
    return True
