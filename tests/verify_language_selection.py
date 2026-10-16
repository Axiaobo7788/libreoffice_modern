#!/usr/bin/env python3
import sys
import zipfile


def main() -> int:
    if len(sys.argv) != 4:
        print("usage: verify_language_selection.py ODT language country", file=sys.stderr)
        return 2
    with zipfile.ZipFile(sys.argv[1]) as archive:
        content = archive.read("content.xml").decode("utf-8")
    language = f'fo:language="{sys.argv[2]}"'
    country = f'fo:country="{sys.argv[3]}"'
    if language not in content or country not in content:
        print(f"missing persisted language identity: {language} {country}", file=sys.stderr)
        return 1
    print(f"verified persisted language identity {sys.argv[2]}-{sys.argv[3]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
