import unittest

import review


class ReviewTest(unittest.TestCase):
    def setUp(self):
        self.sides = [('x\n', ''), ('', 'y\n')]
        self.original = {'a': self.sides}
        self.decisions = review.annotations(['a\tRM\tMR\tcheck lifetime'], self.original, self.original)

    def test_changed_or_reordered_text_invalidates_file(self):
        for sides in [self.sides[::-1], [('x\n', ''), ('', 'z\n')]]:
            labels, _ = review.classify('a', sides, self.original, self.decisions)
            self.assertEqual(labels, '??')
            self.assertEqual(review.stats({'a': sides}, {'a': labels}), [1, 2, 1, 2, 2, 1, 0])

    def test_reject_incomplete_or_ambiguous_inventory(self):
        for rows in [[], ['a\tR\tMR\tcheck'], ['a\tRR\tMR'], ['a\tMR\tMR\tx'] * 2]:
            with self.assertRaises(ValueError):
                review.annotations(rows, self.original, self.original)

    def test_escape_and_handle_deletion(self):
        text = review.file_row('a<', [('<script>', '')], 1, 'R', 'a & b')
        self.assertNotIn('<script>', text)
        self.assertIn('a &amp; b', text)
        self.assertIn('Cleared', review.file_row('a', [], 1, '', ''))

    def test_unchanged_and_added_files(self):
        self.assertEqual(review.classify('a', self.sides, self.original, self.decisions)[0], 'MR')
        self.assertEqual(review.classify('b', self.sides, self.original, self.decisions)[0], '??')


if __name__ == '__main__':
    unittest.main()
