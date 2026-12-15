"""New tasks and independent Python oracles. Reference solutions never enter prompts."""
from decimal import Decimal, ROUND_HALF_EVEN
import json
import re


def challenges():
    result = {}

    def add(key, description, examples, hidden, queries, broken=''):
        result[key] = dict(contract=description, public=examples, hidden=hidden, mode='new',
                           starter=None, queries=queries, broken=broken)

    def jobs(*rows):
        return [dict(key=name, weight=w, enabled=on) for name,w,on in rows]
    add('repair_rank', 'Fix the supplied complete module. Input array of {key:string, weight:integer, enabled:boolean}. '
        'Keep enabled records only and return their keys by ascending weight, stable for ties. Retain duplicates.',
        [(jobs(('y',2,True),('q',1,True),('a',0,False)),['q','y']),([],[])],
        [(jobs(('c',0,False)),[]),(jobs(('y',1,True),('a',1,True)),['y','a']),
         (jobs(('b',0,False),('a',1,True),('c',-1,True)),['c','a']),
         (jobs(('β',3,True),('β',2,True)),['β','β']), (jobs(('',-5,True)),[''])],
        ['sort records by field'],
        'M ranking\nT Job struct\n  key:str\n  weight:i64\n  enabled:bool\nF keep j:Job->bool\n  R j.enabled\n'
        'F main xs:[Job]->[str]\n  L out (buf str (# xs))\n  E j (sortBy (filter xs keep) weight)\n    P out j.key\n  R (finish out)\n')
    add('repair_round', 'Fix this complete module. Input array of signed canonical decimal strings with up to three '
        'fractional digits. Round each to cents (nearest ties to even), return the exact sum as a fixed two-place string. Empty sum 0.00.',
        [(['0.005','1.015'],'1.02'),([], '0.00')],
        [(['-0.005'],'0.00'),(['-7.135','2.445'],'-4.70'),(['1.025','1.015','0.01'],'2.05'),
         (['4.999'],'5.00'),(['0.125','-0.225'],'-0.10'),(['1.995','2.005'],'4.00')],
        ['round money'],
        'M rounding\nF main xs:[str]->str\n  L total "0.00"\n  E s xs\n    S total (decimal_add total (decimal_round s 2) 2)\n  R total\n')
    add('repair_sums','Fix the supplied complete module. Input integer array; return running prefix sums of '
        'the nonnegative elements ONLY, including zeros, in encounter order. Ignore negatives entirely.',
        [([2,-3,4,0],[2,6,6]),([],[])],
        [([-1],[]),([0],[0]),([0,0,0],[0,0,0]),([-1,2,0,-4,8],[2,2,10]),([3,-2,1,-1],[3,4])],
        ['builders'],
        'M prefixes\nF main xs:[i64]->[i64]\n  L out (buf i64 (# xs))\n  L total 0\n  E x xs\n    ? (>= x 0)\n      S total (+ total x)\n      (push out total)\n  R (finish out)\n')
    add('repair_winners','Fix this complete module. Input array of integers. Return only the values that are strictly '
        'larger than all earlier values, in input order. Always include the first if present. Negative values count.',
        [([2,1,3,3,4],[2,3,4]),([],[])],
        [([-8,-5,-6],[-8,-5]),([4,4],[4]),([0],[0]),([-1,0,0,1],[-1,0,1]),([9,8,7,6],[9])],
        ['arrays'],
        'M records\nF main xs:[i64]->[i64]\n  L v []\n  E x xs\n    ? (| (= (# v) 0) (> x v[(- (# v) 1)]))\n      S v (array_cat v [x])\n  R v\n')
    add('framing','Input array of valid UTF-8 chunks that form a log. Split at LF or CRLF even across chunks. '
        'Keep the last unterminated line. Normalize ASCII case and whitespace on each line; discard blanks. '
        'Return the distinct normalized lines in first-seen order. A trailing LF creates no extra line.',
        [(['A\r','\nB\na','\n'],['a','b']),([],[])],
        [(['\n','\n'],[]),(['  End'],['end']),(['  A\t',' b\nA  b'],['a b']),(['é\nÉ','\nÉ'],['é','É']),
         (['','  X \r','\n\n',' Y\tZ','\n','x'],['x','y z']),(['a','b','c'],['abc'])],
        ['stream lines','clean whitespace','remove duplicates'])
    add('project','Input array of JSON document strings. For each, read the object key a/b, then object key ~k, '
        'then array position 0. Keep only actual JSON strings at that path. Skip missing, malformed or wrong-type '
        'values. Return their decoded strings in original order, with duplicates. Keys are literal. No duplicate object keys.',
        [(['{"a/b":{"~k":["cat"]}}','{}'],['cat']),([],[])],
        [(['not JSON','true'],[]),(['{"a/b":{"~k":[4]}}'],[]),(['{"a/b":{"~k":["x\\ny"]}}'],['x\ny']),
         (['{"a/b":{"~k":[]}}','{"a/b":{"~k":["",1]}}'],['']),
         (['{"a/b":{"~k":["β"]}}']*2,['β','β']),(['{"a":{"b":{"~k":["no"]}}}'],[])],
        ['query nested json'])
    return result


def expected(name,x):
    if name=='repair_rank':
        return [j['key'] for j in sorted(x,key=lambda j:j['weight']) if j['enabled']]
    if name=='repair_round':
        return format(sum((Decimal(a).quantize(Decimal('0.01'),rounding=ROUND_HALF_EVEN) for a in x),Decimal(0)),'.2f')
    if name=='repair_sums':
        return [sum(n for n in x[:i+1] if n>=0) for i,v in enumerate(x) if v>=0]
    if name=='repair_winners':
        return [v for i,v in enumerate(x) if all(v>n for n in x[:i])]
    if name=='framing':
        ys=[re.sub(r'\s+',' ',v,flags=re.ASCII).strip(' ').translate(str.maketrans('ABCDEFGHIJKLMNOPQRSTUVWXYZ','abcdefghijklmnopqrstuvwxyz')) for v in ''.join(x).split('\n')]
        return list(dict.fromkeys(v for v in ys if v))
    if name=='project':
        out=[]
        for v in x:
            try:
                a=json.loads(v)['a/b']['~k']
                if isinstance(a,list) and a and isinstance(a[0],str):out.append(a[0])
            except (KeyError,ValueError,TypeError):pass
        return out
    raise ValueError(name)


def controls_for_tasks():
    ts=challenges()
    return {
        'repair_rank':ts['repair_rank']['broken'].replace('sortBy','sort_by'),
        'repair_round':ts['repair_round']['broken'].replace('round s 2)','round s 2 2)'),
        'repair_sums':ts['repair_sums']['broken'].replace('(push out total)','P out total'),
        'repair_winners':'''M records
F main xs:[i64]->[i64]
  L out (buf i64 (# xs))
  L best 0
  E x xs
    ? (| (= (count out) 0) (> x best))
      P out x
      S best x
  R (finish out)
''',
        'framing':'''M logs
F main chunks:[str]->[str]
  L xs:[str] []
  L carry ""
  E part (array_cat chunks [""])
    C (stream_lines carry part false)
      err e
        Z "bad line"
      ok batch
        S carry batch[0]
        L i 1
        W (< i (# batch))
          L clean (str_normalize batch[i])
          ? (!= clean "")
            S xs (array_cat xs [clean])
          S i (+ i 1)
  L end (str_normalize carry)
  ? (!= end "")
    S xs (array_cat xs [end])
  R (unique xs)
''',
        'project':'''M docs
F main data:[str]->[str]
  L b (buf str (# data))
  E doc data
    C (json_pointer doc "/a~1b/~0k/0")
      ok token
        C (json_decode str token)
          ok val
            P b val
          err bad
            A true
      err missing
        A true
  R (finish b)
'''}
