#!/usr/bin/env python3
"""Creates the files in secrets/ that git ignores. Never overwrites existing ones."""
import os
import secrets
import subprocess
import sys
from pathlib import Path

FOLDER = Path(__file__).resolve().parent.parent / "secrets"
HEADER = FOLDER / "dev_secrets.h"
KEY = FOLDER / "signing_key.pem"

TEMPLATE = """// Local development secrets. Git ignores this file.
#pragma once

// Allows firmware updates over Wi-Fi. Generated; no need to change it.
#define DEV_OTA_TOKEN "{token}"
"""


def main():
    os.umask(0o077)
    FOLDER.mkdir(exist_ok=True)
    if HEADER.exists():
        print(f"Kept existing {HEADER}")
    else:
        HEADER.write_text(TEMPLATE.format(token=secrets.token_hex(32)))
        print(f"Created {HEADER}")
    if KEY.exists():
        print(f"Kept existing {KEY}")
    else:
        subprocess.run([sys.executable, "-m", "espsecure", "generate-signing-key",
                        "--version", "2", "--scheme", "rsa3072", str(KEY)], check=True)
        print(f"Created {KEY}: back it up somewhere safe")


if __name__ == "__main__":
    main()
