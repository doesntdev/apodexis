# Modules

Entry module:
```apodexis
M app
I lib "calc"
F main value:i64->i64
  R (lib::bump value)
```

Inline dependency under key `calc`:
```apodexis
M calc
V bump
F bump n:i64->i64
  R (+ n 1)
```

Use `apodexis_bundle` with `source` (entry text), `modules` (object mapping simple module keys to source strings). Check its status, then verify and run the returned `source`. Example input 7 returns 8. Compiler spans and canonical repairs apply to the assembled source. Change original modules and rebundle for durable edits. The CLI resolves sibling `key.apx` files. Export each public type/function with `V`. No private imports, paths as keys, cycles, downloads or `__apx_` names.
