"""Build the engine and its tests with g++, then run the tests.

    python engine/build.py
"""
import shutil
import subprocess
import sys
from pathlib import Path

ENGINE = Path(__file__).resolve().parent
BUILD = ENGINE / "build"
FLAGS = ["-std=c++17", "-O3", "-Wall", "-Wextra"]
if sys.platform == "win32":
    FLAGS.append("-static")  # so the program runs without the compiler's DLLs on PATH


def main() -> int:
    compiler = shutil.which("g++")
    if compiler is None:
        print("g++ was not found on PATH")
        return 1
    BUILD.mkdir(exist_ok=True)
    suffix = ".exe" if sys.platform == "win32" else ""
    library = [str(ENGINE / "src" / name) for name in ("lexer.cpp", "detector.cpp")]
    for name, entry in (("engine", "src/main.cpp"), ("tests", "tests/test_engine.cpp")):
        output = BUILD / (name + suffix)
        command = [compiler, *FLAGS, *library, str(ENGINE / entry), "-o", str(output)]
        if subprocess.run(command).returncode != 0:
            return 1
    return subprocess.run([str(BUILD / ("tests" + suffix))]).returncode


if __name__ == "__main__":
    sys.exit(main())
