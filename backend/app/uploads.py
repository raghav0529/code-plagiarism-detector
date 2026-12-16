"""Turn uploaded files into a checked list of submissions.

Uploaded names are only ever used as labels, never as paths on disk, and zip
files are read in memory without being extracted.
"""
import io
import zipfile
import zlib
from dataclasses import dataclass
from pathlib import PurePosixPath

MAX_FILES = 100
MAX_FILE_BYTES = 200_000
MAX_TOTAL_BYTES = 1_000_000
MAX_NAME_LENGTH = 120


class UploadError(ValueError):
    """A problem the person uploading can fix. The message is shown to them."""


@dataclass
class Submission:
    name: str
    data: bytes


def _label(name: str) -> str:
    parts = [p for p in PurePosixPath(name.replace("\\", "/")).parts if p not in ("/", "..", ".")]
    cleaned = "".join(c for c in "/".join(parts) if c.isprintable())
    return cleaned[-MAX_NAME_LENGTH:] or "unnamed.java"


def _too_big(name: str) -> UploadError:
    return UploadError(f"{name} is larger than {MAX_FILE_BYTES // 1000} kB.")


def _check_room(found: list[Submission], content: bytes) -> None:
    """Stop as soon as a limit is passed, so many zips cannot fill the memory."""
    if len(found) >= MAX_FILES:
        raise UploadError(f"Upload at most {MAX_FILES} Java files at a time.")
    if sum(len(s.data) for s in found) + len(content) > MAX_TOTAL_BYTES:
        raise UploadError(f"The Java files add up to more than {MAX_TOTAL_BYTES // 1_000_000} MB.")


def _from_zip(filename: str, data: bytes, found: list[Submission]) -> None:
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            for info in archive.infolist():
                path = PurePosixPath(info.filename)
                hidden = any(p == "__MACOSX" or (p.startswith(".") and p != "..") for p in path.parts)
                if info.is_dir() or hidden or path.suffix.lower() != ".java":
                    continue
                # Other methods (bzip2, LZMA) can expand far past the limit in one read.
                if info.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                    raise UploadError(f"{_label(filename)} uses a compression type that is not accepted.")
                # Read one byte past the limit: the size stored in a zip can lie.
                with archive.open(info) as member:
                    content = member.read(MAX_FILE_BYTES + 1)
                if len(content) > MAX_FILE_BYTES:
                    raise _too_big(_label(info.filename))
                _check_room(found, content)
                found.append(Submission(_label(info.filename), content))
    except UploadError:
        raise  # it is a ValueError too, and already says what is wrong
    # Damaged zips raise many things, including ValueError and UnicodeDecodeError.
    except (zipfile.BadZipFile, zlib.error, EOFError, OSError, ValueError, NotImplementedError,
            RuntimeError) as error:
        raise UploadError(f"{_label(filename)} is not a zip file that can be read.") from error


def collect(files: list[tuple[str, bytes]]) -> list[Submission]:
    """Validate (filename, bytes) pairs and expand any zip files."""
    found: list[Submission] = []
    for filename, data in files:
        suffix = PurePosixPath(filename.replace("\\", "/")).suffix.lower()
        if suffix == ".zip":
            _from_zip(filename, data, found)
        elif suffix == ".java":
            if len(data) > MAX_FILE_BYTES:
                raise _too_big(_label(filename))
            _check_room(found, data)
            found.append(Submission(_label(filename), data))
        else:
            raise UploadError(f"{_label(filename)} is not a .java or .zip file.")
    if len(found) < 2:
        raise UploadError("Upload at least two Java files, or a zip that holds two or more.")

    seen: dict[str, int] = {}
    for submission in found:  # give repeated names a number
        count = seen.get(submission.name, 0) + 1
        seen[submission.name] = count
        if count > 1:
            submission.name = f"{submission.name} ({count})"
    return found
