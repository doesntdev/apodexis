"""Synthetic authoring contracts and independent literal expectations. No provider imports."""
import json
import math


def wire(x):
    return json.dumps(x, sort_keys=True, ensure_ascii=False, separators=(',', ':'), allow_nan=False)


def exact(x, y):
    return wire(x) == wire(y)


def decode(s):
    def obj(items):
        d = dict(items)
        if len(d) != len(items):
            raise ValueError('duplicate member')
        return d

    def finite(t):
        f = float(t)
        if not math.isfinite(f):
            raise ValueError('nonfinite number')
        return f

    return json.loads(s, object_pairs_hook=obj, parse_constant=finite, parse_float=finite)


def tasks():
    data = {}

    def add(key, contract, public, hidden, *, previous=False, mode='new', starter=None):
        data[key] = dict(contract=contract, public=public, hidden=hidden, previous=previous,
                         mode=mode, starter=starter)

    add('queue', 'Input integer array. Discard nonpositive numbers, deduplicate keeping FIRST occurrence, '
        'then reverse the resulting array (do not sort). Return the integer array.',
        [([9,2,9,-2,0,3],[3,2,9]), ([],[])],
        [([2,1,2],[1,2]), ([0,-2],[]), ([8],[8]), ([4,7,5,4,5,7],[5,7,4]),
         ([1,1,1],[1]), ([7,0,6,-9,6,1,3,7],[3,1,6,7])], previous=True)
    add('labels', 'Input array of strings. Trim ASCII whitespace (space, tab, LF, CR, VT, FF), collapse '
        'runs of it to one space, lowercase ASCII A-Z only, discard empty results and return distinct '
        'labels in first-seen order. Do not otherwise normalize Unicode.',
        [(['  Hot\tTea','HOT TEA','', 'Cat'],['hot tea','cat']), ([],[])],
        [(['É','é','É'],['É','é']), (['b','A','b','a'],['b','a']), (['\t\n\v',' '],[]),
         (['A\r\nb',' a B\f','A-B'],['a b','a-b']), (['\u00a0 A\u00a0','b\0X'],['\u00a0 a\u00a0','b\0x']),
         (['___','A\v B\t\tC'],['___','a b c'])], previous=True)

    def counts(*rows):
        return [dict(key=k,delta=v) for k,v in rows]
    add('ledger', 'Input array of {key:string,delta:integer}. Accumulate signed deltas per exact key. '
        'Return an object mapping each key to its final integer total; omit zero totals. Empty and '
        'unusual string keys are valid. No key order requirement.',
        [(counts(('x',1),('b',3),('x',-1)),{'b':3}), ([],{})],
        [(counts(('a',1),('a',2),('a',-5)),{'a':-2}), (counts(('',4),('å',0)),{'':4}),
         (counts(('__proto__',3),('constructor',-1)),{'__proto__':3,'constructor':-1}),
         (counts(('Y',-3),('y',2),('Y',3),('Y',4)),{'y':2,'Y':4}),
         (counts(('a',0)),{}), (counts(('z',3),('k',5),('z',-3),('k',9)),{'k':14})], previous=True)

    def jobs(*rows):
        return [dict(name=k,priority=v,open=bool(b)) for k,v,b in rows]
    add('dispatch', 'Input array of {name:string,priority:integer,open:boolean}. Ignore closed jobs. '
        'Sort remaining jobs by ascending priority, ties in input order. Return the names of the first '
        'three of those jobs, preserving repeated names.',
        [(jobs(('a',2,1),('b',1,1),('c',0,0)),['b','a']), ([],[])],
        [(jobs(('x',1,0)),[]), (jobs(('x',1,1),('x',0,1)),['x','x']),
         (jobs(('z',1,1),('a',1,1),('b',1,1),('w',1,1)),['z','a','b']),
         (jobs(('x',4,1),('y',2,1),('p',1,1),('r',-1,1)),['r','p','y']),
         (jobs(('a',0,0),('b',0,1),('d',-1,0),('x',9,1),('e',2,1)),['b','e','x']),
         (jobs(('',3,1)),[''])],previous=True)
    add('manifest', 'Input valid, rectangular CSV text with the exact three header names sku,site,qty '
        'in any order. Comma separator, CRLF or LF records, optional final newline, double-quoted fields '
        'may contain commas, newlines and doubled quotes. qty is a canonical decimal integer. For each '
        'positive-qty row return site + ":" + sku in original order as a string array. Preserve text exactly.',
        [('sku,site,qty\na,X,3\nb,Y,-2',['X:a']), ('site,qty,sku',[])],
        [('qty,sku,site\r\n1,"a,b",west\r\n',['west:a,b']), ('sku,site,qty\na,b,0',[]),
         ('site,sku,qty\n"é","a""c",9',['é:a"c']), ('site,qty,sku\nz,1,"x\ny"\nz,2,',['z:x\ny','z:']),
         ('sku,qty,site\na,2,X\na,1,X\nb,0,Y\nc,-3,Z',['X:a','X:a']), ('qty,site,sku\n1, m ,"abc"',[' m :abc'])])
    add('renewal', 'Input {date:string,months:integer}. Add that many calendar months to the given '
        'YYYY-MM-DD in ONE step, clamping to the last day of the destination month. Return a string '
        'YYYY-MM-DD, or the string invalid for any invalid Gregorian date or malformed text. Years '
        '1900..2099 on valid inputs; months -24..24. No whitespace or shortened fields.',
        [({'date':'2024-01-31','months':1},'2024-02-29'),({'date':'bad','months':0},'invalid')],
        [(dict(date=x,months=n),y) for x,n,y in [('2023-01-31',2,'2023-03-31'),('2020-02-29',12,'2021-02-28'),
        ('2024-03-31',-1,'2024-02-29'), ('1900-02-29',2,'invalid'),('2000-02-29',-2,'1999-12-29'),
        ('2024-1-02',0,'invalid'), ('2022-04-31',-3,'invalid'),('2023-02-28 ',1,'invalid')]])
    add('settle', 'Input array of decimal strings: optional minus, canonical integer part up to 6 digits, '
        'optional decimal point with 1..3 digits. Round EACH item independently to cents, nearest ties to '
        'even. Sum exactly. Return a string with exactly two fractional digits, zero as 0.00. Empty sum is zero.',
        [(['1.005','1.015','-0.01'],'2.01'),([], '0.00')],
        [(['-2.345','-2.355'],'-4.70'),(['9.999','0.005'],'10.00'),(['3.445','3.445','0.01'],'6.89'),
         (['1.005','1.005'],'2.00'),(['-0.005','0.005'],'0.00'),(['-0.015'],'-0.02'),(['100','0.5'],'100.50')])
    add('digest', 'Input a standard padded Base64 string. Only canonical encodings (including unused pad '
        'bits zero) are valid. No whitespace. Return lowercase SHA-256 hex of the decoded raw bytes, or '
        'the literal string invalid. Empty input is valid. No UTF-8 conversion of decoded bytes.',
        [('YWJj','ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'),('!!','invalid')],
        [('', 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855'),
         ('YQBi','59b271ae1bbcb1d31d41929817f4b16fb439eb4f31520b5ad1d5ce98920a7138'),
         ('/wAQ','dfd2c92be8fbaebda905de7533a4705e4276487e5e2d0110dbc52854f1aa6968'),
         ('w6k=','4a99557e4033c3539de2eb65472017cad5f9557f7a0625a09f1c3f6e2ba69c4c'),
         ('Zh==','invalid'),('Zg','invalid'),('YWJj\n','invalid'),('Zg===','invalid')])
    for key,rule,public,hidden in [
        ('cap','Clamp each integer to the inclusive range 0..80.',[([-3,30,100],[0,30,80]),([],[])],
         [([80],[80]),([81,79],[80,79]),([-1,0,1],[0,0,1]),([-3,-3], [0,0]),
          ([200,20,9,80,99],[80,20,9,80,80]),([1],[1])]),
        ('band','For each integer n compute a fee. Nonpositive gives 0. First 10 units cost 3 each, '
         'next 20 units cost 2 each, units beyond 30 cost 1 each. Subtract 5 from the fee only when n is '
         'at least 50.',[([0,5,20,50],[0,15,50,85]),([],[])],
         [([-1],[0]),([10,11],[30,32]),([29,30,31],[68,70,71]),([49,50,51],[89,85,86]),
          ([1,9,12,100],[3,27,34,135]),([30,0,-2,90],[70,0,0,125])])]:
        for mode in ('edit','rewrite'):
            add(key+'_'+mode,'Input array of integers. Return an integer array in the same order, with '
                'one output per input. '+rule,public,hidden,mode=mode,starter=STARTERS)
    return data


STARTERS = {
    'apx': ('M rates\n\n','F adjust n:i64->i64\n  R n\n',
            '\nF main xs:[i64]->[i64]\n  L out (buf i64 (# xs))\n  E x xs\n    P out (adjust x)\n  R (finish out)\n\nX empty\n  A (= (main []) [])\n'),
    'py': ('','def adjust(n):\n    return n\n','\ndef main(xs):\n    return [adjust(x) for x in xs]\n'),
    'js': ('','function adjust(n) { return n; }\n','\nfunction main(xs) { return xs.map(x => adjust(x)); }\n')
}


def schedule():
    rows = []
    for repeat in range(3):
        for i,(name,t) in enumerate(tasks().items()):
            lanes = ['apx','py','js']
            shift = (repeat + i) % 3
            lanes = lanes[shift:] + lanes[:shift]
            order = lanes.copy()
            if t['previous']:
                order.insert((i + repeat) % 4, 'prior')
            for slot,lane in enumerate(order):
                rows.append(dict(id=len(rows)+1,repeat=repeat+1,task=name,lane=lane,slot=slot,
                                 position=lanes.index(lane) if lane in lanes else None))
    return rows
