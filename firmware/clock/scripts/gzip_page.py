"""PlatformIO pre-build step: the settings page from src/page.h, gzipped
into a header in the build folder (page_gz.h, kPageGz). The clock sends it
compressed, about a quarter of the size, so it reaches a phone on a weak
signal sooner and the animation stalls less while it goes."""

import gzip
from pathlib import Path

Import("env")  # noqa: F821 - provided by PlatformIO

src = Path(env.subst("$PROJECT_SRC_DIR")) / "page.h"  # noqa: F821
text = src.read_text(encoding="utf-8")
body = text[text.index('R"HTML(') + len('R"HTML(') : text.rindex(')HTML"')]
data = gzip.compress(body.encode("utf-8"), 9, mtime=0)

out = Path(env.subst("$BUILD_DIR")) / "gen"  # noqa: F821
out.mkdir(parents=True, exist_ok=True)
rows = (",".join(str(b) for b in data[i : i + 32]) for i in range(0, len(data), 32))
header = (
    "// Generated from src/page.h by scripts/gzip_page.py: do not edit.\n#pragma once\n#include <stdint.h>\n\n"
    f"static const uint8_t kPageGz[{len(data)}] = {{\n" + ",\n".join(rows) + "\n};\n"
)
target = out / "page_gz.h"
if not target.exists() or target.read_text() != header:
    target.write_text(header)
print(f"page: {len(body.encode())} bytes, gzipped {len(data)}")
env.Append(CPPPATH=[str(out)])  # noqa: F821
