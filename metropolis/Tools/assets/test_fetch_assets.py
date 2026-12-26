#!/usr/bin/env python3
"""Tests fetch_assets.py against a local imitation of the Poly Haven and ambientCG APIs.

What this proves: resolving, downloading, md5/size checks, the lock file, the generated licence
register, --verify, refusal of unsafe zip paths, and clear messages for unreachable hosts.
What it does not prove: that the real providers still answer in this layout (that needs a run
on a machine that can reach them).   Run: python3 Tools/assets/test_fetch_assets.py
"""
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
import zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
IMG = b"\x89PNG fake texture" * 50
GLTF = b'{"asset":{"version":"2.0"}}'
BIN = b"\x00\x01" * 100


def md5(d):
    return hashlib.md5(d).hexdigest()


def zip_of(entries):
    z = io.BytesIO()
    with zipfile.ZipFile(z, "w") as f:
        for name, data in entries.items():
            f.writestr(name, data)
    return z.getvalue()


class Api(BaseHTTPRequestHandler):
    base = ""

    def log_message(self, *a):
        pass

    def send(self, data, ctype="application/json"):
        if not isinstance(data, bytes):
            data = json.dumps(data).encode()
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        p = u.path
        b = Api.base
        if p == "/ph/assets":
            return self.send({"textures": {"asphalt_02": {"download_count": 900}, "asphalt_01": {"download_count": 100},
                                           "plaster_03": {"download_count": 50}, "brick_04": {"download_count": 40},
                                           "roof_05": {"download_count": 30}, "wood_06": {"download_count": 20}},
                              "models": {"sofa_03": {"download_count": 5}, "table_01": {"download_count": 4},
                                         "shelf_02": {"download_count": 3}, "plant_07": {"download_count": 2}},
                              "hdris": {"sky_01": {"download_count": 5}}}[q["type"][0]])
        if p.startswith("/ph/info/"):
            return self.send({"name": p.split("/")[-1], "authors": {"Test Author": "All"}})
        if p.startswith("/ph/files/"):
            a = p.split("/")[-1]
            f = {m: {"2k": {"jpg": {"url": f"{b}/dl/{a}_{m}.jpg", "md5": md5(IMG), "size": len(IMG)}}} for m in ["Diffuse", "nor_gl", "Rough"]}
            f["gltf"] = {"2k": {"gltf": {"url": f"{b}/dl/{a}.gltf", "md5": md5(GLTF), "size": len(GLTF),
                                         "include": {"textures/a.jpg": {"url": f"{b}/dl/a.jpg", "md5": md5(IMG), "size": len(IMG)},
                                                     f"{a}.bin": {"url": f"{b}/dl/a.bin", "md5": md5(BIN), "size": len(BIN)}}}}}
            f["hdri"] = {"2k": {"hdr": {"url": f"{b}/dl/{a}.hdr", "md5": md5(IMG), "size": len(IMG)}}}
            if a == "brokenmd5":
                f["Diffuse"]["2k"]["jpg"]["md5"] = "0" * 32
            return self.send(f)
        if p == "/acg/full_json":
            ids = q.get("id") or ["Concrete034", "Tiles101", "Ground054", "Grass001", "Metal032"]
            return self.send({"foundAssets": [{"assetId": i, "displayName": i, "downloadFolders": {"default": {"downloadFiletypeCategories": {"zip": {"downloads": [
                {"attribute": "2K-JPG", "fullDownloadPath": f"{b}/dl/{'evil' if i == 'Evil' else 'pack'}.zip"}]}}}}} for i in ids]})
        if p == "/dl/pack.zip":
            return self.send(zip_of({"Color.jpg": IMG, "NormalGL.jpg": IMG}), "application/zip")
        if p == "/dl/evil.zip":
            return self.send(zip_of({"../../escape.txt": b"x"}), "application/zip")
        if p.startswith("/dl/"):
            return self.send(GLTF if p.endswith(".gltf") else BIN if p.endswith(".bin") else IMG)
        self.send_response(404)
        self.end_headers()


class FetchAssetsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = ThreadingHTTPServer(("127.0.0.1", 0), Api)
        Api.base = "http://127.0.0.1:%d" % cls.server.server_address[1]
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()

    def setUp(self):
        self.proj = tempfile.mkdtemp()
        os.makedirs(os.path.join(self.proj, "Tools", "assets"))
        os.makedirs(os.path.join(self.proj, "Docs"))
        for f in ("fetch_assets.py", "asset_manifest.json"):
            shutil.copy(os.path.join(HERE, f), os.path.join(self.proj, "Tools", "assets", f))

    def tearDown(self):
        shutil.rmtree(self.proj, ignore_errors=True)

    def run_fetch(self, *args, api=None):
        env = dict(os.environ, GENESIS_POLYHAVEN_API=(api or Api.base) + "/ph", GENESIS_AMBIENTCG_API=(api or Api.base) + "/acg",
                   NO_PROXY="127.0.0.1", no_proxy="127.0.0.1")
        return subprocess.run([sys.executable, "-I", os.path.join(self.proj, "Tools", "assets", "fetch_assets.py"), *args],
                              env=env, capture_output=True, text=True, timeout=120)

    def lock(self):
        with open(os.path.join(self.proj, "Docs", "assets-lock.json"), encoding="utf-8") as f:
            return json.load(f)

    def test_full_run_downloads_locks_and_registers(self):
        r = self.run_fetch()
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        lock = self.lock()["assets"]
        with open(os.path.join(HERE, "asset_manifest.json"), encoding="utf-8") as f:
            slots = [s["slot"] for s in json.load(f)["slots"]]
        self.assertEqual(sorted(lock), sorted(slots))
        self.assertTrue(all(e["licence"] == "CC0-1.0" for e in lock.values()))
        ids = [e["id"] for e in lock.values()]
        self.assertEqual(len(ids), len(set(ids)), "each slot gets its own asset while the provider offers enough")
        sofa = lock["furniture_sofa"]
        self.assertEqual(sorted(f["path"] for f in sofa["files"]), sorted(["sofa_03.gltf", "sofa_03.bin", "textures/a.jpg"]))
        for e in lock.values():
            for f in e["files"]:
                self.assertTrue(f["sha256"] and f["size"] > 0)
        register = open(os.path.join(self.proj, "Docs", "02b-gedownloade-assets.md"), encoding="utf-8").read()
        self.assertIn("| furniture_sofa | sofa_03 (`sofa_03`) | https://polyhaven.com/a/sofa_03 | Test Author | CC0-1.0 | 3 |", register)
        # verify succeeds, then detects tampering and a missing file
        self.assertEqual(self.run_fetch("--verify").returncode, 0)
        road = os.path.join(self.proj, "AssetSource", "Textures", "Road", "road_asphalt", lock["road_asphalt"]["files"][0]["path"])
        with open(road, "ab") as f:
            f.write(b"x")
        os.remove(os.path.join(self.proj, "AssetSource", "Models", "Furniture", "furniture_sofa", "sofa_03.bin"))
        r = self.run_fetch("--verify")
        self.assertEqual(r.returncode, 1)
        self.assertIn("GEWIJZIGD  road_asphalt", r.stdout)
        self.assertIn("ONTBREEKT  furniture_sofa: sofa_03.bin", r.stdout)

    def test_lock_pins_the_asset(self):
        self.assertEqual(self.run_fetch("--only", "road_asphalt").returncode, 0)
        first = self.lock()["assets"]["road_asphalt"]["id"]
        self.assertEqual(self.run_fetch("--only", "road_asphalt").returncode, 0)
        self.assertEqual(self.lock()["assets"]["road_asphalt"]["id"], first)

    def test_dry_run_writes_nothing(self):
        r = self.run_fetch("--dry-run", "--only", "road_asphalt,facade_concrete")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("GEVONDEN  road_asphalt", r.stdout)
        self.assertFalse(os.path.exists(os.path.join(self.proj, "Docs", "assets-lock.json")))
        self.assertFalse(os.path.exists(os.path.join(self.proj, "AssetSource")))

    def test_bad_checksum_and_unsafe_zip_are_refused(self):
        with open(os.path.join(self.proj, "Docs", "assets-lock.json"), "w") as f:
            json.dump({"assets": {"road_asphalt": {"id": "brokenmd5"}, "beach_sand": {"id": "Evil"}}}, f)
        r = self.run_fetch("--only", "road_asphalt,beach_sand")
        self.assertEqual(r.returncode, 2)
        self.assertIn("md5 klopt niet", r.stdout)
        self.assertIn("onveilig pad in download: ../../escape.txt", r.stdout)
        self.assertFalse(os.path.exists(os.path.join(self.proj, "escape.txt")))
        self.assertFalse(os.path.exists(os.path.join(self.proj, "AssetSource", "escape.txt")))

    def test_unreachable_host_gives_a_clear_message(self):
        r = self.run_fetch("--only", "park_grass", api="http://127.0.0.1:9")
        self.assertEqual(r.returncode, 2)
        self.assertIn("niet bereikbaar", r.stdout)
        self.assertIn("internetverbinding", r.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
