import re, sys
def fib(n):
    a, b = 0, 1
    while a < n:
        yield a
        a, b = b, a + b
class P(object):
    def __init__(self, x): self.x = x
    def __repr__(self): return 'P(%r)' % self.x
print(list(fib(100)), 2 ** 100, sorted({'b': 1, 'a': 2}.items()))
print(P('q'), '%05.2f|%-5s|' % (3.14159, 'ab'), re.sub(r'(\w)(\d+)', r'\2\1', 'a12 b3'))
try:
    [][1]
except IndexError as e:
    print(e)
