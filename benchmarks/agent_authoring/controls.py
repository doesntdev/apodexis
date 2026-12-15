"""Independent fixture checks. Never imported by model prompt construction."""
import base64
import calendar
import csv
import datetime as dt
from decimal import Decimal, ROUND_HALF_EVEN
import hashlib
import io
import re
import string
from collections import Counter

from corpus import exact, tasks
from adapters import evaluate, reference


def oracle(k,x):
    if k=='queue':
        return list(dict.fromkeys(n for n in x if n>0))[::-1]
    if k=='labels':
        table=str.maketrans(string.ascii_uppercase,string.ascii_lowercase)
        rows=(re.sub(r'[ \t\n\r\v\f]+',' ',s).strip(' ').translate(table) for s in x)
        return list(dict.fromkeys(v for v in rows if v))
    if k=='ledger':
        c=Counter()
        for r in x:
            c[r['key']]+=r['delta']
        return {key:n for key,n in c.items() if n}
    if k=='dispatch':
        return [r['name'] for r in sorted(x,key=lambda r:r['priority']) if r['open']][:3]
    if k=='manifest':
        rows=csv.DictReader(io.StringIO(x,newline=''),strict=True)
        return [r['site']+':'+r['sku'] for r in rows if int(r['qty'])>0]
    if k=='renewal':
        try:
            d=dt.date.fromisoformat(x['date'])
            if d.isoformat()!=x['date']:
                return 'invalid'
            y,m=divmod(d.year*12+d.month-1+x['months'],12)
            return dt.date(y,m+1,min(d.day,calendar.monthrange(y,m+1)[1])).isoformat()
        except ValueError:
            return 'invalid'
    if k=='settle':
        return format(sum((Decimal(n).quantize(Decimal('0.01'),rounding=ROUND_HALF_EVEN) for n in x),Decimal('0')),'.2f')
    if k=='digest':
        try:
            blob=base64.b64decode(x,validate=True)
            if base64.b64encode(blob).decode()==x:
                return hashlib.sha256(blob).hexdigest()
        except ValueError:
            pass
        return 'invalid'
    if k.startswith('cap_'):
        return [min(80,max(0,n)) for n in x]
    if k.startswith('band_'):
        return [sum(3 if i<10 else 2 if i<30 else 1 for i in range(n))-5*(n>=50) for n in x]
    raise KeyError(k)


if __name__=='__main__':
    cases=0
    for k,t in tasks().items():
        for x,want in t['public']+t['hidden']:
            assert exact(oracle(k,x),want), (k,x,want,oracle(k,x))
            cases+=1
    print('independent fixture checks:',cases)
    for lane in ['apx','prior']:
        print(lane,'guide bytes:',len(reference(lane)[0].encode()))
    for lane,src in {
        'apx':'M q\nF p x:i64->bool\n  R (> x 0)\nF main xs:[i64]->[i64]\n  R (reverse (unique (filter xs p)))\n',
        'prior':'M q\nF main xs:[i64]->[i64]\n  L a:[i64] []\n  L found (map bool)\n  E n xs\n    ? (& (> n 0) (! (map_has found (str_i64 n))))\n      S found (map_put found (str_i64 n) true)\n      S a (array_cat [n] a)\n  R a\n',
        'py':'def main(x): return list(dict.fromkeys(n for n in x if n>0))[::-1]',
        'js':'function main(x) { return [...new Set(x.filter(n=>n>0))].reverse(); }'
    }.items():
        r=evaluate(lane,tasks()['queue'],src)
        assert r['success'],(lane,r['feedback'])
        print(lane,'queue and deterministic replay passed')
    for lane,src in [('js',"function main(s){const c=require('node:crypto'),b=Buffer.from(s,'base64');return b.toString('base64')===s?c.createHash('sha256').update(b).digest('hex'):'invalid'}"),
                     ('py',"import decimal\ndef main(x): return format(sum((decimal.Decimal(s).quantize(decimal.Decimal('0.01')) for s in x),decimal.Decimal(0)),'.2f')")]:
        r=evaluate(lane,tasks()['digest' if lane=='js' else 'settle'],src)
        assert r['success'],r['feedback']
    print('crypto and decimal sandbox checks passed')
