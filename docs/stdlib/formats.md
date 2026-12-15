# Formats group (190–209)

These pure helpers provide bounded text conversion for reports and configuration documents. They do not access files, URLs, environment state, subprocesses, DTDs, external entities, YAML anchors, tags, merge keys, or arbitrary constructors.

## XML

`xml_decode : str -> result str str` accepts one UTF-8 XML element document and returns compact JSON text describing a tree. Each element is `{\"name\":string,\"attributes\":object,\"text\":string,\"children\":[...]}`. Child order is preserved; attributes are string-valued. Nested elements and an optional leading XML 1.0 declaration are accepted. If given, `encoding` must be UTF-8 and `standalone` must be `yes` or `no`. Text and attributes decode the five predefined entities. Comments, CDATA, processing instructions other than the leading declaration, namespaces beyond literal names, DTDs, numeric/declared entities, and malformed markup are unsupported. `xml_valid` applies the same parser and returns bool.

`xml_escape` / `xml_attribute_escape` encode `&`, `<`, `>`, quotes, and apostrophes. `xml_unescape`, `xml_text_decode`, and `xml_entity_decode` accept only the five predefined XML entities (`amp`, `lt`, `gt`, `quot`, `apos`) and return `result str str`; numeric and declared entities are explicitly rejected. `xml_name` validates the supported XML name-token syntax and returns `result str str`.

## YAML

`yaml_decode`, `yaml_parse`, and `yaml_decode_compact` parse a flat block mapping and return compact JSON in `result str str`. Blank lines and full-line comments are ignored. Values include quoted strings, plain strings, booleans, null, decimal i64, and finite decimal/exponent f64. Double-quoted YAML supports `\\n`, `\\r`, `\\t`, `\\0`, `\\uXXXX` for non-surrogate BMP code points, quote, and backslash escapes; this preserves embedded NUL in scalar values. Duplicate keys, indentation/nesting, sequences, flow collections, multiline scalars, aliases/anchors, tags, and inline comments are rejected explicitly. Tabs are not indentation. `yaml_valid` reports whether this supported subset parses. `yaml_quote` and `yaml_text_escape` produce a quoted scalar preserving text.

## JSON Pointer

`json_pointer` and `json_pointer_get` take JSON document text and an RFC 6901 pointer, returning the selected value as compact JSON in `result str str`. The empty pointer selects the entire document. Object keys use `~0` and `~1`; array indexes are canonical nonnegative decimal indexes. Missing paths and malformed pointers return `err "not_found"` or `err "invalid_pointer"`. `json_pointer_exists` returns bool and contains document parse failures as false.

## Shared bounds and errors

Document inputs are limited to 1 MiB; pointers to 4096 bytes; XML depth to 32; parser nodes/flat YAML lines to 10,000; XML attributes per element to 128. JSON Pointer uses the runtime's strict JSON parser and compact encoder. UTF-8 is preserved; raw NUL is not valid in XML/YAML syntax, while JSON's own string rules apply to pointer documents. Malformed/unsupported format input is a result error (stable short token); type mismatches and runtime fuel, memory, output, and depth limits remain traps. No nested parser error is hidden by the public bool validation helpers except parse errors.

`examples/stdlib/formats.apx` converts XML to a JSON tree and exercises nested elements, YAML scalars, escaping, JSON Pointer and refusal of unsupported markup. Mixed XML text is collected separately from children; this representation is not a lossless XML round trip.
