# -*- coding: utf-8 -*-
"""PyRecT3D Python 构建管线 —— 根目录入口。

用法：
  python build.py                         # 交互菜单
  python build.py --platform web --target wasm --pack multi
  python build.py --platform windows --target dll --pack single

平台：windows / linux / android / web
打包：single（单包）/ multi（多包）
"""
import argparse
import sys

from build.lib.utf8 import init_utf8
from build import dispatcher


def _prompt_choice(prompt: str, choices: list, default: str) -> str:
    line = input(prompt).strip()
    return line if line else default


def interactive() -> int:
    print("== PyRecT3D 构建管线 ==")
    print("可选平台：")
    for line in dispatcher.describe_platforms():
        print(line)

    platform = _prompt_choice("选择平台 [windows/linux/android/web]: ", [], "windows")
    target = _prompt_choice("产物类型 [dll/lib/wasm，回车默认 dll]: ", [], "dll")
    pack_mode = _prompt_choice("打包方式 [single/multi，回车默认 single]: ", [], "single")

    ok = dispatcher.build(platform, target, pack_mode, {"interactive": True})
    return 0 if ok else 1


def main(argv: list) -> int:
    init_utf8()
    parser = argparse.ArgumentParser(description="PyRecT3D build pipeline")
    parser.add_argument("--platform", choices=["windows", "linux", "android", "web"])
    parser.add_argument("--target", default="dll")
    parser.add_argument("--pack", choices=["single", "multi"], default="single")
    args = parser.parse_args(argv)

    if args.platform:
        ok = dispatcher.build(args.platform, args.target, args.pack, {"interactive": False})
        return 0 if ok else 1
    return interactive()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
