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
        for data in (b"hello", b"http://ballclock.local/", b"WIFI:T:nopass;S:BallClock-Setup;;"):
            version, words = _codewords(data)
            n_data, n_ec, _ = VERSIONS[version]
            self.assertEqual(len(words), n_data + n_ec)
            self.assertEqual(syndromes(words, n_ec), [0] * n_ec)

    def test_sizes_and_finders(self):
        for data, size in (("hello", 21), ("http://ballclock.local/", 25), ("x" * 40, 29)):
            m = matrix(data)
            self.assertEqual(len(m), size)
            for r0, c0 in ((0, 0), (0, size - 7), (size - 7, 0)):
                self.assertTrue(all(m[r0][c0 + i] and m[r0 + 6][c0 + i] for i in range(7)))
                self.assertTrue(m[r0 + 3][c0 + 3])
                self.assertFalse(m[r0 + 1][c0 + 1])
            self.assertTrue(m[size - 8][8])  # dark module

    def test_too_long(self):
        with self.assertRaises(ValueError):
            matrix("x" * 43)


if __name__ == "__main__":
    unittest.main()
