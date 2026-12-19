#!/usr/bin/env python3
"""Extract metadata + assets from .mrt theme archive for GitHub Actions.

Everything returned here is written to $GITHUB_OUTPUT and interpolated into
shell steps, so values are flattened to a single printable line and length
limited. Archive members are extracted by hand (never ZipFile.extract) so a
crafted entry name cannot escape the output directory.
"""

import argparse
import json
import os
import re
import sys
import zipfile
from pathlib import Path

MAX_TEXT = 200
MAX_FONTS = 16
MAX_FONT_BYTES = 8 * 1024 * 1024
MAX_TOTAL_FONT_BYTES = 32 * 1024 * 1024
MAX_MEMBERS = 256
MAX_JSON_BYTES = 1024 * 1024


def clean_text(value, limit=MAX_TEXT):
    """Flatten to one printable line so the value is safe in CI output."""
    if not isinstance(value, str):
        return ""
    value = re.sub(r"[\x00-\x1f\x7f]+", " ", value)
    value = re.sub(r"\s+", " ", value).strip()
    return value[:limit]


def clean_id(name):
    theme_id = re.sub(r"[^a-z0-9-]+", "-", name.lower())
    return re.sub(r"-+", "-", theme_id).strip("-") or "theme"


def font_member(name):
    """Return the file name for a fonts/<file> member, or None if unsafe."""
    if "\\" in name:
        return None
    parts = name.split("/")
    if len(parts) != 2 or parts[0] != "fonts":
        return None
    base = parts[1]
    if not base or base in (".", "..") or "/" in base:
        return None
    if not base.lower().endswith((".ttf", ".otf")):
        return None
    return base


def read_member(zf, info, limit):
    if info.file_size > limit:
        raise ValueError(f"{info.filename} is too large ({info.file_size} bytes)")
    return zf.read(info)


def main():
    parser = argparse.ArgumentParser(description="Extract .mrt theme info")
    parser.add_argument("--mrt", required=True, help="Path to theme file (.zip/.mrt)")
    parser.add_argument("--outdir", default=".", help="Output directory")
    args = parser.parse_args()

    outdir = Path(args.outdir)
    outdir.mkdir(parents=True, exist_ok=True)

    try:
        with zipfile.ZipFile(args.mrt, "r") as zf:
            infos = zf.infolist()
            if len(infos) > MAX_MEMBERS:
                raise ValueError(f"archive has too many entries ({len(infos)})")

            by_name = {i.filename: i for i in infos}
            if "theme.json" not in by_name:
                print(json.dumps({"error": "theme.json missing from archive", "valid": False}))
                sys.exit(1)

            theme_data = json.loads(read_member(zf, by_name["theme.json"], MAX_JSON_BYTES))
            meta = theme_data if isinstance(theme_data, dict) else {}

            theme_name = clean_text(meta.get("name", "")) or clean_text(os.environ.get("THEME_NAME", "")) or "Untitled"
            theme_author = clean_text(meta.get("author", "")) or clean_text(os.environ.get("THEME_AUTHOR", "")) or "Unknown"
            theme_version = clean_text(meta.get("version", ""), 32) or "1.0"
            theme_desc = clean_text(meta.get("description", ""), 500)

            raw_fonts = meta.get("fonts_required", [])
            fonts_required = []
            if isinstance(raw_fonts, list):
                for family in raw_fonts[:MAX_FONTS]:
                    family = clean_text(family, 100)
                    if family:
                        fonts_required.append(family)

            config = meta.get("config", {})
            config_keys = list(config.keys())[:MAX_MEMBERS] if isinstance(config, dict) else []

            preview_extracted = False
            if "preview.png" in by_name:
                (outdir / "preview.png").write_bytes(
                    read_member(zf, by_name["preview.png"], MAX_FONT_BYTES)
                )
                preview_extracted = True

            font_files = []
            total_bytes = 0
            for info in infos:
                base = font_member(info.filename)
                if base is None:
                    continue
                data = read_member(zf, info, MAX_FONT_BYTES)
                total_bytes += len(data)
                if total_bytes > MAX_TOTAL_FONT_BYTES:
                    raise ValueError("embedded fonts exceed the total size limit")
                (outdir / base).write_bytes(data)
                font_files.append(base)

            result = {
                "valid": True,
                "id": clean_id(theme_name),
                "name": theme_name,
                "author": theme_author,
                "version": theme_version,
                "description": theme_desc,
                "has_preview": preview_extracted,
                "font_count": len(font_files),
                "fonts_required": fonts_required,
                "config_keys": config_keys,
            }
            print(json.dumps(result))

    except zipfile.BadZipFile:
        print(json.dumps({"error": "Invalid ZIP", "valid": False}))
        sys.exit(1)
    except json.JSONDecodeError as e:
        print(json.dumps({"error": f"Invalid theme.json: {e}", "valid": False}))
        sys.exit(1)
    except Exception as e:
        print(json.dumps({"error": clean_text(str(e)) or "invalid archive", "valid": False}))
        sys.exit(1)


if __name__ == "__main__":
    main()
