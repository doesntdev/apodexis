# In-memory gzip and ZIP

All five operations use `[i64]` as bytes (0–255). They return `result` values for data errors. No file is created or extracted on the host. A byte array is not a compressed representation in JSON; transport limits apply separately to the encoded JSON array.

| Operation | Result | Behavior |
|---|---|---|
| `(archive_gzip_encode bytes)` | `result [i64] str` | One deterministic gzip member with a fixed-Huffman DEFLATE stream, CRC32 and ISIZE. |
| `(archive_gzip_decode bytes)` | `result [i64] str` | Decode stored, fixed and dynamic DEFLATE blocks. Reject extra members and mismatched CRC or length. |
| `(archive_zip_create bytes name)` | `result [i64] str` | Single UTF-8 named entry. Use DEFLATE when smaller; otherwise store the original bytes. |
| `(archive_zip_list bytes)` | `result [str] str` | Check directory and local headers and return file names in directory order. Does not decompress each file. |
| `(archive_zip_get bytes name)` | `result [i64] str` | Read a selected stored or deflated entry and verify its CRC. |

Files must have distinct, relative UTF-8 names (1–255 bytes) with no empty components, `.` or `..`, drive colons, backslashes or ASCII control characters. Directory entries with trailing slashes, encrypted archives, data descriptors, ZIP64 and multi-disk ZIP are outside this profile. Up to 4,096 file entries are supported. Archives and decoded data are bounded to 8 MiB, with a further expansion cap of 128 times the compressed size plus 1 KiB. Memory, fuel, JSON and worker limits can bind earlier. Compression is optimized for deterministic, bounded work rather than the highest compression ratio.

`examples/stdlib/archive.apx` demonstrates round trips, size reduction for repeated text, missing entries and invalid names. The optional `tests/test_data_interop.py` verifies both directions against Python's standard gzip and ZIP readers/writers, including multiple entries and corrupt inputs. The native implementation needs neither Python nor zlib.
