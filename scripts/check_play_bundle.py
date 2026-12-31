#!/usr/bin/env python3
"""Checks an Android app bundle (.aab) before it goes to Google Play.

    scripts/check_play_bundle.py <bundle.aab> --version-code N --data DIR \
        --ads true|false

What Play, or the game on a phone, would trip over later:
- the manifest: the version code asked for, the target API Play requires, the
  oldest Android we support, not debuggable, no permission Play refuses
  a game, and the billing plugin the shop needs;
- the ads: their library and AdMob's number for the app in a build that has
  them, and nothing of them (the advertising ID above all, which Play asks
  about) in one that has not;
- every native library is for arm64-v8a, with its segments aligned for 16 KB
  memory pages, and Godot's and the extension's release libraries are there
  but no debug one;
- the bundle carries every data file in DIR, the build's number and the
  licences and privacy policy that must go with every copy;
- it is signed (by which key, only the uploader knows).

Only Python's own library: the bundle is a zip, its manifest a protocol
buffer (aapt2's XmlNode), of which this reads the few fields it needs.
"""

import argparse
import pathlib
import struct
import sys
import zipfile

PACKAGE = "io.github.wversteeg.tractorpulling"
MIN_SDK = 24
# Google Play's requirement for new apps and updates since 31 August 2026.
TARGET_SDK = 36
PAGE_BYTES = 16 * 1024
ABI = "arm64-v8a"
EXTENSION = f"base/lib/{ABI}/libtp_godot.android.template_release.arm64.so"
GODOT = f"base/lib/{ABI}/libgodot_android.so"
# Godot's library holds the name of its build target as a string of its own.
GODOT_RELEASE = b"\0template_release\0"
# All files access, which Play keeps for file managers, backup tools and the like.
REFUSED_PERMISSION = "android.permission.MANAGE_EXTERNAL_STORAGE"
# The shop: the billing plugin where Godot looks for it, and Google's library.
BILLING_PLUGIN = "org.godotengine.plugin.v2.GodotGooglePlayBilling"
INTERNET_PERMISSION = "android.permission.INTERNET"
# The link signing in comes back from the browser by (tools/godot/app_link).
APP_LINK = ("tractorpulling", "sign-in")
BILLING_PERMISSION = "com.android.vending.BILLING"
# The ads: the parts of AdMob's library the game talks to (Ads.PLUGINS), the
# app's number, and Google's test number, which pays nothing.
ADS_PLUGINS = [
    f"org.godotengine.plugin.v2.PoingGodotAdMob{part}"
    for part in ("", "InterstitialAd", "ConsentInformation", "UserMessagingPlatform")
]
ADS_APP_ID = "com.google.android.gms.ads.APPLICATION_ID"
ADS_TEST_ID = "ca-app-pub-3940256099942544~3347511713"
ADS_PERMISSION = "com.google.android.gms.permission.AD_ID"
LICENCES = [
    "assets/assets/sounds/LICENSE-engine-sim.txt",
    "assets/licences/LICENSE-godot-admob.txt",
    "assets/licences/LICENSE-godot-cpp.txt",
    "assets/licences/LICENSE-godot-google-play-billing.txt",
    "assets/licences/LICENSE-tomlplusplus.txt",
    "assets/licences/LICENSE-tractor-pulling.txt",
    "assets/licences/PRIVACY-en.txt",
    "assets/licences/PRIVACY-nl.txt",
]
BUILD_INFO = "assets/build_info.cfg"
SPONSORS = "assets/assets/sponsors/sponsors.cfg"

ELF_LOAD_SEGMENT = 1
# Field numbers in aapt2's Resources.proto.
NODE_ELEMENT = 1
ELEMENT_NAME, ELEMENT_ATTRIBUTE, ELEMENT_CHILD = 3, 4, 5
ATTRIBUTE_NAME, ATTRIBUTE_VALUE = 2, 3


def varint(data: bytes, at: int) -> tuple[int, int]:
    value = shift = 0
    while True:
        byte = data[at]
        at += 1
        value |= (byte & 0x7F) << shift
        shift += 7
        if byte < 0x80:
            return value, at


def fields(message: bytes) -> dict[int, list[bytes]]:
    """A message's length-delimited fields (strings and messages) by number."""
    out: dict[int, list[bytes]] = {}
    at = 0
    while at < len(message):
        key, at = varint(message, at)
        kind = key & 7
        if kind == 0:
            _, at = varint(message, at)
        elif kind == 1:
            at += 8
        elif kind == 5:
            at += 4
        elif kind == 2:
            size, at = varint(message, at)
            out.setdefault(key >> 3, []).append(message[at : at + size])
            at += size
        else:
            raise ValueError(f"unknown wire type {kind}")
    return out


def elements(node: bytes) -> list[tuple[str, dict[str, str]]]:
    """Every element at and below an XmlNode: its name and attributes."""
    out = []
    for message in fields(node).get(NODE_ELEMENT, []):
        element = fields(message)
        attributes = {}
        for attribute in map(fields, element.get(ELEMENT_ATTRIBUTE, [])):
            name = attribute[ATTRIBUTE_NAME][0].decode()
            attributes[name] = attribute.get(ATTRIBUTE_VALUE, [b""])[0].decode()
        out.append((element[ELEMENT_NAME][0].decode(), attributes))
        for child in element.get(ELEMENT_CHILD, []):
            out += elements(child)
    return out


def load_alignments(library: bytes) -> list[int]:
    """The alignment of each loaded segment of a 64-bit little-endian ELF file."""
    if library[:6] != b"\x7fELF\x02\x01":
        raise ValueError("not a 64-bit little-endian ELF file")
    (table,) = struct.unpack_from("<Q", library, 32)
    size, count = struct.unpack_from("<HH", library, 54)
    headers = (table + size * i for i in range(count))
    return [
        struct.unpack_from("<Q", library, at + 48)[0]
        for at in headers
        if struct.unpack_from("<I", library, at)[0] == ELF_LOAD_SEGMENT
    ]


def manifest_problems(manifest: bytes, version_code: int) -> list[str]:
    found = {}
    problems = []
    named = set()
    for name, attributes in elements(manifest):
        found.setdefault(name, attributes)
        named.add((name, attributes.get("name")))
        if name.startswith("uses-permission") and attributes.get("name") == REFUSED_PERMISSION:
            problems.append(f"the manifest asks for {REFUSED_PERMISSION}")
    for element, attribute, wanted in (
        ("manifest", "package", PACKAGE),
        ("manifest", "versionCode", str(version_code)),
        ("uses-sdk", "minSdkVersion", str(MIN_SDK)),
        ("uses-sdk", "targetSdkVersion", str(TARGET_SDK)),
    ):
        value = found.get(element, {}).get(attribute)
        if value != wanted:
            problems.append(f"the manifest's {attribute} is {value}, not {wanted}")
    for wanted in (("uses-permission", BILLING_PERMISSION), ("meta-data", BILLING_PLUGIN)):
        if wanted not in named:
            problems.append(f"the manifest has no {wanted[1]}: nothing can be bought")
    links = [a for name, a in elements(manifest) if name == "data"]
    if APP_LINK not in [(a.get("scheme"), a.get("host")) for a in links]:
        problems.append("the manifest has no link of the game's own: nobody comes back signed in")
    if ("uses-permission", INTERNET_PERMISSION) not in named:
        problems.append(f"the manifest has no {INTERNET_PERMISSION}: nobody can sign in")
    if found.get("application", {}).get("debuggable", "false") != "false":
        problems.append("the manifest says debuggable")
    return problems


def ads_problems(manifest: bytes, ads: bool) -> list[str]:
    named = {a["name"]: a.get("value") for _, a in elements(manifest) if "name" in a}
    parts = [*ADS_PLUGINS, ADS_APP_ID, ADS_PERMISSION]
    if not ads:
        return [f"the manifest has {part}, in a build without ads" for part in parts if part in named]
    if named.get(ADS_APP_ID) == ADS_TEST_ID:
        print("the ads are Google's test ads: ads/app_id in project.godot is its test number")
    return [f"the manifest has no {part}: no ads" for part in parts if part not in named]


def library_problems(bundle: zipfile.ZipFile, names: list[str]) -> list[str]:
    problems = []
    libraries = [name for name in names if name.endswith(".so")]
    problems += [f"no {name}" for name in (EXTENSION, GODOT) if name not in libraries]
    if GODOT in libraries and GODOT_RELEASE not in bundle.read(GODOT):
        problems.append(f"{GODOT} is not Godot's release build")
    for name in libraries:
        if f"/lib/{ABI}/" not in name:
            problems.append(f"{name} is not for {ABI}")
        if "template_debug" in name:
            problems.append(f"{name} is a debug library")
        if any(alignment % PAGE_BYTES for alignment in load_alignments(bundle.read(name))):
            problems.append(f"{name} is not aligned for 16 KB pages")
    return problems


def check(
    path: pathlib.Path, version_code: int, data: pathlib.Path, ads: bool
) -> list[str]:
    with zipfile.ZipFile(path) as bundle:
        names = bundle.namelist()
        manifest = bundle.read("base/manifest/AndroidManifest.xml")
        problems = manifest_problems(manifest, version_code) + ads_problems(manifest, ads)
        problems += library_problems(bundle, names)
    # The project's files are in an asset pack of their own: <pack>/assets/...
    assets = {name.partition("/")[2] for name in names}
    wanted = [f"assets/data/{f.relative_to(data).as_posix()}" for f in data.rglob("*.toml")]
    if not wanted:
        problems.append(f"no data files in {data} to look for")
    problems += [f"no {name}" for name in [*wanted, *LICENCES, BUILD_INFO, SPONSORS] if name not in assets]
    if not any(n.startswith("META-INF/") and n.endswith((".RSA", ".EC", ".DSA")) for n in names):
        problems.append("it is not signed")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.partition("\n")[0])
    parser.add_argument("bundle", type=pathlib.Path)
    parser.add_argument("--version-code", type=int, required=True)
    parser.add_argument("--data", type=pathlib.Path, required=True)
    parser.add_argument("--ads", choices=("true", "false"), required=True)
    arguments = parser.parse_args()
    problems = check(
        arguments.bundle, arguments.version_code, arguments.data, arguments.ads == "true"
    )
    for problem in problems:
        print(f"{arguments.bundle.name}: {problem}", file=sys.stderr)
    if not problems:
        size_mb = arguments.bundle.stat().st_size / 1e6
        print(f"{arguments.bundle.name}: fit for Google Play, {size_mb:.0f} MB")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
