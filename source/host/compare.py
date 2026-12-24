"""compare.py A B: largest and mean difference between two files of 16-bit samples"""
import array, sys
a, b = (array.array('h', open(p, 'rb').read()) for p in sys.argv[1:3])
assert len(a) == len(b), (len(a), len(b))
d = [abs(x - y) for x, y in zip(a, b)]
print(f'{len(a)} samples, max difference {max(d)}, mean {sum(d) / len(d):.3f}, peak level {max(map(abs, a))}')
