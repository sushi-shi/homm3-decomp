"""Replay request and comparison contracts."""
import unittest

from .cases import validate_case
from .corpus import replay, verdict


class CorpusTests(unittest.TestCase):
    def setUp(self):
        self.case = validate_case(dict(name='fixture', seed=123, stackWord=0xffffffff, heapByte=91))
        # A stored native reference as the capture side records it.
        self.native = dict(status='generated', code=0, rng=42, request='effective-request',
                           size=5, sha256='retail', x87=[639, 639])

    def test_native_crash_never_becomes_a_success(self):
        native = dict(status='crash', address='0x1234')
        self.assertEqual(verdict(self.case, native, None, 'retail'), 'native-fault')

    def test_replay_records_mode_and_memory_inputs(self):
        self.assertIn('behavior retail 4294967295 91 1 -1 none seats', replay(self.case, 'retail'))
        self.assertIn('behavior hotfix seats', replay(self.case, 'hotfix'))
        self.assertNotEqual(replay(self.case, 'retail'), replay(dict(self.case, seed=124), 'retail'))
        with self.assertRaises(ValueError):
            replay(dict(self.case, heapByte=None), 'retail')

    def test_positive_and_mutation_controls(self):
        native = self.native
        rust = dict(native, status='ok')
        self.assertEqual(verdict(self.case, native, rust, 'retail'), 'equal')
        for field in ('rng', 'size', 'request', 'sha256'):
            changed = dict(rust, **{field: 'different'})
            self.assertEqual(verdict(self.case, native, changed, 'retail'), 'mismatch')

    def test_rejection_requires_matching_state_and_specific_fault(self):
        native = dict(self.native, status='rejected', code=3)
        rust = dict(status='error', stage='Towns', rng=native['rng'], request=native['request'],
                    message='hotfix requires owned starting towns for all requested players')
        self.assertEqual(verdict(self.case, native, rust, 'hotfix'), 'matching-rejection')
        self.assertEqual(verdict(self.case, native, dict(rust, rng=43), 'hotfix'), 'mismatch')
        self.assertEqual(verdict(self.case, native, dict(rust, message='other'), 'hotfix'), 'mismatch')

    def test_only_documented_coast_fault_is_separate_from_mismatches(self):
        native = self.native
        rust = dict(status='error', stage='Rivers', message='placement accesses missing cell '
                    'WorldPosition { point: Point { x: 36, y: 35 }, level: Surface }')
        self.assertEqual(verdict(self.case, native, rust, 'retail'), 'typed-coast-one-past')
        self.assertEqual(verdict(self.case, native, rust, 'hotfix'), 'mismatch')
        rust['message'] = rust['message'].replace('x: 36', 'x: 37')
        self.assertEqual(verdict(self.case, native, rust, 'retail'), 'mismatch')


if __name__ == '__main__':
    unittest.main()
