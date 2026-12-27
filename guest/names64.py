"""msvcrt.def의 C++ 이름은 32비트 것이다. 64비트에서는 가리키는 형마다 E가 붙고 크기가 _K로 바뀌므로 그 규칙대로 고쳐 쓴다."""
import re, sys

def name(n):
    n=n.replace('QAE','QEAA').replace('UAE','UEAA').replace('UBE','UEBA').replace('QBE','QEBA').replace('AAE','AEAA')
    n=n.replace('PAXI@Z','PAX_K@Z').replace('PAXIHPBDH','PAX_KHPBDH').replace('YAPAX','YAPEAX')
    n=n.replace('P6AHI@Z','P6AH_K@Z').replace('PAGIPBG','PAG_KPBG').replace('PA_WIPB_W','PA_W_KPB_W')
    # 가리키는 형 하나마다 E가 끼어든다
    n=re.sub(r'(?<![A-Z]P)(?<!Y)P([AB])(?=[XDGHU_QV0-9])',r'PE\1',n)
    n=n.replace('ABQBD','AEBQEBD').replace('PEBQBD','PEBQEBD').replace('PBQBD','PEBQEBD')
    n=re.sub(r'(?<=[A@ZHN])A([AB])V',r'AE\1V',n)
    return n.replace('P6AH_K@ZP6AH_K@Z@Z', 'P6AH_K@ZP6AH0@Z@Z') # 앞에 나온 형은 번호로 줄여 적는다
for l in open(sys.argv[1]): 
    m=re.match(r'"(.*?)"(.*)',l)
    print(f'"{name(m[1])}"{m[2]}' if m else l.rstrip())
