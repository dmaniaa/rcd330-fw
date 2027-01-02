#!/usr/bin/env python3
"""Assemble the shim-free PQ CFW rootfs archive from local firmware.

Produces build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar containing the reviewed 5624
VW PQ ROW base with the five 8.5.9.9 CR222 replacements specified in
docs/cfw-rootfs.md. QEMU shims are never included in this archive; they are
layered on top at runtime/staging by tools/build_rootfs.sh and
tools/run_rcd330.sh.
"""

import hashlib
import io
from pathlib import Path
import tarfile
import tempfile


ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
BASE_SHA256 = "a96e60b30ab473ad0c9cce8f5a9b4a08ee3f6c8c2efe66eb2e451ff57d3e0f82"
DONOR = ROOT / "extracted-fw/8599_cr222"
ORIGINAL_FW = ROOT / "original-fw"
OUTPUT = ROOT / "build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar"
REPLACEMENTS = {
    "opt/audio_proc": "479179cd866ffe543439f033ac4cc5c8e99fb3c1158b5445d02e52c862a08f81",
    "opt/md_adapter": "4edecef339a2e80f9db7e735cbb1c4888e02fc3995c9690746512d1f160d2853",
    "opt/lib/mirrorlink/libmlc_iface.so": "068a2c7de789f6798d558acaf08fc778b51361dae63e8d29214acadd7884527c",
    "opt/lib/mirrorlink/libaupnp.so": "30af4b0dc74491d99b20fe48c3810c21d481f4525a0be094d2e0de7d6eca7a9c",
    "opt/lib/mirrorlink/libupnp.so": "eddd536eeab407436683b27c61ded1edab51bef8cb7c19fca6619468bb4719e6",
}


def _load_donor_payloads():
    """Load the five SHA-256-verified 8.5.9.9 CR222 donor binaries.

    Prefers extracted-fw/8599_cr222/ when present, and falls back to reading
    directly from any local *8.5.9.9*.tar archive under original-fw/.
    """
    if DONOR.is_dir() and all((DONOR / name).is_file() for name in REPLACEMENTS):
        payloads = {}
        for name, expected in REPLACEMENTS.items():
            path = DONOR / name
            payload = path.read_bytes()
            if hashlib.sha256(payload).hexdigest() != expected:
                raise ValueError(f"{path} does not match the reviewed 8.5.9.9 binary")
            payloads[name] = payload
        return payloads

    if ORIGINAL_FW.is_dir():
        candidates = sorted(p for p in ORIGINAL_FW.rglob("*8.5.9.9*.tar") if p.is_file())
        for tar_path in candidates:
            found = {}
            with tarfile.open(tar_path, "r:") as donor_tar:
                for member in donor_tar:
                    if not member.isfile():
                        continue
                    rel = member.name.lstrip("./")
                    if rel in REPLACEMENTS and rel not in found:
                        stream = donor_tar.extractfile(member)
                        if stream is not None:
                            found[rel] = stream.read()
                            if len(found) == len(REPLACEMENTS):
                                break
            if len(found) != len(REPLACEMENTS):
                continue
            for name, expected in REPLACEMENTS.items():
                if hashlib.sha256(found[name]).hexdigest() != expected:
                    raise ValueError(
                        f"{tar_path}:{name} does not match the reviewed 8.5.9.9 binary"
                    )
            return found

    raise FileNotFoundError(
        f"Missing 8.5.9.9 CR222 donor binaries (checked {DONOR} and {ORIGINAL_FW}/**/*8.5.9.9*.tar)"
    )


def build():
    with BASE.open("rb") as base:
        digest = hashlib.sha256()
        for chunk in iter(lambda: base.read(1024 * 1024), b""):
            digest.update(chunk)
        if digest.hexdigest() != BASE_SHA256:
            raise ValueError(f"{BASE} does not match the reviewed 5624 archive")
        base.seek(0)

        payloads = _load_donor_payloads()

        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=OUTPUT.parent) as temp:
            pending = Path(temp) / OUTPUT.name
            with tarfile.open(fileobj=base, mode="r:") as source, tarfile.open(pending, "w") as target:
                for member in source:
                    name = member.name
                    if name in REPLACEMENTS:
                        if not member.isfile() or name not in payloads:
                            raise ValueError(f"Unexpected member in 5624 archive: {name}")
                        payload = payloads.pop(name)
                        member.size = len(payload)
                        target.addfile(member, io.BytesIO(payload))
                    else:
                        stream = source.extractfile(member) if member.isfile() else None
                        target.addfile(member, stream)
            if payloads:
                raise ValueError(f"5624 archive is missing {', '.join(payloads)}")
            pending.replace(OUTPUT)

    print(f"Built shim-free CFW rootfs: {OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    try:
        build()
    except (OSError, ValueError, tarfile.TarError) as error:
        raise SystemExit(f"CFW rootfs build failed: {error}") from error
