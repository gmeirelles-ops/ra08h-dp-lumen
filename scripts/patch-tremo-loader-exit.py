#!/usr/bin/env python3
"""Safe tremo_loader patch: non-zero exit on failure only (idempotent)."""
from __future__ import annotations

import pathlib
import sys


def patch_exit_code(text: str) -> str:
    old = "    except Exception as e:\n        print(str(e))\n"
    new = "    except Exception as e:\n        print(str(e))\n        sys.exit(1)\n"
    if old in text and "sys.exit(1)" not in text.split("except Exception as e:")[-1][:80]:
        return text.replace(old, new, 1)
    return text


def main() -> int:
    path = pathlib.Path(sys.argv[1])
    text = path.read_text()
    text = patch_exit_code(text)
    path.write_text(text)
    print(f"patched (exit code): {path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
