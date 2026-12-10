"""Verify authored data and import inputs without needing Unreal installed."""
import hashlib
import itertools
import json
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import wave

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Tools"))
from BuildNightfall import ART, digest, editor_tests, verify_art


class BuildInputDigestTest(unittest.TestCase):
    def test_sha256_matches_for_empty_and_multichunk_binary_inputs(self):
        with TemporaryDirectory() as folder:
            path = Path(folder) / "mesh.fbx"
            for payload in (b"", bytes(range(256)) * 8193):
                with self.subTest(size=len(payload)):
                    path.write_bytes(payload)
                    self.assertEqual(digest(path), hashlib.sha256(payload).hexdigest())


class UnrealAutomationReportTest(unittest.TestCase):
    def test_accepts_both_encodings_without_accepting_failed_or_incomplete_runs(self):
        for encoding in ("utf-8", "utf-8-sig"):
            for counts in (
                {"succeeded": 2, "failed": 0, "notRun": 0},
                {"succeeded": 2, "failed": 1, "notRun": 0},
                {"succeeded": 2, "failed": 0, "notRun": 1},
                {"succeeded": 1, "failed": 0, "notRun": 0},
            ):
                with self.subTest(encoding=encoding, counts=counts), TemporaryDirectory() as folder:
                    root = Path(folder)

                    def write_report(*args):
                        index = root / "Saved" / "Automation" / "index.json"
                        index.parent.mkdir(parents=True)
                        index.write_text(json.dumps(counts), encoding=encoding)

                    with patch("BuildNightfall.ROOT", root), patch("BuildNightfall.editor_path"), \
                            patch("BuildNightfall.run", side_effect=write_report):
                        if counts == {"succeeded": 2, "failed": 0, "notRun": 0}:
                            editor_tests(root)
                        else:
                            with self.assertRaisesRegex(RuntimeError, "did not pass"):
                                editor_tests(root)


class NativeProjectTest(unittest.TestCase):
    def setUp(self):
        self.data = json.loads((ROOT / "Content/Data/Blackwater.json").read_text(encoding="utf-8"))
        self.chunks = json.loads((ROOT / "Content/Data/BlackwaterChunks.json").read_text(encoding="utf-8"))
        self.preview = json.loads((ROOT / "Content/Data/BlackwaterPreview.json").read_text(encoding="utf-8"))

    def test_autonomous_preview_respects_shared_placement_limit(self):
        live_source = (ROOT / "Tools/LiveBlackwater.py").read_text(encoding="utf-8")
        autonomous_source = (ROOT / "Tools/AutonomousNightfall.py").read_text(encoding="utf-8")
        self.assertEqual(self.preview["schema"], 1)
        self.assertLessEqual(len(self.preview["placements"]), 192)
        self.assertIn("MAX_DETAIL = 192", live_source)
        self.assertIn("MAX_DETAIL = 192", autonomous_source)

    def test_three_linked_districts_and_unique_landmarks(self):
        self.assertEqual(self.data["schema"], 1)
        self.assertEqual(self.data["units"], "cm")
        regions = self.data["districts"]
        starts = [region["startsAt"] for region in regions]
        self.assertEqual(starts, sorted(set(starts)))
        sites = self.data["sites"]
        self.assertEqual([site["id"] for site in sites], ["triage", "pump", "relay"])
        half_x, half_y = (coordinate / 2 for coordinate in self.data["bounds"])
        self.assertEqual(starts[0], -half_x)
        self.assertEqual(len({site["id"] for site in sites + self.data["caches"] + [self.data["extraction"]]}), 6)

        points = [self.data["spawn"], self.data["extraction"]["location"]]
        points.extend(item["location"] for item in sites + self.data["caches"] + self.data["patrols"])
        self.assertTrue(all(abs(x) < half_x and abs(y) < half_y and z >= 0 for x,y,z in points))
        self.assertEqual({sum(site["location"][0] >= start for start in starts) for site in sites}, {1,2,3})
        for a,b in itertools.combinations(sites, 2):
            distance = sum((x-y)**2 for x,y in zip(a["location"], b["location"]))
            self.assertGreater(distance, (a["range"] + b["range"])**2)

    def test_chunk_manifest_has_exclusive_complete_content_ownership(self):
        manifest = self.chunks
        self.assertEqual(manifest["schema"], 3)
        self.assertEqual(manifest["districtId"], self.data["id"])
        self.assertEqual(manifest["mapId"], self.data["id"])
        self.assertEqual(manifest["units"], self.data["units"])
        self.assertEqual(manifest["streamingStatus"], "runtime-activated")
        self.assertEqual(manifest["activation"], {"preloadDistance": 1800})
        package_rules = manifest["packageRules"]
        self.assertEqual(package_rules["baseRoot"], "/Game/Nightfall/Maps/Chunks/")
        self.assertEqual(package_rules["dlcRoot"], "/Game/Nightfall/DLC/Blackwater/Maps/Chunks/")
        maps = {entry["id"]: entry for entry in manifest["maps"]}
        self.assertIn(self.data["id"], maps)
        self.assertEqual(maps[self.data["id"]]["name"], "Blackwater Signal")
        self.assertEqual(maps[self.data["id"]]["levelPackage"], "/Game/Nightfall/Maps/Blackwater")
        self.assertEqual(maps[self.data["id"]]["dlcId"], "")
        dlcs = {entry["id"]: entry for entry in manifest["dlcs"]}
        self.assertIn("blackwater-aftershock", dlcs)
        self.assertIn(self.data["id"], dlcs["blackwater-aftershock"]["mapIds"])
        self.assertTrue(dlcs["blackwater-aftershock"]["packageRoot"].startswith(package_rules["dlcRoot"]))
        self.assertTrue(dlcs["blackwater-aftershock"]["packageRoot"].endswith("/"))
        self.assertTrue(dlcs["blackwater-aftershock"]["mapPackageRoot"].startswith("/Game/Nightfall/DLC/"))
        self.assertTrue(dlcs["blackwater-aftershock"]["mapPackageRoot"].endswith("/"))
        self.assertTrue(manifest["persistentOwners"])
        chunks = manifest["chunks"]
        self.assertEqual(len(chunks), len(self.data["districts"]))
        half_x = self.data["bounds"][0] / 2
        self.assertEqual(chunks[0]["startsAt"], -half_x)
        self.assertEqual(chunks[-1]["endsAt"], half_x)

        owned_sites, owned_caches, owned_extractions, owned_patrols, packages = set(), set(), set(), set(), set()
        for index, chunk in enumerate(chunks):
            self.assertEqual(chunk["startsAt"], self.data["districts"][index]["startsAt"])
            self.assertLess(chunk["startsAt"], chunk["endsAt"])
            if index:
                self.assertEqual(chunks[index - 1]["endsAt"], chunk["startsAt"])
            self.assertTrue(chunk["id"] and chunk["name"])
            self.assertEqual(chunk["mapId"], self.data["id"])
            dlc_id = chunk["dlcId"]
            if dlc_id:
                self.assertIn(dlc_id, dlcs)
                self.assertIn(chunk["mapId"], dlcs[dlc_id]["mapIds"])
                package_root = dlcs[dlc_id]["packageRoot"]
            else:
                package_root = package_rules["baseRoot"]
            self.assertTrue(chunk["levelPackage"].startswith(package_root))
            self.assertGreater(len(chunk["levelPackage"]), len(package_root))
            self.assertNotIn("..", chunk["levelPackage"])
            self.assertNotIn("\\", chunk["levelPackage"])
            self.assertNotIn(chunk["id"], {entry["id"] for entry in chunks[:index]})
            self.assertNotIn(chunk["levelPackage"], packages)
            packages.add(chunk["levelPackage"])

            def assert_owned(items, ownership, entity_id, x):
                self.assertIn(entity_id, items)
                self.assertGreaterEqual(x, chunk["startsAt"])
                self.assertLess(x, chunk["endsAt"])
                self.assertNotIn(entity_id, ownership)
                ownership.add(entity_id)

            for site_id in chunk["siteIds"]:
                site = next(site for site in self.data["sites"] if site["id"] == site_id)
                assert_owned({site["id"] for site in self.data["sites"]}, owned_sites,
                             site_id, site["location"][0])
            for cache_id in chunk["cacheIds"]:
                cache = next(cache for cache in self.data["caches"] if cache["id"] == cache_id)
                assert_owned({cache["id"] for cache in self.data["caches"]}, owned_caches,
                             cache_id, cache["location"][0])
            for extraction_id in chunk["extractionIds"]:
                extraction = self.data["extraction"]
                self.assertEqual(extraction_id, extraction["id"])
                self.assertGreaterEqual(extraction["location"][0], chunk["startsAt"])
                self.assertLess(extraction["location"][0], chunk["endsAt"])
                self.assertNotIn(extraction_id, owned_extractions)
                owned_extractions.add(extraction_id)
            for patrol_index in chunk["patrolIndices"]:
                self.assertLess(patrol_index, len(self.data["patrols"]))
                patrol = self.data["patrols"][patrol_index]
                self.assertGreaterEqual(patrol["location"][0], chunk["startsAt"])
                self.assertLess(patrol["location"][0], chunk["endsAt"])
                self.assertNotIn(patrol_index, owned_patrols)
                owned_patrols.add(patrol_index)

        self.assertEqual(owned_sites, {site["id"] for site in self.data["sites"]})
        self.assertEqual(owned_caches, {cache["id"] for cache in self.data["caches"]})
        self.assertEqual(owned_extractions, {self.data["extraction"]["id"]})
        self.assertEqual(owned_patrols, set(range(len(self.data["patrols"]))))
        self.assertEqual(len(maps), len(manifest["maps"]))
        self.assertEqual(len(dlcs), len(manifest["dlcs"]))

    def test_expandable_province_manifest_tracks_bounds_biomes_spawns_and_availability(self):
        manifest = self.chunks
        maps = {entry["id"] for entry in manifest["maps"]}
        dlcs = {entry["id"] for entry in manifest["dlcs"]}
        provinces = manifest["provinces"]
        self.assertEqual(len(provinces), len(maps))
        self.assertEqual({province["mapId"] for province in provinces}, maps)
        self.assertEqual(len({province["id"] for province in provinces}), len(provinces))

        for province in provinces:
            boundary = province["boundary"]
            minimum, maximum = boundary["min"], boundary["max"]
            self.assertEqual(len(minimum), 2)
            self.assertEqual(len(maximum), 2)
            self.assertTrue(all(low < high for low, high in zip(minimum, maximum)))
            self.assertIsInstance(province["availability"]["initiallyAvailable"], bool)
            self.assertTrue(set(province["availability"]["requiredDlcIds"]).issubset(dlcs))
            self.assertTrue(province["biomes"])
            biome_ids = [biome["id"] for biome in province["biomes"]]
            self.assertEqual(len(biome_ids), len(set(biome_ids)))
            for biome in province["biomes"]:
                self.assertTrue(biome["name"] and biome["type"] and biome["tags"])
                self.assertTrue(all(tag for tag in biome["tags"]))
                bmin, bmax = biome["boundary"]["min"], biome["boundary"]["max"]
                self.assertTrue(all(low <= b_low < b_high <= high for low, b_low, b_high, high
                                    in zip(minimum, bmin, bmax, maximum)))
            self.assertTrue(province["spawnClusters"])
            cluster_ids = [cluster["id"] for cluster in province["spawnClusters"]]
            self.assertEqual(len(cluster_ids), len(set(cluster_ids)))
            for cluster in province["spawnClusters"]:
                self.assertGreater(cluster["radius"], 0)
                self.assertTrue(cluster["spawns"])
                self.assertTrue(set(cluster["availability"]["requiredDlcIds"]).issubset(dlcs))
                for x, y, z in cluster["spawns"]:
                    self.assertTrue(minimum[0] <= x < maximum[0])
                    self.assertTrue(minimum[1] <= y < maximum[1])
                    self.assertGreaterEqual(z, 0)

        blackwater = next(item for item in provinces if item["mapId"] == self.data["id"])
        self.assertEqual(blackwater["boundary"], {"min": [-13500, -7300], "max": [13500, 7300]})
        self.assertEqual([biome["id"] for biome in blackwater["biomes"]],
                         ["quarantine-urban", "floodworks-industrial", "railway-yard"])
        optional_spawn = next(cluster for cluster in blackwater["spawnClusters"]
                              if cluster["id"] == "aftershock-overlook")
        self.assertEqual(optional_spawn["availability"]["requiredDlcIds"], ["blackwater-aftershock"])

    def test_project_cooks_map_and_district_data(self):
        project = json.loads((ROOT / "ProjectNightfall.uproject").read_text(encoding="utf-8"))
        self.assertEqual(project["EngineAssociation"], "5.8")
        self.assertEqual(project["Modules"], [{"Name":"NightfallNative","Type":"Runtime","LoadingPhase":"Default"}])
        self.assertIn("EnhancedInput", [plugin["Name"] for plugin in project["Plugins"] if plugin["Enabled"]])
        dlss = next(plugin for plugin in project["Plugins"] if plugin["Name"] == "DLSS")
        self.assertTrue(dlss["Optional"])
        self.assertEqual(dlss["PlatformAllowList"], ["Win64"])
        engine = (ROOT / "Config/DefaultEngine.ini").read_text(encoding="utf-8")
        packaging = (ROOT / "Config/DefaultGame.ini").read_text(encoding="utf-8")
        self.assertIn("GameDefaultMap=/Game/Nightfall/Maps/Blackwater", engine)
        self.assertIn('MapsToCook=(FilePath="/Game/Nightfall/Maps/Blackwater")', packaging)
        self.assertIn('DirectoriesToAlwaysStageAsUFS=(Path="Data")', packaging)


@unittest.skipUnless((ART / "manifest.json").exists(), "Art inputs are generated separately.")
class NativeArtTest(unittest.TestCase):
    def test_art_pack_has_valid_hashes_and_import_headers(self):
        self.assertEqual(verify_art(ART), 34)
        for model in ART.glob("*.fbx"):
            with model.open("rb") as file:
                self.assertTrue(file.read(27).startswith(b"Kaydara FBX Binary"))
        for image in ART.glob("*.png"):
            with image.open("rb") as file:
                header = file.read(24)
            self.assertEqual(header[:8], b"\x89PNG\r\n\x1a\n")
            self.assertGreaterEqual(min(struct.unpack(">II", header[16:24])), 512)
        with wave.open(str(ART / "Pulse.wav"), "rb") as audio:
            self.assertEqual(audio.getframerate(), 48000)
            self.assertEqual(audio.getnchannels(), 1)
            self.assertGreater(audio.getnframes(), 10000)


if __name__ == "__main__":
    unittest.main()
