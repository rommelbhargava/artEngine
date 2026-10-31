import copy
import json
from pathlib import Path
import tempfile
import unittest

from scene_pack import extract_object, pack, repair_invalid_tangents
import struct


def sample():
    return {'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0, 1]}],
            'nodes': [{'name': 'chair', 'mesh': 0, 'translation': [1, 2, 3]},
                      {'name': 'other', 'mesh': 1, 'translation': [-2, 0, 0]}],
            'meshes': [{'primitives': [{'attributes': {'POSITION': 0}, 'material': 0}]},
                       {'primitives': [{'attributes': {'POSITION': 1}, 'material': 1}]}],
            'accessors': [{'bufferView': 0}, {'bufferView': 1}],
            'bufferViews': [{'buffer': 0}, {'buffer': 0}],
            'buffers': [{'uri': 'object.bin', 'byteLength': 4}],
            'materials': [{'pbrMetallicRoughness': {'baseColorTexture': {'index': 0}}},
                          {'normalTexture': {'index': 1}}],
            'textures': [{'source': 0}, {'source': 1}],
            'images': [{'uri': 'color.png'}, {'uri': 'normal.png'}]}


class SceneTests(unittest.TestCase):
    def test_lights_reindexed_across_batches(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            batches = []
            for name in ('a', 'b'):
                folder = root / 'batches' / name
                folder.mkdir(parents=True)
                doc = {'asset': {'version': '2.0'}, 'scene': 0,
                       'scenes': [{'nodes': [0]}], 'nodes': [{'extensions': {'KHR_lights_punctual': {'light': 0}}}],
                       'extensionsUsed': ['KHR_lights_punctual'],
                       'extensions': {'KHR_lights_punctual': {'lights': [{'type': 'point'}]}}}
                (folder / 'object.gltf').write_text(json.dumps(doc))
                batches.append({'folder': name})
            combined, objects = pack(root, batches, 'lights')
            self.assertEqual(combined['nodes'][1]['extensions']['KHR_lights_punctual']['light'], 1)
            self.assertEqual(len(combined['extensions']['KHR_lights_punctual']['lights']), 2)
            second = json.loads((root / objects[1]['file']).read_text())
            self.assertEqual(second['nodes'][0]['extensions']['KHR_lights_punctual']['light'], 1)

    def test_invalid_source_tangents_removed_without_geometry_loss(self):
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            (folder / 'object.bin').write_bytes(struct.pack('<8f', 1, 0, 0, 1, 0, 0, 0, 1))
            doc = {'buffers': [{'uri': 'object.bin'}],
                   'bufferViews': [{'buffer': 0}],
                   'accessors': [{'componentType': 5126, 'type': 'VEC4', 'count': 2, 'bufferView': 0}],
                   'meshes': [{'name': 'ground', 'primitives': [{'attributes': {'TANGENT': 0, 'POSITION': 5}}]}]}
            repairs = repair_invalid_tangents(doc, folder)
            self.assertEqual(len(repairs), 1)
            self.assertEqual(doc['meshes'][0]['primitives'][0]['attributes'], {'POSITION': 5})

    def test_extract_keeps_only_object_geometry_materials_textures(self):
        doc = sample()
        result = extract_object(doc, 1)
        self.assertEqual(len(result['nodes']), 1)
        self.assertEqual(result['nodes'][0]['translation'], [-2, 0, 0])
        self.assertEqual(result['nodes'][0]['mesh'], 0)
        self.assertEqual(result['meshes'][0]['primitives'][0]['attributes']['POSITION'], 0)
        self.assertEqual(result['materials'][0]['normalTexture']['index'], 0)
        self.assertEqual(result['images'], [{'uri': 'normal.png'}])
        self.assertEqual(doc, sample())

    def test_merge_reindexes_every_resource_and_deduplicates_payloads(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            batches = []
            for name in ('a', 'b'):
                folder = root / 'batches' / name
                folder.mkdir(parents=True)
                (folder / 'object.gltf').write_text(json.dumps(sample()))
                (folder / 'object.bin').write_bytes(b'mesh')
                (folder / 'color.png').write_bytes(b'color')
                (folder / 'normal.png').write_bytes(b'normal')
                batches.append({'folder': name})
            doc, objects = pack(root, batches, 'level')
            self.assertEqual(doc['scenes'][0]['nodes'], [0, 1, 2, 3])
            self.assertEqual(doc['nodes'][3]['mesh'], 3)
            self.assertEqual(doc['meshes'][3]['primitives'][0]['material'], 3)
            self.assertEqual(doc['materials'][3]['normalTexture']['index'], 3)
            self.assertEqual(doc['textures'][3]['source'], 3)
            self.assertEqual(len(list((root / 'textures').iterdir())), 2)
            self.assertEqual(len(list((root / 'meshes').iterdir())), 1)
            self.assertEqual(len(objects), 4)
            object_doc = json.loads((root / objects[3]['file']).read_text())
            self.assertEqual(len(object_doc['meshes']), 1)
            self.assertTrue(object_doc['images'][0]['uri'].startswith('../textures/'))

    def test_hierarchy_skin_animation_preserved(self):
        doc = sample()
        doc['nodes'][0]['children'] = [2]
        doc['nodes'].append({'name': 'bone'})
        doc['nodes'][0]['skin'] = 0
        doc['skins'] = [{'joints': [2], 'inverseBindMatrices': 1}]
        doc['animations'] = [{'samplers': [{'input': 0, 'output': 1}],
                              'channels': [{'sampler': 0, 'target': {'node': 2, 'path': 'translation'}}]}]
        result = extract_object(doc, 0)
        self.assertEqual(result['skins'][0]['joints'], [1])
        self.assertEqual(result['animations'][0]['channels'][0]['target']['node'], 1)
        self.assertEqual(result['nodes'][0]['children'], [1])


if __name__ == '__main__':
    unittest.main()
