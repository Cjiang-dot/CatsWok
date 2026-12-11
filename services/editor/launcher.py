"""Desktop entry for the mesh editor: serve it on localhost and open a browser.

Running this file directly serves the sources in place; the packaged .exe unpacks the
same tree beside this module, so both paths resolve the editor, the message catalogs
and the plugin packs the same way.
"""
import argparse
import ctypes
import sys
import threading
import urllib.request
import webbrowser
from http.server import ThreadingHTTPServer
from pathlib import Path

FROZEN = bool(getattr(sys, "frozen", False))
BASE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parents[2]))
EDITOR = BASE / "services" / "editor"
sys.path.insert(0, str(EDITOR))

import plugin_io  # noqa: E402
import server  # noqa: E402

# The server derives these from its own __file__, which is not the unpacked root.
server.HERE = EDITOR
server.ROOT = BASE
server.CORE = BASE / "arts" / "plugins" / "core.catplugins"
plugin_io.ROOT = BASE


def title(text):
    if sys.platform == "win32":
        try:
            ctypes.windll.kernel32.SetConsoleTitleW(text)
        except (AttributeError, OSError):
            pass


def say(text):
    try:
        print(text, flush=True)
    except (AttributeError, OSError, UnicodeError):
        pass


def pause():
    # A packaged console closes on exit, which would hide any error above it.
    try:
        input("\nPress Enter to close this window.")
    except (EOFError, OSError, RuntimeError):
        pass


def listen(port):
    try:
        return ThreadingHTTPServer(("127.0.0.1", port), server.Handler)
    except OSError:
        # A second copy must not fight over the default port.
        return ThreadingHTTPServer(("127.0.0.1", 0), server.Handler)


def serving(port):
    """True when this port already answers with the editor page."""
    try:
        with urllib.request.urlopen("http://127.0.0.1:{}/".format(port), timeout=1.5) as page:
            return b"CatsWok" in page.read()
    except Exception:  # noqa: BLE001 - any failure just means "not our editor"
        return False


def main(argv=None):
    parser = argparse.ArgumentParser(description="Serve the CatsWok mesh editor.")
    parser.add_argument("--library", type=Path, help="ZIP containing additional .catmesh projects")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true", help="Do not open the default browser")
    parser.add_argument("--second", action="store_true", help="Start another copy instead of reusing the open one")
    args = parser.parse_args(argv)

    title("猫猫炒炒炒 编辑器 — 关闭此窗口即退出")
    # Double-clicking twice is common; reuse the running editor instead of stacking copies.
    if not args.second and serving(args.port):
        url = "http://127.0.0.1:{}/".format(args.port)
        say("CatsWok editor is already running: " + url)
        if not args.no_browser:
            webbrowser.open(url)
        return 0
    try:
        httpd = listen(args.port)
        httpd.translations = server.catalogs()
        httpd.files = server.routes(args.library, httpd.translations)
    except Exception as error:  # noqa: BLE001 - the window must show why it failed
        say("Editor failed to start: " + repr(error))
        pause()
        return 1

    url = "http://127.0.0.1:{}/".format(httpd.server_port)
    say("CatsWok editor: " + url)
    say("Close this window to stop the editor.")
    if not args.no_browser:
        threading.Timer(0.4, webbrowser.open, (url,)).start()
    try:
        with httpd:
            httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
