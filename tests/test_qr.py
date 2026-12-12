import unittest

from docs.qr import EXP, VERSIONS, _codewords, gf_mul, matrix


def syndromes(words, n):
    out = []
    for i in range(n):
        s = 0
        for w in words:
            s = gf_mul(s, EXP[i]) ^ w
        out.append(s)
    return out


class QrTest(unittest.TestCase):
    def test_codewords_are_a_valid_rs_code(self):
        for data in (b"hello", b"http://ballclock.local/", b"x" * 33, b"x" * 62, b"x" * 84):
            version, words = _codewords(data)
            blocks, n_data, n_ec, _ = VERSIONS[version]
            self.assertEqual(len(words), blocks * (n_data + n_ec))
            for b in range(blocks):  # interleaved: data first, then corrections
                block = words[:blocks * n_data][b::blocks] + words[blocks * n_data:][b::blocks]
                self.assertEqual(syndromes(block, n_ec), [0] * n_ec)

    def test_sizes_and_finders(self):
        for data, size in (("hello", 21), ("http://ballclock.local/", 25), ("x" * 40, 29), ("x" * 60, 33), ("x" * 81, 37)):
            m = matrix(data)
            self.assertEqual(len(m), size)
            for r0, c0 in ((0, 0), (0, size - 7), (size - 7, 0)):
                self.assertTrue(all(m[r0][c0 + i] and m[r0 + 6][c0 + i] for i in range(7)))
                self.assertTrue(m[r0 + 3][c0 + 3])
                self.assertFalse(m[r0 + 1][c0 + 1])
            self.assertTrue(m[size - 8][8])  # dark module

    def test_too_long(self):
        with self.assertRaises(ValueError):
            matrix("x" * 85)


if __name__ == "__main__":
    unittest.main()
