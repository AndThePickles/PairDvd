import unittest
from analyze import analyze, compare, checksum, SIZE, REFERENCES


class TestAnalyzer(unittest.TestCase):
    def test_sizes(self):
        for n in (0, SIZE-1, SIZE+1):
            with self.assertRaises(ValueError):
                analyze(bytes(n))
            with self.assertRaises(ValueError):
                compare(bytes(SIZE), bytes(n))

    def test_checksum(self):
        self.assertEqual(checksum(bytes.fromhex('ff0102030400000000'),1,9), 0xfbfcfdff)
        self.assertEqual(checksum(bytes.fromhex('ffffffff01000000'),0,8), 0)

    def test_unknown(self):
        d = bytearray(SIZE)
        self.assertEqual(analyze(d)['classification'], 'UNKNOWN')
        d[0xb000:0xb004] = ((-0xfc84038c)&0xffffffff).to_bytes(4,'little')
        d[0x1affc] = 1
        label = b'HL-DT-STDVD-ROM GDR3120L0046'
        d[:len(label)] = label
        result = analyze(d)
        self.assertEqual(result['revision'], '0046')
        self.assertEqual(result['classification'], 'UNKNOWN')
        self.assertEqual(result['checksum'], 'DISABLED')
        d[0x3e7fc] = 1
        self.assertEqual(analyze(d)['checksum'], 'INVALID')

    def test_diff(self):
        d = bytearray(SIZE)
        self.assertEqual(compare(d,d)['changes'], [])
        for i in (0,4095,4096,SIZE-1):
            d[i] = 1
        result = compare(bytes(SIZE),d)
        self.assertEqual(result['changed_bytes'],4)
        self.assertEqual([x['sector'] for x in result['changes']], [0,1,63])

    def test_catalog(self):
        self.assertEqual(len(REFERENCES),15)
        self.assertEqual(len({h for v in REFERENCES.values() for h in v[1:3]}),30)


if __name__ == '__main__':
    unittest.main()
