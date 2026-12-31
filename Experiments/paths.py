"""Paths shared by the two native builds. Keep the Windows package layout intact."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
LINUX = sys.platform == "linux"
WORK = ROOT / ".work"
TOOLS = WORK / ("linux/bin" if LINUX else "build")
BIN = TOOLS if LINUX else ROOT / "MOCD/bin/x64/Release"
CLI = BIN / ("mocd" if LINUX else "MOCD_Algorithm1.exe")
COMPARE = TOOLS / ("libcompare.so" if LINUX else "compare.dll")


def tool(name):
    return TOOLS / (name if LINUX else name + ".exe")
