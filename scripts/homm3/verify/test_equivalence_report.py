"""docs/matching/equivalence.md: counts per image, differences listed first."""
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from homm3.verify import equivalence as eq

BASELINE = ("# header\n"
            "u\tf\t99.0\t99.0\t99.0\t0x10\ttokens1:a\n"
            "u\tg\t98.0\t98.0\t98.0\t0x20\ttokens1:b\n"
            "u\th\t97.0\t97.0\t97.0\t0x30\ttokens1:c\n"
            "u\tx\t100.0\t100.0\t100.0\t0x40\ttokens1:d\n"
            "v\tm\t90.0\t90.0\t90.0\t0x50\ttokens1:e\n")


def row(fn, verdict, where='-', detail='-', leads='-'):
    return {'image': 'game', 'unit': 'u', 'function': fn, 'rva': '0x0', 'max': '99.0',
            'verdict': verdict, 'rewrites': 'register renaming', 'where': where,
            'detail': detail, 'leads': leads}


class Report(unittest.TestCase):
    def test_counts_and_sections(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config').mkdir()
            (root / 'config/match_baseline.tsv').write_text(BASELINE)
            rows = {('game', 'u', 'f'): row('f', 'equivalent'),
                    ('game', 'u', 'g'): row('g', 'different', 'ours 0x4',
                                            '[different-constant] st: constant 0x8 vs retail 0x4'),
                    ('game', 'u', 'h'): row('h', 'unknown', 'ours 0x9', '[value] x',
                                            'calls: ours a x1 | retail b x1')}
            with mock.patch.object(eq.common, 'HOMM3_DIR', root):
                cur = {'game': {('u', 'f'): 99.5, ('u', 'g'): 98.0, ('u', 'h'): 97.0,
                                ('u', 'x'): 99.9}}
                text = eq.render_report(rows, ['game'], cur,
                                        {('game', 'u', 'g'): 'real: a retyped field'})
        # x is banked exact but dips now: listed, counted as MAX 100, no verdict
        self.assertIn('| game | 5 | 1 | 1 | 1 | 1 | 2 |', text)
        diffs = text[text.index('## Behaviour differences'):text.index('## Not proven')]
        self.assertIn('game u `g`', diffs)
        self.assertIn('constant 0x8 vs retail 0x4', diffs)
        self.assertIn('Review: real: a retyped field', diffs)
        leads = text[text.index('## Not proven'):text.index('## game')]
        self.assertIn('calls: ours a x1 | retail b x1'.replace('|', '\\|'), leads)
        table = text[text.index('## game'):]
        self.assertIn('| v | `m` | 0x50 | 90.00 | - | no verdict |', table)
        self.assertIn('| u | `x` | 0x40 | 100.00 | 99.90 | no verdict |', table)

    def test_survey_section_ranks_functions(self):
        from homm3.equiv.findings import Finding, Survey
        from homm3.equiv.prove import Verdict
        from homm3.verify import differences
        weak = Survey('surveyed', [Finding('extra-call', 'unpaired', 4, None, 'ours calls f')])
        strong = Survey('surveyed', [Finding('negated-test', 'aligned', 8, 9, 'condition x')])
        results = [('game', 'u', 'g', '0x20', 98.0, 98.0, Verdict('unknown'), weak),
                   ('game', 'u', 'h', '0x30', 97.0, None, Verdict('unknown'), strong)]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'd.tsv'
            rows = []
            results.sort(key=lambda r: -r[7].score)
            for rank, (image, unit, fn, rva, mx, cur, v, sv) in enumerate(results, 1):
                for f in sv.findings:
                    rows.append({'rank': rank, 'image': image, 'unit': unit, 'function': fn,
                                 'rva': rva, 'max': f"{mx:.2f}", 'cur': '-',
                                 'verdict': v.verdict, 'score': f"{sv.score:.2f}",
                                 'class': f.cls, 'confidence': f.conf, 'weight': '1',
                                 'ours_off': hex(f.boff), 'retail_va': '-', 'detail': f.detail,
                                 'ours_context': '-', 'retail_context': '-',
                                 'dreamcast': 'ai_player.cpp:1..9'})
            differences.write(rows, results, {'game': {}}, path)
            back = differences.read(path)
        self.assertEqual([r['function'] for r in back], ['h', 'g'])
        lines = eq._differences_section(back, lambda fn: fn)
        text = '\n'.join(lines)
        self.assertLess(text.index('`h`'), text.index('`g`'))
        self.assertIn('`negated-test` aligned at ours 0x8', text)
        self.assertIn('DC ai_player.cpp:1..9', text)

    def test_exact_now_is_not_listed(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config').mkdir()
            (root / 'config/match_baseline.tsv').write_text(BASELINE)
            with mock.patch.object(eq.common, 'HOMM3_DIR', root):
                text = eq.render_report({}, ['game'], {'game': {('u', 'f'): 100.0}})
        self.assertNotIn('`f`', text)


if __name__ == '__main__':
    unittest.main()
