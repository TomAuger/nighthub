#!/usr/bin/env python3
"""Sends firmware to a NightHub over Wi-Fi and waits until it is confirmed.

Usage: python tools/ota_push.py <ip-address> [firmware.bin]
"""
import http.client
import json
import re
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP_DESC_OFFSET = 32  # image header + first segment header
APP_DESC_MAGIC = 0xABCD5432
SHA_OFFSET = APP_DESC_OFFSET + 144  # app_elf_sha256 in esp_app_desc_t
CONFIRM_TIMEOUT_S = 120


def read_token():
    text = (ROOT / "secrets/dev_secrets.h").read_text()
    return re.search(r'DEV_OTA_TOKEN\s+"([^"]+)"', text).group(1)


def get_status(host):
    connection = http.client.HTTPConnection(host, timeout=4)
    try:
        connection.request("GET", "/api/v1/status")
        return json.loads(connection.getresponse().read())
    finally:
        connection.close()


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    host = sys.argv[1]
    path = Path(sys.argv[2]) if len(sys.argv) == 3 else ROOT / "build/nighthub.bin"
    image = path.read_bytes()
    if struct.unpack_from("<I", image, APP_DESC_OFFSET)[0] != APP_DESC_MAGIC:
        print("Warning: this does not look like ESP32 firmware")
    build_id = image[SHA_OFFSET:SHA_OFFSET + 8].hex()

    before = get_status(host)
    print(f"Running build {before['build_id']}, sending build {build_id} ({len(image) // 1024} KB)")
    if before["build_id"] == build_id:
        sys.exit("The device is already running this build.")

    connection = http.client.HTTPConnection(host, timeout=60)
    connection.request("POST", "/api/v1/ota", body=image, headers={
        "Authorization": f"Bearer {read_token()}", "Content-Type": "application/octet-stream"})
    response = connection.getresponse()
    body = response.read().decode()
    connection.close()
    if response.status != 200:
        sys.exit(f"Refused ({response.status}): {body}")

    print("Installed. Restarting and checking...")
    deadline = time.monotonic() + CONFIRM_TIMEOUT_S
    seen_new = False
    time.sleep(3)
    while time.monotonic() < deadline:
        try:
            now = get_status(host)
        except (OSError, http.client.HTTPException, ValueError):
            time.sleep(1)
            continue
        if now["build_id"] == build_id:
            seen_new = True
            if now["confirmed"]:
                print(f"Success: build {build_id} is running and confirmed.")
                return
        elif seen_new or now["uptime_s"] < before["uptime_s"]:
            sys.exit(f"Rolled back: the device is running build {now['build_id']}.")
        time.sleep(1)
    sys.exit("Timed out waiting for the device. Check it over USB.")


if __name__ == "__main__":
    main()
