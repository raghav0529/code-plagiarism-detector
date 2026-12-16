"""Run the C++ engine as a separate program: files in, JSON out."""
import json
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

from .uploads import UploadError

ROOT = Path(__file__).resolve().parents[2]
ENGINE = ROOT / "engine" / "build" / ("engine.exe" if sys.platform == "win32" else "engine")
TIMEOUT_SECONDS = 60
MAX_PAIRS = 200


class EngineError(RuntimeError):
    pass


def run(sources: list[bytes], starter: bytes | None) -> tuple[dict[str, Any], int]:
    """Return the engine's result and how long it took in milliseconds."""
    if not ENGINE.exists():
        raise EngineError("The engine is not built. Run: python engine/build.py")
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        paths = []
        for number, source in enumerate(sources):
            path = folder / f"{number}.java"
            path.write_bytes(source)
            paths.append(str(path))
        listing = folder / "files.txt"
        listing.write_text("\n".join(paths) + "\n", encoding="utf-8")
        command = [str(ENGINE), str(listing), "--top", str(MAX_PAIRS)]
        if starter:
            (folder / "starter").write_bytes(starter)
            command += ["--starter", str(folder / "starter")]
        began = time.perf_counter()
        try:
            done = subprocess.run(command, capture_output=True, timeout=TIMEOUT_SECONDS, check=False)
        except subprocess.TimeoutExpired as error:
            raise EngineError("Comparing these files took too long. Try fewer or smaller files.") from error
        elapsed = round((time.perf_counter() - began) * 1000)
    if done.returncode == 3:
        raise UploadError("The starter file is too long. Upload only the code the class was given.")
    if done.returncode != 0:
        raise EngineError("The engine could not compare these files.")
    return json.loads(done.stdout), elapsed
