#!/usr/bin/env python3
"""Wrap a Zephyr/MCUboot signed image into a .knxfwp package.

A KNX Firmware Package (.knxfwp) is a ZIP file with Manifest.xml and the firmware
blob at its root. This script builds the manifest, hashes the blob and zips both.
See the KNX "Firmware Package File Format Specification" for the manifest format.

This script is intended for testing and development only. It creates an unsigned
package with development default values, and must not be used to create packages
for production devices.

Usage:
    make_knxfwp.py SRC OUT VERSION [options]

Arguments:
    SRC      Signed MCUboot image (e.g. build/app/zephyr/zephyr.signed.bin). Must be
             non-empty and start with the MCUboot header magic.
    OUT      Output package path (.knxfwp), or with --manifest-only the path of
             the Manifest.xml to write. Parent directories are created and an
             existing file is overwritten.
    VERSION  Firmware version as M.m.p.b (four dot-separated integers with up to
             3, 3, 5 and 5 digits, as the manifest schema requires). Used as
             FirmwareVersion and as the FirmwarePart version.

Options (defaults in brackets):
    --manifest-only            Write only Manifest.xml to OUT (no ZIP); the hash is
                               still computed from SRC
    --provider-id N            KNX manufacturer ID of the firmware provider, 0..65535 [250]
    --package-version N        PackageVersion, 0..65535; increase it when only
                               non-firmware data of the package changes [1]
    --payload-size N           RestrictPayloadSize in bytes per transfer, 0..65535 [512]
    --hardware-reference HEX   16 upper-case hex digits (8 octets) the device must
                               report as PID_HARDWARE_REFERENCE [00FA000102030405]
    --part-id HEX              20 upper-case hex digits (10 octets) used as
                               PID_FIRMWARE_PART_ID [0102030405060708090A]
    --friendly-name TEXT       Name shown to the user [KNX virtual sensor (LSSB)]

Example:
    scripts/make_knxfwp.py build/sensor/light_switch_sensor/zephyr/zephyr.signed.bin \\
        build/sensor.knxfwp 1.2.0.0 --package-version 2

What the package contains:
    Manifest.xml        Firmware element with UpdateMethod="IoT", one ApplicableTo
                        and one FirmwarePart whose Hash is the SHA256 of the blob.
    zephyr.signed.bin   The unmodified image.

Notes:
    * The package is NOT signed. The manifest needs an XML DSig signature for
      production use; sign it with the KNX tool, then verify:
          fwpkg sign OUT --certificate-path cert.pfx --output SIGNED.knxfwp
          fwpkg verify SIGNED.knxfwp -p public_key.pem
    * Output is reproducible: ZIP entry timestamps are taken from the image file's
      mtime (UTC, not before 1980), so the same image gives a byte-identical package.
    * Errors (bad option value, missing file, not an MCUboot image) exit non-zero
      with a message.
"""

import argparse
import hashlib
import re
import sys
import time
import zipfile
from collections.abc import Callable
from pathlib import Path
from xml.sax.saxutils import escape

# Name of the blob inside the ZIP; must match FirmwarePart/@FileName.
BLOB_NAME = "zephyr.signed.bin"

# Earliest timestamp a ZIP entry can store (the ZIP epoch).
ZIP_EPOCH: tuple[int, int, int, int, int, int] = (1980, 1, 1, 0, 0, 0)

# MCUboot image header magic (IMAGE_MAGIC 0x96f3b83d, little-endian).
MCUBOOT_MAGIC: bytes = bytes.fromhex("3db8f396")


def hex_digits(n: int) -> Callable[[str], str]:
    """argparse type: exactly n upper-case hex digits."""

    def check(value: str) -> str:
        if not re.fullmatch(rf"[0-9A-F]{{{n}}}", value):
            raise argparse.ArgumentTypeError(f"must be {n} upper-case hex digits")
        return value

    return check


def version(value: str) -> str:
    if not re.fullmatch(r"\d{1,3}\.\d{1,3}\.\d{1,5}\.\d{1,5}", value):
        raise argparse.ArgumentTypeError(
            "must be M.m.p.b (up to 3, 3, 5, 5 digits), e.g. 1.0.0.0"
        )
    return value


def u16(value: str) -> int:
    try:
        n = int(value)
    except ValueError:
        n = -1
    if not 0 <= n <= 0xFFFF:
        raise argparse.ArgumentTypeError("must be an integer 0..65535")
    return n


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("src", type=Path, help="signed firmware image (zephyr.signed.bin)")
    p.add_argument("out", type=Path, help="output .knxfwp file")
    p.add_argument("version", type=version, help="firmware version M.m.p.b")
    p.add_argument("--provider-id", type=u16, default=250)
    p.add_argument("--package-version", type=u16, default=1)
    p.add_argument("--payload-size", type=u16, default=512)
    p.add_argument(
        "--hardware-reference", type=hex_digits(16), default="00FA000102030405"
    )
    p.add_argument("--part-id", type=hex_digits(20), default="0102030405060708090A")
    p.add_argument("--friendly-name", default="KNX virtual sensor (LSSB)")
    p.add_argument(
        "--manifest-only",
        action="store_true",
        help="write only Manifest.xml to OUT instead of a .knxfwp package",
    )
    return p.parse_args()


def read_mcuboot_image(path: Path) -> bytes:
    """Return the image bytes, exiting with an error if it is not an MCUboot image."""
    if not path.is_file() or path.stat().st_size == 0:
        sys.exit(f"error: {path} is missing or empty")
    blob = path.read_bytes()
    if blob[:4] != MCUBOOT_MAGIC:
        sys.exit(f"error: {path} is not an MCUboot image (bad header magic)")
    return blob


def image_date_time(path: Path) -> tuple[int, int, int, int, int, int]:
    """ZIP timestamp (UTC) from the image file's mtime, so the same image gives the same ZIP.

    The MCUboot header carries no build time, so the file mtime is used.
    """
    return max(time.gmtime(path.stat().st_mtime)[:6], ZIP_EPOCH)


def add_entry(
    z: zipfile.ZipFile,
    name: str,
    data: bytes,
    date_time: tuple[int, int, int, int, int, int],
) -> None:
    """Add a deflated entry with the given timestamp and fixed permissions."""
    info = zipfile.ZipInfo(name, date_time=date_time)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o644 << 16
    z.writestr(info, data)


def build_manifest(
    blob: bytes,
    version: str,
    provider_id: int,
    package_version: int,
    payload_size: int,
    hardware_reference: str,
    part_id: str,
    friendly_name: str,
) -> str:
    """Return Manifest.xml text for the firmware blob and manifest attribute values."""
    blob_hash = hashlib.sha256(blob).hexdigest().upper()
    name = escape(friendly_name, {'"': "&quot;", "'": "&apos;"})
    return f"""<?xml version="1.0" encoding="UTF-8"?>
<Firmware xmlns="http://knx.org/xml/firmware/10"
          ProviderId="{provider_id}" UpdateMethod="IoT" RestrictPayloadSize="{payload_size}" FirmwareVersion="{version}" PackageVersion="{package_version}" FriendlyName="{name}">
  <ApplicableTo>
    <ApplicableTo HardwareReference="{hardware_reference}"/>
  </ApplicableTo>
  <FirmwareParts>
    <FirmwarePart Identifier="{part_id}" Version="{version}"
                  FileName="{BLOB_NAME}" Hash="{blob_hash}"/>
  </FirmwareParts>
</Firmware>
"""


def main() -> None:
    args = parse_args()
    blob = read_mcuboot_image(args.src)
    date_time = image_date_time(args.src)
    manifest = build_manifest(
        blob,
        args.version,
        args.provider_id,
        args.package_version,
        args.payload_size,
        args.hardware_reference,
        args.part_id,
        args.friendly_name,
    )
    print(
        "warning: the package is unsigned and intended for testing and development only",
        file=sys.stderr,
    )
    args.out.parent.mkdir(parents=True, exist_ok=True)
    if args.manifest_only:
        args.out.write_text(manifest, encoding="utf-8")
        print(f"wrote {args.out} (manifest only)")
        return
    with zipfile.ZipFile(args.out, "w") as z:
        add_entry(z, "Manifest.xml", manifest.encode("utf-8"), date_time)
        add_entry(z, BLOB_NAME, blob, date_time)
    print(f"wrote {args.out} ({len(blob)} byte blob)")


if __name__ == "__main__":
    main()
