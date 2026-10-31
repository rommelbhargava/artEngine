import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import export_usda


class LauncherTests(unittest.TestCase):
    def test_picker_reprompts_for_invalid_numbers(self):
        answers = iter(['wrong', '0', '3', '2'])
        self.assertEqual(export_usda.choose_level(['/Game/Z', '/Game/A'], input_fn=lambda _: next(answers)), '/Game/Z')

    def test_picker_cancel(self):
        with self.assertRaises(KeyboardInterrupt):
            export_usda.choose_level(['/Game/A'], input_fn=lambda _: 'q')

    def test_unique_short_name_and_ambiguous_name(self):
        self.assertEqual(export_usda.choose_level(['/Game/Maps/Main'], 'Main'), '/Game/Maps/Main')
        with self.assertRaises(ValueError):
            export_usda.choose_level(['/Game/A/Main', '/Game/B/Main'], 'Main')

    def test_engine_override_accepts_root(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            exe = root / 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
            exe.parent.mkdir(parents=True)
            exe.touch()
            self.assertEqual(export_usda.find_editor(root / 'Project.uproject', root), exe)

    def test_worker_passes_spaces_as_single_argument_and_checks_result(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            captured = {}

            class FakeProcess:
                def __init__(self, command, **kwargs):
                    captured.update(command=command, **kwargs)
                    request = json.loads(Path(kwargs['env']['UNREAL_USDA_REQUEST']).read_text())
                    Path(request['result']).write_text(json.dumps({'ok': True, 'levels': ['/Game/Main']}))

                def wait(self, timeout=None):
                    return 0

            with patch('export_usda.subprocess.Popen', FakeProcess):
                result = export_usda.run_worker(Path('Engine With Spaces/UnrealEditor-Cmd.exe'),
                                               Path('Project With Spaces/Test.uproject'),
                                               {'action': 'discover'}, root, ['USDImporter'])
            self.assertEqual(result['levels'], ['/Game/Main'])
            self.assertEqual(captured['command'][1], str(Path('Project With Spaces/Test.uproject')))
            self.assertIn('-EnablePlugins=USDImporter', captured['command'])
            self.assertNotIn('shell', captured)

    def test_worker_failure_does_not_report_success(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)

            class FailedProcess:
                def __init__(self, *args, **kwargs):
                    pass

                def wait(self, timeout=None):
                    return 3

            with patch('export_usda.subprocess.Popen', FailedProcess):
                with self.assertRaisesRegex(RuntimeError, 'without a result'):
                    export_usda.run_worker(Path('Editor.exe'), Path('Project.uproject'),
                                          {'action': 'discover'}, root, [])

    def test_lod_range_rejected_before_launch(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory) / 'Test.uproject'
            project.write_text('{}')
            with self.assertRaisesRegex(ValueError, 'LOD indices'):
                export_usda.main(['--uproject', str(project), '--lod-min', '3', '--lod-max', '1'])


if __name__ == '__main__':
    unittest.main()
