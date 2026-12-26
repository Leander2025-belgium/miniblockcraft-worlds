#!/usr/bin/env python3
"""Downloads the CC0 assets of Tools/assets/asset_manifest.json and records their licences.

Runs on the developer's machine (the cloud environment this was written in cannot reach the
asset hosts). Only the Python standard library is used, so the Python that ships with Unreal
Engine works too.

  python3 Tools/assets/fetch_assets.py              resolve, download, verify, lock, register
  python3 Tools/assets/fetch_assets.py --dry-run    only resolve which assets would be used
  python3 Tools/assets/fetch_assets.py --verify     check files on disk against the lock file
  python3 Tools/assets/fetch_assets.py --only road_asphalt,beach_sand

What it writes (paths relative to the project folder):
  AssetSource/<target>/<slot>/...        raw downloads (git-ignored; import them with the editor script)
  Docs/assets-lock.json                  exact asset ids, URLs, checksums, authors, licence
  Docs/02b-gedownloade-assets.md         licence register of the downloaded assets (generated)

A slot is resolved by its query once; after that the lock pins the asset id, so every later run
downloads the same files. Delete a slot from the lock to pick again.

The API layouts used here (Poly Haven api.polyhaven.com, ambientCG api/v2) were written from
their public documentation but could not be tried from the development environment; if a
provider changes its API, the script stops with a message that names the field it missed.
"""
import argparse
import hashlib
import io
import json
import os
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.abspath(os.path.join(HERE, "..", ".."))
MANIFEST = os.path.join(HERE, "asset_manifest.json")
LOCK = os.path.join(PROJECT, "Docs", "assets-lock.json")
REGISTER = os.path.join(PROJECT, "Docs", "02b-gedownloade-assets.md")
SOURCE_DIR = os.path.join(PROJECT, "AssetSource")

POLYHAVEN_API = os.environ.get("GENESIS_POLYHAVEN_API", "https://api.polyhaven.com")
AMBIENTCG_API = os.environ.get("GENESIS_AMBIENTCG_API", "https://ambientcg.com/api/v2")
# Generic client name (no personal data), as both providers ask API users to identify their tool.
USER_AGENT = "MetropolisGenesisAssetFetcher/1.0"


class FetchError(Exception):
    pass


def http_get(url, binary=False, retries=3):
    last = None
    for attempt in range(retries):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read()
                return data if binary else json.loads(data.decode("utf-8"))
        except urllib.error.HTTPError as e:
            if e.code in (403, 404):
                raise FetchError(f"{url}: HTTP {e.code} (geen toegang of niet gevonden)")
            last = e
        except (urllib.error.URLError, TimeoutError, ConnectionError) as e:
            last = e
        time.sleep(1.5 * (attempt + 1))
    raise FetchError(f"{url}: niet bereikbaar ({last}). Controleer je internetverbinding, proxy of firewall.")


def need(obj, *keys):
    """obj[k1][k2]... with an error that names the missing field (provider API changed?)."""
    cur = obj
    path = []
    for k in keys:
        path.append(str(k))
        if not isinstance(cur, dict) or k not in cur:
            raise FetchError("antwoord van de provider mist het veld " + "/".join(path))
        cur = cur[k]
    return cur


def safe_join(base, rel):
    target = os.path.abspath(os.path.join(base, rel))
    if not target.startswith(os.path.abspath(base) + os.sep):
        raise FetchError(f"onveilig pad in download: {rel}")
    return target


def save(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


# --------------------------------------------------------------------------- Poly Haven
def polyhaven_resolve(slot, pinned, used):
    if pinned:
        return pinned
    query = {"type": slot["type"]}
    query.update(slot.get("query", {}))
    assets = http_get(f"{POLYHAVEN_API}/assets?{urllib.parse.urlencode(query)}")
    if not isinstance(assets, dict) or not assets:
        raise FetchError(f"geen Poly Haven-assets voor {query}")
    # Deterministic choice: most downloaded, then by id; an asset already used by another slot is skipped.
    ranked = [k for k, _ in sorted(assets.items(), key=lambda kv: (-int(kv[1].get("download_count", 0)), kv[0]))]
    fresh = [k for k in ranked if k not in used]
    return (fresh or ranked)[0]


def polyhaven_files(slot, asset_id):
    files = http_get(f"{POLYHAVEN_API}/files/{urllib.parse.quote(asset_id)}")
    res = slot.get("resolution", "2k")
    out = []  # (relative path, url, md5 or None, size)
    if slot["type"] == "textures":
        for m in slot["maps"]:
            variants = need(files, m, res)
            ext = "jpg" if "jpg" in variants else ("png" if "png" in variants else sorted(variants)[0])
            f = variants[ext]
            out.append((f"{asset_id}_{m}_{res}.{ext}", need(f, "url"), f.get("md5"), f.get("size")))
    elif slot["type"] == "models":
        f = need(files, "gltf", res, "gltf")
        out.append((f"{asset_id}.gltf", need(f, "url"), f.get("md5"), f.get("size")))
        for rel, inc in sorted(f.get("include", {}).items()):
            out.append((rel, need(inc, "url"), inc.get("md5"), inc.get("size")))
    elif slot["type"] == "hdris":
        f = need(files, "hdri", res, slot.get("format", "hdr"))
        out.append((f"{asset_id}_{res}.{slot.get('format', 'hdr')}", need(f, "url"), f.get("md5"), f.get("size")))
    else:
        raise FetchError(f"onbekend Poly Haven-type {slot['type']}")
    return out


def polyhaven_info(asset_id):
    info = http_get(f"{POLYHAVEN_API}/info/{urllib.parse.quote(asset_id)}")
    authors = sorted((info.get("authors") or {}).keys())
    return info.get("name", asset_id), authors, f"https://polyhaven.com/a/{asset_id}"


def fetch_polyhaven(slot, pinned, dest, dry_run, used):
    asset_id = polyhaven_resolve(slot, pinned, used)
    name, authors, page = polyhaven_info(asset_id)
    entry = {"slot": slot["slot"], "provider": "polyhaven", "id": asset_id, "name": name, "authors": authors,
             "licence": "CC0-1.0", "source_page": page, "files": []}
    if dry_run:
        return entry
    for rel, url, md5, size in polyhaven_files(slot, asset_id):
        data = http_get(url, binary=True)
        if md5 and hashlib.md5(data).hexdigest() != md5:
            raise FetchError(f"{rel}: md5 klopt niet (download beschadigd?)")
        if size and int(size) != len(data):
            raise FetchError(f"{rel}: grootte {len(data)} wijkt af van {size}")
        save(safe_join(dest, rel), data)
        entry["files"].append({"path": rel, "url": url, "sha256": sha256(data), "size": len(data)})
    return entry


# --------------------------------------------------------------------------- ambientCG
def fetch_ambientcg(slot, pinned, dest, dry_run, used):
    params = {"type": slot["type"], "include": "downloadData", "limit": "20", "sort": "Popular"}
    if pinned:
        params["id"] = pinned
    else:
        params.update(slot.get("query", {}))
    found = need(http_get(f"{AMBIENTCG_API}/full_json?{urllib.parse.urlencode(params)}"), "foundAssets")
    if not found:
        raise FetchError(f"geen ambientCG-assets voor {params}")
    asset = next((a for a in found if a.get("assetId") not in used), found[0])
    asset_id = need(asset, "assetId")
    entry = {"slot": slot["slot"], "provider": "ambientcg", "id": asset_id, "name": asset.get("displayName", asset_id),
             "authors": ["ambientCG (Lennart Demes)"], "licence": "CC0-1.0", "source_page": f"https://ambientcg.com/view?id={asset_id}",
             "files": []}
    if dry_run:
        return entry
    downloads = need(asset, "downloadFolders", "default", "downloadFiletypeCategories", "zip", "downloads")
    pick = [d for d in downloads if d.get("attribute") == slot.get("attribute", "2K-JPG")]
    if not pick:
        raise FetchError(f"{asset_id}: geen download met attribuut {slot.get('attribute')}")
    url = need(pick[0], "fullDownloadPath")
    data = http_get(url, binary=True)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            target = safe_join(dest, info.filename)
            content = z.read(info)
            save(target, content)
            entry["files"].append({"path": info.filename, "url": url + "#" + info.filename, "sha256": sha256(content), "size": len(content)})
    entry["archive_sha256"] = sha256(data)
    return entry


PROVIDERS = {"polyhaven": fetch_polyhaven, "ambientcg": fetch_ambientcg}


# --------------------------------------------------------------------------- register
def write_register(lock):
    lines = [
        "# 02b · Gedownloade CC0-assets (gegenereerd)",
        "",
        "Dit bestand wordt geschreven door `Tools/assets/fetch_assets.py` op basis van `Docs/assets-lock.json`.",
        "Pas het niet met de hand aan; handmatig toegevoegde assets horen in `02-licentieregister.md`.",
        "",
        "| Slot | Asset | Bron | Auteur(s) | Licentie | Bestanden |",
        "|---|---|---|---|---|---|",
    ]
    for slot, e in sorted(lock.get("assets", {}).items()):
        if not e.get("files"):
            continue  # pinned by hand but not (yet) downloaded: nothing is in the project
        lines.append(f"| {slot} | {e.get('name', e['id'])} (`{e['id']}`) | {e.get('source_page', '')} | {', '.join(e.get('authors', [])) or 'onbekend'} | "
                     f"{e.get('licence', '?')} | {len(e['files'])} |")
    lines.append("")
    os.makedirs(os.path.dirname(REGISTER), exist_ok=True)
    with open(REGISTER, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


def load_lock():
    if os.path.exists(LOCK):
        with open(LOCK, encoding="utf-8") as f:
            return json.load(f)
    return {"comment": "Gegenereerd door Tools/assets/fetch_assets.py", "assets": {}}


def verify(lock):
    bad = 0
    for name, e in sorted(lock.get("assets", {}).items()):
        slot = next((s for s in MANIFEST_DATA["slots"] if s["slot"] == name), None)
        if not slot:
            print(f"ONBEKEND   {name}: staat in de lock maar niet meer in het manifest")
            continue
        base = os.path.join(SOURCE_DIR, slot["target"], name)
        for f in e.get("files", []):
            p = os.path.join(base, f["path"])
            if not os.path.exists(p):
                print(f"ONTBREEKT  {name}: {f['path']}")
                bad += 1
                continue
            with open(p, "rb") as h:
                if sha256(h.read()) != f["sha256"]:
                    print(f"GEWIJZIGD  {name}: {f['path']}")
                    bad += 1
    print("Alle bestanden komen overeen met de lock." if bad == 0 else f"{bad} probleem/problemen.")
    return bad == 0


def main(argv=None):
    global MANIFEST_DATA
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--verify", action="store_true")
    ap.add_argument("--only", default="")
    args = ap.parse_args(argv)
    with open(MANIFEST, encoding="utf-8") as f:
        MANIFEST_DATA = json.load(f)
    lock = load_lock()
    if args.verify:
        return 0 if verify(lock) else 1
    only = {s for s in args.only.split(",") if s}
    failed = []
    used = {e["id"] for e in lock["assets"].values() if "id" in e}
    for slot in MANIFEST_DATA["slots"]:
        if only and slot["slot"] not in only:
            continue
        pinned = lock["assets"].get(slot["slot"], {}).get("id")
        dest = os.path.join(SOURCE_DIR, slot["target"], slot["slot"])
        try:
            entry = PROVIDERS[slot["provider"]](slot, pinned, dest, args.dry_run, used)
            used.add(entry["id"])
            if entry["licence"] not in MANIFEST_DATA["allowed_licences"]:
                raise FetchError(f"licentie {entry['licence']} is niet toegestaan")
            print(f"{'GEVONDEN ' if args.dry_run else 'OK       '} {slot['slot']:<18} {entry['provider']}:{entry['id']}  ({len(entry['files'])} bestanden)")
            if not args.dry_run:
                lock["assets"][slot["slot"]] = entry
        except FetchError as e:
            print(f"MISLUKT   {slot['slot']:<18} {e}")
            failed.append(slot["slot"])
    if not args.dry_run:
        os.makedirs(os.path.dirname(LOCK), exist_ok=True)
        with open(LOCK, "w", encoding="utf-8") as f:
            json.dump(lock, f, indent=2, ensure_ascii=False, sort_keys=True)
            f.write("\n")
        write_register(lock)
    if failed:
        print(f"\n{len(failed)} slot(s) mislukt: {', '.join(failed)}. De rest is gedownload; draai opnieuw om het nog eens te proberen.")
        return 2
    return 0


MANIFEST_DATA = {}

if __name__ == "__main__":
    sys.exit(main())
