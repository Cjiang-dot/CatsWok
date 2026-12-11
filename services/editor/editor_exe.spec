# -*- mode: python ; coding: utf-8 -*-
# Single-file Windows build of the mesh editor (see build_editor_win.ps1).
# Sources keep their in-repo layout so launcher.py resolves ROOT after unpacking.
from pathlib import Path

root = Path(SPECPATH).parents[1]
editor = root / "services" / "editor"

datas = [
    (str(path), "services/editor")
    for path in sorted(editor.iterdir())
    if path.is_file() and path.suffix in (".html", ".mjs", ".css")
]
datas += [
    (str(root / "strings/editor/en-US.yaml"), "strings/editor"),
    (str(root / "strings/editor/zh-CN.yaml"), "strings/editor"),
    (str(root / "arts/plugins"), "arts/plugins"),
    (str(root / "build/win11-amd64/tools/plugin_tool.exe"), "build/win11-amd64/tools"),
]

a = Analysis(
    [str(editor / "launcher.py")],
    pathex=[str(editor)],
    binaries=[],
    datas=datas,
    hiddenimports=["plugin_io", "server", "error_ids"],
    hookspath=[],
    runtime_hooks=[],
    excludes=["tkinter", "unittest", "pydoc", "lib2to3", "test"],
    noarchive=False,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name="CatsWok-Editor",
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    runtime_tmpdir=None,
    console=True,
    disable_windowed_traceback=False,
    icon=str(root / "arts/catswok-icon.ico"),
)
