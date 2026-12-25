"""Run the Windows P2 field check in a disposable Chromium-family profile."""
from pathlib import Path
import argparse
import subprocess
import sys
import tempfile


def main(probe, browser, editable, mode):
    probe = Path(probe).resolve(strict=True)
    page = Path(__file__).resolve().with_name("fields.html").as_uri()
    if editable:
        page += "#login"
    with tempfile.TemporaryDirectory(prefix="pawcloser-") as profile:
        process = subprocess.Popen([
            browser, f"--user-data-dir={profile}", "--no-first-run",
            "--no-default-browser-check", "--disable-background-networking",
            "--disable-background-mode", f"--app={page}",
        ])
        try:
            result = subprocess.run([probe, mode, str(process.pid)], timeout=55)
            return result.returncode
        except subprocess.TimeoutExpired:
            print("Browser check timed out.", file=sys.stderr)
            return 2
        finally:
            # Normally the probe closes the window. Bound cleanup if the page
            # never loads or loses focus. Only this temporary profile is ours.
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe")
    parser.add_argument("browser")
    parser.add_argument("--editable", action="store_true", help="use empty editable login fields")
    preparation = parser.add_mutually_exclusive_group()
    preparation.add_argument("--after-click", dest="mode", action="store_const", const="--browser-after-click",
                             help="simulate a click before the first key")
    preparation.add_argument("--foreground", dest="mode", action="store_const", const="--browser-foreground",
                             help="prepare a stable foreground window before the first key")
    parser.set_defaults(mode="--browser")
    sys.exit(main(**vars(parser.parse_args())))
