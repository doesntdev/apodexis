import json
import math
import sys


def fields(obj, names):
    if not isinstance(obj, dict):
        raise ValueError('type_mismatch')
    if names - obj.keys():
        raise ValueError('missing_field')
    if obj.keys() - names:
        raise ValueError('extra_field')


def unique(pairs):
    obj = dict(pairs)
    if len(obj) != len(pairs):
        raise ValueError('duplicate_field')
    return obj


def finite(text):
    x = float(text)
    if not math.isfinite(x):
        raise ValueError('numeric_out_of_range')
    return x


def blank(s):
    return not s.strip(' \t\r\n\f\v') or '\0' in s


def validate(doc):
    try:
        c = json.loads(doc, object_pairs_hook=unique, parse_float=finite, parse_constant=finite)
        if '\\u' in doc:
            json.dumps(c, ensure_ascii=False).encode('utf-8')
        fields(c, {'name', 'environment', 'server', 'timeout_ms', 'retries', 'debug'})
        server = c['server']
        fields(server, {'host', 'port'})
        name, env, host = c['name'], c['environment'], server['host']
        port, timeout, retries = server['port'], c['timeout_ms'], c['retries']
        if not all(isinstance(s, str) for s in (name, env, host)) or type(c['debug']) is not bool:
            raise ValueError('type_mismatch')
        if any(type(n) is not int or not -(2**63) <= n < 2**63 for n in (port, timeout, retries)):
            raise ValueError('numeric_out_of_range')
    except (json.JSONDecodeError, UnicodeError):
        return {'valid': False, 'errors': ['decode: invalid_json']}
    except ValueError as error:
        return {'valid': False, 'errors': [f'decode: {error}']}

    errors = []
    if blank(name):
        errors.append('name_invalid')
    if env not in ('development', 'staging', 'production'):
        errors.append('environment_invalid')
    if blank(host):
        errors.append('host_invalid')
    if not 1 <= port <= 65535:
        errors.append('port_out_of_range')
    if not 100 <= timeout <= 300000:
        errors.append('timeout_out_of_range')
    if not 0 <= retries <= 10:
        errors.append('retries_out_of_range')
    if env == 'production' and c['debug']:
        errors.append('production_debug_enabled')
    return {'valid': not errors, 'errors': errors}


if __name__ == '__main__':
    docs = json.load(sys.stdin.buffer)
    print(json.dumps([validate(doc) for doc in docs], separators=(',', ':')))
