## archive

In memory only; single gzip member, safe relative ZIP names. 8 MiB and expansion limits. Create one named ZIP entry; read multiple. Never extract to disk.

```text
(archive_gzip_encode [i64]) -> result [i64] str  ; one gzip member
(archive_gzip_decode [i64]) -> result [i64] str  ; validate gzip header, DEFLATE, CRC32 and ISIZE
(archive_zip_create [i64] str) -> result [i64] str  ; one named file
(archive_zip_list [i64]) -> result [str] str  ; safe archive entry names
(archive_zip_get [i64] str) -> result [i64] str  ; read a stored or DEFLATE entry in memory
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.
